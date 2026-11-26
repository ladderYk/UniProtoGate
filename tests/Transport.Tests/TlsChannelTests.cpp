// tests/Transport.Tests/TlsChannelTests.cpp — TLS 通道单元测试 (ADR-0024)
//
// The TLS cases need OpenSSL at build time (MYPROT_HAS_OPENSSL). Without it the
// channel compiles to a stub, and only StubReportsNotImplemented runs — which is
// exactly what a Windows build without OpenSSL should observe.

#include "MiniTest.hpp"
#include "MyProt/Transport/TlsChannel.hpp"
#include "TlsTestCerts.hpp"

#include <asio.hpp>
#include <chrono>
#include <cstdio>
#include <fstream>
#include <memory>
#include <string>
#include <vector>

#if defined(MYPROT_HAS_OPENSSL)
#include <asio/ssl.hpp>
#endif

namespace {

using MyProt::Core::Bytes;
using MyProt::Transport::TlsChannel;

#if defined(MYPROT_HAS_OPENSSL)

bool WritePem(const std::string& path, const char* pem) {
    std::ofstream out(path.c_str(), std::ios::binary | std::ios::trunc);
    if (!out) return false;
    out << pem;
    return out.good();
}

/// 本地 TLS 回显服务端: 完成握手 -> 读 3 字节 -> 写回 4 字节定长帧。
class TlsEchoServer {
public:
    explicit TlsEchoServer(asio::io_context& io, bool requireClientCert = false)
        : _io(io)
        , _ctx(asio::ssl::context::tls_server)
        , _acceptor(io)
        , _responded(false)
        , _requireClientCert(requireClientCert) {}

    ~TlsEchoServer() {
        std::remove(_certPath.c_str());
        std::remove(_keyPath.c_str());
    }

    /// certPem/keyPem 为空时用主 fixture (SAN 含 IP:127.0.0.1);
    /// 传入不含 IP 的 fixture 可验证 IP 身份校验确实生效。
    bool Start(std::string& err, const char* certPem = 0, const char* keyPem = 0) {
        _certPath = "myprot_tls_test_cert.pem";
        _keyPath = "myprot_tls_test_key.pem";
        if (!WritePem(_certPath, certPem ? certPem : MyProt::TestTls::CertPem())
                || !WritePem(_keyPath, keyPem ? keyPem : MyProt::TestTls::KeyPem())) {
            err = "无法写入测试证书文件";
            return false;
        }

        asio::error_code ec;
        _ctx.set_options(asio::ssl::context::default_workarounds
                             | asio::ssl::context::no_sslv2
                             | asio::ssl::context::no_sslv3
                             | asio::ssl::context::no_tlsv1
                             | asio::ssl::context::no_tlsv1_1,
                         ec);
        if (ec) { err = "set_options: " + ec.message(); return false; }
        _ctx.use_certificate_chain_file(_certPath, ec);
        if (ec) { err = "use_certificate_chain_file: " + ec.message(); return false; }
        _ctx.use_private_key_file(_keyPath, asio::ssl::context::pem, ec);
        if (ec) { err = "use_private_key_file: " + ec.message(); return false; }

        if (_requireClientCert) {
            // mTLS: 要求客户端出示证书, 并用同一自签 fixture 作为信任锚。
            _ctx.set_verify_mode(asio::ssl::verify_peer
                                     | asio::ssl::verify_fail_if_no_peer_cert, ec);
            if (ec) { err = "set_verify_mode: " + ec.message(); return false; }
            _ctx.load_verify_file(_certPath, ec);
            if (ec) { err = "load_verify_file: " + ec.message(); return false; }
        }

        _acceptor.open(asio::ip::tcp::v4(), ec);
        if (ec) { err = "open: " + ec.message(); return false; }
        _acceptor.set_option(asio::socket_base::reuse_address(true), ec);
        _acceptor.bind(asio::ip::tcp::endpoint(asio::ip::tcp::v4(), 0), ec);
        if (ec) { err = "bind: " + ec.message(); return false; }
        _acceptor.listen(128, ec);
        if (ec) { err = "listen: " + ec.message(); return false; }

        AcceptOne();
        return true;
    }

    unsigned short Port() const { return _acceptor.local_endpoint().port(); }
    const std::string& CertPath() const { return _certPath; }
    const std::string& KeyPath() const { return _keyPath; }
    bool Responded() const { return _responded; }
    const Bytes& Request() const { return _request; }

private:
    void AcceptOne() {
        std::shared_ptr<asio::ssl::stream<asio::ip::tcp::socket> > stream =
            std::make_shared<asio::ssl::stream<asio::ip::tcp::socket> >(_io, _ctx);
        _acceptor.async_accept(stream->lowest_layer(),
            [this, stream](const asio::error_code& aec) {
                if (aec) return;
                stream->async_handshake(asio::ssl::stream_base::server,
                    [this, stream](const asio::error_code& hec) {
                        if (hec) return;
                        std::shared_ptr<Bytes> buf = std::make_shared<Bytes>(3);
                        asio::async_read(*stream, asio::buffer(*buf),
                            [this, stream, buf](const asio::error_code& rec, std::size_t n) {
                                if (rec) return;
                                buf->resize(n);
                                _request = *buf;
                                static const unsigned char kReply[4] = {0x10, 0x20, 0x30, 0x40};
                                asio::async_write(*stream, asio::buffer(kReply, 4),
                                    [this](const asio::error_code&, std::size_t) {
                                        _responded = true;
                                    });
                            });
                    });
            });
    }

    asio::io_context& _io;
    asio::ssl::context _ctx;
    asio::ip::tcp::acceptor _acceptor;
    std::string _certPath;
    std::string _keyPath;
    Bytes _request;
    bool _responded;
    bool _requireClientCert;
};

std::shared_ptr<const MyProt::Core::FramingConfig> FixedFraming(int bytes) {
    std::shared_ptr<MyProt::Core::FramingConfig> framing =
        std::make_shared<MyProt::Core::FramingConfig>();
    framing->type = MyProt::Core::FramingType::Fixed;
    framing->fixed.fixedLength = bytes;
    return framing;
}

struct RoundTripResult {
    bool connected;
    bool gotResponse;
    MyProt::Core::Error::Code errorCode;
    std::string errorMessage;
    Bytes response;
    RoundTripResult()
        : connected(false), gotResponse(false)
        , errorCode(MyProt::Core::Error::Code::InternalError) {}
};

/// 连接 -> SendReceive 3 字节 -> 期望 4 字节定长回复。
RoundTripResult RunRoundTrip(asio::io_context& io,
                             const std::string& host,
                             unsigned short port,
                             const MyProt::Core::TlsTransportConfig& tls,
                             std::chrono::milliseconds timeout) {
    std::shared_ptr<TlsChannel> channel =
        std::make_shared<TlsChannel>(io, tls, "tls-roundtrip");
    MyProt::Core::ConnectionConfig endpoint;
    endpoint.host = host;
    endpoint.port = port;

    RoundTripResult result;
    channel->Connect(endpoint, timeout,
        [&result, channel, timeout](MyProt::Core::Expected<void> cr) {
            result.connected = cr.has_value();
            if (!cr.has_value()) {
                result.errorCode = cr.error().code;
                result.errorMessage = cr.error().message;
                return;
            }
            channel->SendReceive(Bytes{0x01, 0x02, 0x03}, FixedFraming(4), timeout,
                [&result](MyProt::Core::Expected<Bytes> rr) {
                    if (rr.has_value()) {
                        result.gotResponse = true;
                        result.response = rr.value();
                    } else {
                        result.errorCode = rr.error().code;
                        result.errorMessage = rr.error().message;
                    }
                });
        });
    io.run();
    return result;
}

#endif  // MYPROT_HAS_OPENSSL

} // namespace

#if !defined(MYPROT_HAS_OPENSSL)

// 未编译 TLS 支持时: Connect 必须快速失败为 NotImplemented, 而不是崩溃或挂起。
TEST(TlsChannelTest, StubReportsNotImplemented) {
    asio::io_context io;
    MyProt::Core::TlsTransportConfig tls;
    std::shared_ptr<TlsChannel> channel =
        std::make_shared<TlsChannel>(io, tls, "tls-stub");
    MyProt::Core::ConnectionConfig endpoint;
    endpoint.host = "127.0.0.1";
    endpoint.port = 443;

    bool called = false;
    MyProt::Core::Error::Code code = MyProt::Core::Error::Code::InternalError;
    channel->Connect(endpoint, std::chrono::milliseconds(100),
        [&](MyProt::Core::Expected<void> cr) {
            called = true;
            if (!cr.has_value()) code = cr.error().code;
        });
    io.run();

    EXPECT_TRUE(called);
    EXPECT_TRUE(code == MyProt::Core::Error::Code::NotImplemented);
}

#else

// verifyServer=false: 握手 + 定长请求/响应全链路.
TEST(TlsChannelTest, SendReceiveRoundTripWithoutVerification) {
    asio::io_context io;
    TlsEchoServer server(io);
    std::string err;
    ASSERT_TRUE(server.Start(err));

    MyProt::Core::TlsTransportConfig tls;
    tls.verifyServer = false;
    const RoundTripResult result = RunRoundTrip(
        io, "127.0.0.1", server.Port(), tls, std::chrono::milliseconds(2000));

    EXPECT_TRUE(result.connected);
    EXPECT_TRUE(result.gotResponse);
    EXPECT_TRUE(result.errorMessage.empty());
    ASSERT_EQ(result.response.size(), static_cast<std::size_t>(4));
    EXPECT_TRUE(result.response[0] == 0x10);
    EXPECT_TRUE(result.response[3] == 0x40);
    EXPECT_TRUE(server.Responded());
    ASSERT_EQ(server.Request().size(), static_cast<std::size_t>(3));
    EXPECT_TRUE(server.Request()[0] == 0x01);
}

// verifyServer=true + caFile=自签证书: 证书链与主机名 (localhost) 均校验通过.
TEST(TlsChannelTest, SendReceiveRoundTripWithCaFile) {
    asio::io_context io;
    TlsEchoServer server(io);
    std::string err;
    ASSERT_TRUE(server.Start(err));

    MyProt::Core::TlsTransportConfig tls;
    tls.verifyServer = true;
    tls.caFile = server.CertPath();
    const RoundTripResult result = RunRoundTrip(
        io, "localhost", server.Port(), tls, std::chrono::milliseconds(2000));

    EXPECT_TRUE(result.connected);
    EXPECT_TRUE(result.gotResponse);
    EXPECT_TRUE(result.errorMessage.empty());
}

// verifyServer=true + IP 主机: 证书 SAN 中的 IP 必须被校验 (X509_check_ip_asc).
TEST(TlsChannelTest, VerifiesIpAddressInCertificate) {
    asio::io_context io;
    TlsEchoServer server(io);
    std::string err;
    ASSERT_TRUE(server.Start(err));

    MyProt::Core::TlsTransportConfig tls;
    tls.verifyServer = true;
    tls.caFile = server.CertPath();
    const RoundTripResult result = RunRoundTrip(
        io, "127.0.0.1", server.Port(), tls, std::chrono::milliseconds(2000));

    EXPECT_TRUE(result.connected);
    EXPECT_TRUE(result.gotResponse);
    EXPECT_TRUE(result.errorMessage.empty());
}

// 链可信但证书 SAN 不含目标 IP: IP 身份校验必须拒绝 (回归保护).
TEST(TlsChannelTest, RejectsCertificateForDifferentIp) {
    asio::io_context io;
    TlsEchoServer server(io);
    std::string err;
    ASSERT_TRUE(server.Start(err, MyProt::TestTls::NoIpCertPem(),
                            MyProt::TestTls::NoIpKeyPem()));

    MyProt::Core::TlsTransportConfig tls;
    tls.verifyServer = true;
    tls.caFile = server.CertPath();      // 链校验会通过, 只有 IP 身份校验能拦住
    const RoundTripResult result = RunRoundTrip(
        io, "127.0.0.1", server.Port(), tls, std::chrono::milliseconds(2000));

    EXPECT_FALSE(result.connected);
    EXPECT_FALSE(result.gotResponse);
}

// mTLS: 服务端要求客户端证书, 客户端 certFile+keyFile 同时提供 -> 全链路成功.
TEST(TlsChannelTest, MtlsRoundTripWithClientCertificate) {
    asio::io_context io;
    TlsEchoServer server(io, true /*requireClientCert*/);
    std::string err;
    ASSERT_TRUE(server.Start(err));

    MyProt::Core::TlsTransportConfig tls;
    tls.verifyServer = true;
    tls.caFile = server.CertPath();
    tls.certFile = server.CertPath();
    tls.keyFile = server.KeyPath();
    const RoundTripResult result = RunRoundTrip(
        io, "localhost", server.Port(), tls, std::chrono::milliseconds(2000));

    EXPECT_TRUE(result.connected);
    EXPECT_TRUE(result.gotResponse);
    EXPECT_TRUE(result.errorMessage.empty());
}

// mTLS 负向: 服务端要求客户端证书, 客户端未提供 -> 不得拿到成功响应.
TEST(TlsChannelTest, MtlsRejectsClientWithoutCertificate) {
    asio::io_context io;
    TlsEchoServer server(io, true /*requireClientCert*/);
    std::string err;
    ASSERT_TRUE(server.Start(err));

    MyProt::Core::TlsTransportConfig tls;
    tls.verifyServer = true;
    tls.caFile = server.CertPath();      // 只信任服务端, 不出示客户端证书
    const RoundTripResult result = RunRoundTrip(
        io, "localhost", server.Port(), tls, std::chrono::milliseconds(2000));

    EXPECT_FALSE(result.gotResponse);
}

// verifyServer=true + 默认信任库: 自签证书必须被拒绝 (证明校验真的生效).
TEST(TlsChannelTest, HandshakeRejectsUntrustedCertificate) {
    asio::io_context io;
    TlsEchoServer server(io);
    std::string err;
    ASSERT_TRUE(server.Start(err));

    MyProt::Core::TlsTransportConfig tls;
    tls.verifyServer = true;                 // caFile 为空 -> 系统默认信任库
    const RoundTripResult result = RunRoundTrip(
        io, "localhost", server.Port(), tls, std::chrono::milliseconds(2000));

    EXPECT_FALSE(result.connected);
    EXPECT_FALSE(result.gotResponse);
    EXPECT_TRUE(result.errorCode == MyProt::Core::Error::Code::ConnectionRefused
                || result.errorCode == MyProt::Core::Error::Code::ConfigError);
}

#endif
