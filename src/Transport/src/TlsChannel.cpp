// src/Transport/src/TlsChannel.cpp
// TLS channel implementation - asio::ssl::stream over TCP (ADR-0024).
//
// The async chain intentionally mirrors TcpChannel:
//   resolve -> TCP connect -> TLS handshake -> write -> read-until-frame
// A single steady_timer covers resolve+connect+handshake; per-request watchdogs
// cover send/read. On expiry the lowest-layer socket is closed, which aborts all
// pending operations exactly once (ADR-0004 timeout budget).
//
// When MYPROT_HAS_OPENSSL is not defined the class compiles to a stub that fails
// with NotImplemented, keeping every build green without OpenSSL.

#include "MyProt/Transport/TlsChannel.hpp"

#include "MyProt/Core/Log.hpp"
#include "MyProt/Transport/SocketKeepAlive.hpp"
#include "MyProt/Transport/StreamFraming.hpp"
#include "MyProt/Transport/TlsContext.hpp"

#include <asio/error.hpp>
#include <asio/post.hpp>
#include <utility>

#if defined(MYPROT_HAS_OPENSSL)
#include <asio/connect.hpp>
#include <asio/read.hpp>
#include <asio/ssl.hpp>
#include <asio/ssl/host_name_verification.hpp>
#include <asio/write.hpp>
#include <openssl/ssl.h>
#endif

namespace MyProt { namespace Transport {

// ── Shared operation state (both build modes need the type declarations) ──

struct TlsChannel::Impl {
    /// Stream-receive operation state, kept alive across the callback chain.
    struct RxOp {
        explicit RxOp(ReceiveHandler h)
            : handler(std::move(h)), done(false), maxFrameSize(1024) {}
        ReceiveHandler handler;
        Core::Bytes buffer;
        std::shared_ptr<const Core::FramingConfig> framing;
        std::shared_ptr<asio::steady_timer> watchdog;
        std::size_t maxFrameSize;
        bool done;
    };

    /// One-way send operation state.
    struct TxOp {
        explicit TxOp(SendHandler h) : handler(std::move(h)), done(false) {}
        SendHandler handler;
        std::shared_ptr<asio::steady_timer> watchdog;
        bool done;
    };

    Impl(asio::io_context& ioContext,
         const Core::TlsTransportConfig& tlsConfig,
         const std::string& id)
        : io(ioContext)
        , cfg(tlsConfig)
        , channelId(id)
        , inFlight(false)
#if defined(MYPROT_HAS_OPENSSL)
        , ctx(asio::ssl::context::tls_client)
        , resolver(ioContext)
#endif
    {
#if defined(MYPROT_HAS_OPENSSL)
        // Certificate / option failures are recorded, not thrown: the channel is
        // created by a factory on the io thread and must not unwind.
        if (!ConfigureClientTlsContext(&ctx, cfg, ctxError)) {
            LOG_ERROR("Channel", "TLS 上下文初始化失败: %s (%s)",
                      ctxError.c_str(), channelId.c_str());
        }
#endif
    }

    asio::io_context& io;
    Core::TlsTransportConfig cfg;
    std::string channelId;
    std::string ctxError;
    std::atomic<bool> inFlight;

#if defined(MYPROT_HAS_OPENSSL)
    asio::ssl::context ctx;
    asio::ip::tcp::resolver resolver;
    std::unique_ptr<asio::ssl::stream<asio::ip::tcp::socket> > stream;

    /// Close the lowest-layer socket; pending async operations abort once.
    void CloseSocket() {
        if (!stream) return;
        asio::error_code ignored;
        stream->next_layer().close(ignored);
    }

    /// Read one chunk from the TLS stream and continue the RX chain.
    void ReadChunk(const std::shared_ptr<TlsChannel>& self,
                   const std::shared_ptr<RxOp>& op) {
        std::shared_ptr<std::vector<uint8_t> > chunk =
            std::make_shared<std::vector<uint8_t> >(4096);
        stream->async_read_some(asio::buffer(*chunk),
            [self, op, chunk](const asio::error_code& ec, std::size_t n) {
                TlsChannel::Impl& impl = *self->_impl;
                if (op->done) return;
                if (ec) {
                    op->done = true;
                    op->watchdog->cancel();
                    self->_connected.store(false);
                    self->SetError(Core::Error::Code::ConnectionClosed, ec.message());
                    op->handler(Core::Unexpected(
                        Core::Error::Code::ConnectionClosed, ec.message()));
                    return;
                }
                op->buffer.insert(op->buffer.end(), chunk->begin(), chunk->begin() + n);

                if (op->buffer.size() > op->maxFrameSize) {
                    op->done = true;
                    op->watchdog->cancel();
                    self->SetError(Core::Error::Code::ParseError,
                                   "frame exceeds maxFrameSize");
                    op->handler(Core::Unexpected(Core::Error::Code::ParseError,
                                                 "frame exceeds maxFrameSize"));
                    return;
                }
                if (StreamFrameComplete(op->buffer, *op->framing)) {
                    op->done = true;
                    op->watchdog->cancel();
                    op->handler(Core::Expected<Core::Bytes>(std::move(op->buffer)));
                    return;
                }
                impl.ReadChunk(self, op);   // incomplete -> keep reading
            });
    }
#endif
};

TlsChannel::TlsChannel(asio::io_context& io,
                       const Core::TlsTransportConfig& tlsConfig,
                       const std::string& channelId)
    : _impl(new Impl(io, tlsConfig, channelId))
    , _connected(false) {}

TlsChannel::~TlsChannel() {
    Disconnect();
}

void TlsChannel::Connect(const Core::ConnectionConfig& endpoint,
                         std::chrono::milliseconds timeout,
                         ConnectHandler handler) {
    if (_connected.load()) {
        asio::post(_impl->io, [handler]() { handler(Core::Expected<void>()); });
        return;
    }

#if !defined(MYPROT_HAS_OPENSSL)
    const std::string msg =
        "TLS support is not built in (OpenSSL was not found at build time)";
    SetError(Core::Error::Code::NotImplemented, msg);
    asio::post(_impl->io, [handler, msg]() {
        handler(Core::Unexpected(Core::Error::Code::NotImplemented, msg));
    });
    return;
#else
    if (!_impl->ctxError.empty()) {
        const std::string msg = "TLS context error: " + _impl->ctxError;
        SetError(Core::Error::Code::ConfigError, msg);
        asio::post(_impl->io, [handler, msg]() {
            handler(Core::Unexpected(Core::Error::Code::ConfigError, msg));
        });
        return;
    }
    if (endpoint.host.empty()) {
        SetError(Core::Error::Code::ConnectionRefused, "tls connect: empty host");
        asio::post(_impl->io, [handler]() {
            handler(Core::Unexpected(Core::Error::Code::ConnectionRefused,
                                     "empty host"));
        });
        return;
    }
    // port=0 is normally resolved by ChannelManager (protocol defaultPort).
    // The built-in fallback is TLS default 443 only when the config says so.
    uint16_t port = endpoint.port != 0 ? endpoint.port : _impl->cfg.defaultPort;
    if (port == 0) {
        const std::string msg = "tls connect: no port (device port=0 and defaultPort=0)";
        SetError(Core::Error::Code::ConnectionRefused, msg);
        asio::post(_impl->io, [handler, msg]() {
            handler(Core::Unexpected(Core::Error::Code::ConnectionRefused, msg));
        });
        return;
    }

    LOG_INFO("Channel", "TLS 连接开始: %s:%u (timeout=%lldms, channel=%s)",
             endpoint.host.c_str(), (unsigned)port,
             (long long)timeout.count(), _impl->channelId.c_str());

    // A failed handshake leaves the stream unusable; every Connect gets a fresh one.
    _impl->stream.reset(
        new asio::ssl::stream<asio::ip::tcp::socket>(_impl->io, _impl->ctx));

    const std::string host = endpoint.host;
    auto self = shared_from_this();

    // Covers resolve + TCP connect + TLS handshake as one deadline.
    std::shared_ptr<asio::steady_timer> timer =
        std::make_shared<asio::steady_timer>(_impl->io);
    timer->expires_after(timeout);
    timer->async_wait([self](const asio::error_code& ec) {
        if (!ec && !self->_connected.load()) {
            LOG_WARN("Channel", "TLS 连接/握手超时: %s",
                     self->_impl->channelId.c_str());
            self->_impl->CloseSocket();
        }
    });

    _impl->resolver.async_resolve(host, std::to_string(port),
        [self, timer, handler, host](const asio::error_code& ec,
                                     asio::ip::tcp::resolver::results_type results) {
            if (ec) {
                timer->cancel();
                self->SetError(Core::Error::Code::ConnectionRefused, ec.message());
                handler(Core::Unexpected(Core::Error::Code::ConnectionRefused,
                                         ec.message()));
                return;
            }
            asio::async_connect(self->_impl->stream->next_layer(), results,
                [self, timer, handler, host](
                        const asio::error_code& cec,
                        const asio::ip::tcp::endpoint&) {
                    if (cec == asio::error::operation_aborted) {
                        timer->cancel();
                        self->SetError(Core::Error::Code::Timeout, "connect timeout");
                        handler(Core::Unexpected(Core::Error::Code::Timeout,
                                                 "connect timeout"));
                        return;
                    }
                    if (cec) {
                        timer->cancel();
                        self->SetError(Core::Error::Code::ConnectionRefused,
                                       cec.message());
                        LOG_WARN("Channel", "TLS TCP 连接失败: %s (asio=%d %s)",
                                 self->_impl->channelId.c_str(),
                                 cec.value(), cec.message().c_str());
                        handler(Core::Unexpected(Core::Error::Code::ConnectionRefused,
                                                 cec.message()));
                        return;
                    }

                    asio::error_code optEc;
                    self->_impl->stream->next_layer().set_option(
                        asio::ip::tcp::no_delay(true), optEc);
                    SetSocketKeepAlive(
                        self->_impl->stream->next_layer().native_handle(),
                        true, 2, 2, 3);

                    // Peer identity verification: chain verification alone accepts
                    // any certificate signed by the CA, not necessarily this host.
                    // host_name_verification also handles IP literals (X509_check_ip_asc),
                    // so it must stay enabled for IP hosts too.
                    if (self->_impl->cfg.verifyServer) {
                        asio::error_code sec;
                        self->_impl->stream->set_verify_callback(
                            asio::ssl::host_name_verification(host), sec);
                        if (sec) {
                            timer->cancel();
                            const std::string msg =
                                "TLS hostname verification setup failed: " + sec.message();
                            self->SetError(Core::Error::Code::ConfigError, msg);
                            handler(Core::Unexpected(Core::Error::Code::ConfigError, msg));
                            return;
                        }
                    }
                    // SNI tells a virtual host which name was requested; it is
                    // orthogonal to certificate verification. IP literals have no
                    // DNS name and must not be sent as SNI.
                    if (!IsIpLiteral(host)) {
                        if (SSL_set_tlsext_host_name(
                                self->_impl->stream->native_handle(), host.c_str()) != 1) {
                            timer->cancel();
                            const std::string msg = "TLS SNI setup failed";
                            self->SetError(Core::Error::Code::ConfigError, msg);
                            handler(Core::Unexpected(Core::Error::Code::ConfigError, msg));
                            return;
                        }
                    }

                    self->_impl->stream->async_handshake(
                        asio::ssl::stream_base::client,
                        [self, timer, handler](const asio::error_code& hec) {
                            timer->cancel();
                            if (hec == asio::error::operation_aborted) {
                                self->SetError(Core::Error::Code::Timeout,
                                               "connect timeout");
                                handler(Core::Unexpected(Core::Error::Code::Timeout,
                                                         "connect timeout"));
                                return;
                            }
                            if (hec) {
                                const std::string msg =
                                    "TLS handshake failed: " + hec.message();
                                self->SetError(Core::Error::Code::ConnectionRefused, msg);
                                LOG_WARN("Channel", "TLS 握手失败: %s (%s)",
                                         self->_impl->channelId.c_str(),
                                         hec.message().c_str());
                                handler(Core::Unexpected(
                                    Core::Error::Code::ConnectionRefused, msg));
                                return;
                            }
                            self->_connected.store(true);
                            LOG_INFO("Channel", "TLS 连接成功: %s",
                                     self->_impl->channelId.c_str());
                            handler(Core::Expected<void>());
                        });
                });
        });
#endif
}

void TlsChannel::SendReceive(const Bytes& request,
                             std::shared_ptr<const Core::FramingConfig> framingConfig,
                             std::chrono::milliseconds timeout,
                             ReceiveHandler handler) {
    if (request.empty()) {
        LOG_ERROR("Channel", "TLS SendReceive 拒绝空请求帧: channel=%s",
                  _impl->channelId.c_str());
        handler(Core::Unexpected(Core::Error::Code::BuildError,
                                 "empty request frame",
                                 "channel=" + _impl->channelId));
        return;
    }

#if !defined(MYPROT_HAS_OPENSSL)
    (void)framingConfig;
    (void)timeout;
    handler(Core::Unexpected(Core::Error::Code::NotImplemented,
                             "TLS support is not built in"));
    return;
#else
    if (!_connected.load() || !_impl->stream ||
            !_impl->stream->next_layer().is_open()) {
        handler(Core::Unexpected(Core::Error::Code::ConnectionClosed,
                                 "tls not connected"));
        return;
    }
    if (_impl->inFlight.exchange(true)) {
        handler(Core::Unexpected(Core::Error::Code::Busy,
                                 "channel busy: request in flight"));
        return;
    }
    ReceiveHandler wrapped = [this, handler](Core::Expected<Core::Bytes> r) {
        _impl->inFlight.store(false);
        handler(std::move(r));
    };

    auto self = shared_from_this();
    std::shared_ptr<Impl::RxOp> op =
        std::make_shared<Impl::RxOp>(std::move(wrapped));
    op->framing = framingConfig;
    if (!op->framing) {
        op->framing = std::make_shared<const Core::FramingConfig>();
    }
    op->maxFrameSize = StreamMaxFrameSize(*op->framing);

    op->watchdog = std::make_shared<asio::steady_timer>(_impl->io);
    op->watchdog->expires_after(timeout);
    op->watchdog->async_wait([self, op](const asio::error_code& ec) {
        if (!ec && !op->done) {
            op->done = true;
            self->_impl->CloseSocket();
            self->_connected.store(false);
            self->SetError(Core::Error::Code::Timeout, "send/receive timeout");
            op->handler(Core::Unexpected(Core::Error::Code::Timeout,
                                         "send/receive timeout"));
        }
    });

    asio::async_write(*_impl->stream, asio::buffer(request),
        [self, op](const asio::error_code& ec, std::size_t) {
            if (op->done) return;
            if (ec) {
                op->done = true;
                op->watchdog->cancel();
                self->_connected.store(false);
                self->SetError(Core::Error::Code::WriteFailed, ec.message());
                op->handler(Core::Unexpected(Core::Error::Code::WriteFailed,
                                             ec.message()));
                return;
            }
            self->_impl->ReadChunk(self, op);
        });
#endif
}

void TlsChannel::Send(const Bytes& request,
                      std::chrono::milliseconds timeout,
                      SendHandler handler) {
    if (request.empty()) {
        handler(Core::Unexpected(Core::Error::Code::BuildError,
                                 "empty request frame",
                                 "channel=" + _impl->channelId));
        return;
    }

#if !defined(MYPROT_HAS_OPENSSL)
    (void)timeout;
    handler(Core::Unexpected(Core::Error::Code::NotImplemented,
                             "TLS support is not built in"));
    return;
#else
    if (!_connected.load() || !_impl->stream ||
            !_impl->stream->next_layer().is_open()) {
        handler(Core::Unexpected(Core::Error::Code::ConnectionClosed,
                                 "tls not connected"));
        return;
    }
    if (_impl->inFlight.exchange(true)) {
        handler(Core::Unexpected(Core::Error::Code::Busy,
                                 "channel busy: request in flight"));
        return;
    }
    SendHandler wrapped = [this, handler](Core::Expected<void> r) {
        _impl->inFlight.store(false);
        handler(std::move(r));
    };

    auto self = shared_from_this();
    std::shared_ptr<Impl::TxOp> op =
        std::make_shared<Impl::TxOp>(std::move(wrapped));
    // async_write holds a pointer only; keep the bytes alive until completion.
    std::shared_ptr<Bytes> frame = std::make_shared<Bytes>(request);

    op->watchdog = std::make_shared<asio::steady_timer>(_impl->io);
    op->watchdog->expires_after(timeout);
    op->watchdog->async_wait([self, op](const asio::error_code& ec) {
        if (!ec && !op->done) {
            op->done = true;
            self->_impl->CloseSocket();
            self->_connected.store(false);
            self->SetError(Core::Error::Code::Timeout, "send timeout");
            op->handler(Core::Unexpected(Core::Error::Code::Timeout, "send timeout"));
        }
    });

    asio::async_write(*_impl->stream, asio::buffer(*frame),
        [self, op, frame](const asio::error_code& ec, std::size_t) {
            if (op->done) return;
            op->done = true;
            op->watchdog->cancel();
            if (ec) {
                self->_connected.store(false);
                self->SetError(Core::Error::Code::WriteFailed, ec.message());
                op->handler(Core::Unexpected(Core::Error::Code::WriteFailed,
                                             ec.message()));
                return;
            }
            op->handler(Core::Expected<void>());   // send-only: no read
        });
#endif
}

void TlsChannel::Disconnect() {
    bool wasConnected = _connected.exchange(false);
    if (wasConnected) {
        LOG_INFO("Channel", "TLS 断开: %s", _impl->channelId.c_str());
    }
#if defined(MYPROT_HAS_OPENSSL)
    _impl->CloseSocket();   // pending operations complete with operation_aborted
#endif
}

bool TlsChannel::IsConnected() const {
    return _connected.load();
}

void TlsChannel::SetError(Core::Error::Code code, const std::string& msg) {
    std::lock_guard<std::mutex> lock(_errorMutex);
    _lastError.code = code;
    _lastError.message = msg;
    _lastError.context = _impl ? _impl->channelId : std::string();
}

Core::Error TlsChannel::GetLastError() const {
    std::lock_guard<std::mutex> lock(_errorMutex);
    return _lastError;
}

}} // namespace MyProt::Transport
