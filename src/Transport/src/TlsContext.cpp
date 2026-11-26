// src/Transport/src/TlsContext.cpp
// Client-side TLS context setup (ADR-0024).
//
// Design notes:
// - TLS 1.2+ only: SSLv2/v3 and TLS 1.0/1.1 are disabled. Industrial devices in
//   the field are increasingly TLS 1.2-only; allowing downgrades would defeat the
//   point of this ADR.
// - Verification is on by default. `caFile` selects a private CA bundle; when it
//   is empty the platform default trust store is used.
// - Client certificates are optional (mTLS): certFile and keyFile must be set
//   together (validated earlier, see SchemaChecker).
// - Errors are returned as text; callers map them to Core::Error.

#include "MyProt/Transport/TlsContext.hpp"

#if defined(MYPROT_HAS_OPENSSL)
#include <asio/error.hpp>
#include <asio/ip/address.hpp>
#include <asio/ssl/context.hpp>

// Static libraries do not propagate link inputs. These pragmas make the final
// executable pull in OpenSSL wherever Transport is linked (MSBuild, VS2015).
#if defined(_MSC_VER)
#pragma comment(lib, "libssl.lib")
#pragma comment(lib, "libcrypto.lib")
#pragma comment(lib, "crypt32.lib")
#pragma comment(lib, "ws2_32.lib")
#endif
#endif

namespace MyProt { namespace Transport {

bool TlsSupportBuilt() {
#if defined(MYPROT_HAS_OPENSSL)
    return true;
#else
    return false;
#endif
}

bool ConfigureClientTlsContext(void* sslContext,
                               const Core::TlsTransportConfig& config,
                               std::string& err) {
#if !defined(MYPROT_HAS_OPENSSL)
    (void)sslContext;
    (void)config;
    err = "TLS support is not built in (OpenSSL was not found at build time)";
    return false;
#else
    if (!sslContext) {
        err = "null TLS context";
        return false;
    }

    asio::ssl::context& ctx = *static_cast<asio::ssl::context*>(sslContext);
    asio::error_code ec;

    ctx.set_options(asio::ssl::context::default_workarounds
                        | asio::ssl::context::no_sslv2
                        | asio::ssl::context::no_sslv3
                        | asio::ssl::context::no_tlsv1
                        | asio::ssl::context::no_tlsv1_1,
                    ec);
    if (ec) {
        err = "TLS set_options failed: " + ec.message();
        return false;
    }

    if (config.verifyServer) {
        ctx.set_verify_mode(asio::ssl::verify_peer, ec);
        if (ec) {
            err = "TLS verify_peer failed: " + ec.message();
            return false;
        }
        if (!config.caFile.empty()) {
            ctx.load_verify_file(config.caFile, ec);
            if (ec) {
                err = "TLS load_verify_file failed (" + config.caFile
                    + "): " + ec.message();
                return false;
            }
        } else {
            // Platform default trust store. On a minimal install this may be
            // empty; the operator must then point caFile at a CA bundle.
            ctx.set_default_verify_paths(ec);
            if (ec) {
                err = "TLS default verify paths unavailable ("
                    + ec.message() + "); set transport.caFile";
                return false;
            }
        }
    } else {
        ctx.set_verify_mode(asio::ssl::verify_none, ec);
        if (ec) {
            err = "TLS verify_none failed: " + ec.message();
            return false;
        }
    }

    // Optional client certificate (mutual TLS).
    if (!config.certFile.empty()) {
        ctx.use_certificate_chain_file(config.certFile, ec);
        if (ec) {
            err = "TLS use_certificate_chain_file failed (" + config.certFile
                + "): " + ec.message();
            return false;
        }
    }
    if (!config.keyFile.empty()) {
        ctx.use_private_key_file(config.keyFile, asio::ssl::context::pem, ec);
        if (ec) {
            err = "TLS use_private_key_file failed (" + config.keyFile
                + "): " + ec.message();
            return false;
        }
    }

    return true;
#endif
}

bool IsIpLiteral(const std::string& host) {
#if defined(MYPROT_HAS_OPENSSL)
    asio::error_code ec;
    asio::ip::make_address(host, ec);
    return !ec;
#else
    (void)host;
    return false;
#endif
}

}} // namespace MyProt::Transport
