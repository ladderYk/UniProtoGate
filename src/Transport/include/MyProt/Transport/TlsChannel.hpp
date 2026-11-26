// src/Transport/include/MyProt/Transport/TlsChannel.hpp
// TLS channel - asio::ssl::stream over TCP, async callback model (ADR-0010 §2,
// ADR-0024).
//
// Semantics deliberately mirror TcpChannel:
// - one in-flight request per channel (second request fails fast as Busy);
// - a steady_timer watchdog closes the socket on timeout, so every pending
//   operation completes with operation_aborted exactly once;
// - reconnect is ChannelManager's responsibility (no implicit re-send here).

#pragma once
#include <asio.hpp>

#include <atomic>
#include <memory>
#include <mutex>
#include <string>

#include "MyProt/Transport/IChannel.hpp"

namespace MyProt { namespace Transport {

/// TLS channel - client-side asio::ssl::stream<asio::ip::tcp::socket>.
/// When the build has no OpenSSL, Connect/SendReceive fail with NotImplemented
/// and a message that says TLS support was not compiled in.
class TlsChannel : public IChannel,
                   public std::enable_shared_from_this<TlsChannel> {
public:
    TlsChannel(asio::io_context& io,
               const Core::TlsTransportConfig& tlsConfig,
               const std::string& channelId);
    ~TlsChannel();

    void Connect(const Core::ConnectionConfig& endpoint,
                 std::chrono::milliseconds timeout,
                 ConnectHandler handler) override;

    void SendReceive(const Bytes& request,
                     std::shared_ptr<const Core::FramingConfig> framingConfig,
                     std::chrono::milliseconds timeout,
                     ReceiveHandler handler) override;

    /// One-way send: transmit and complete without reading a response.
    void Send(const Bytes& request,
              std::chrono::milliseconds timeout,
              SendHandler handler) override;

    void Disconnect() override;
    bool IsConnected() const override;
    Core::Error GetLastError() const override;

private:
    struct Impl;
    void SetError(Core::Error::Code code, const std::string& msg);

    std::unique_ptr<Impl> _impl;
    std::atomic<bool> _connected;
    mutable std::mutex _errorMutex;
    Core::Error _lastError;

    TlsChannel(const TlsChannel&) = delete;
    TlsChannel& operator=(const TlsChannel&) = delete;
};

}} // namespace MyProt::Transport
