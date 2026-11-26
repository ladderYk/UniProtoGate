// src/Transport/include/MyProt/Transport/TlsContext.hpp
// Client-side TLS context configuration shared by TlsChannel and the southbound
// HTTP puller (ADR-0024).
//
// The context is passed as void* so this header never exposes OpenSSL/asio::ssl
// types to translation units that do not need them. When the build has no
// OpenSSL, TlsSupportBuilt() returns false and configuration fails with a clear
// message instead of a link error.

#pragma once
#include <string>

#include "MyProt/Core/Config.hpp"

namespace MyProt { namespace Transport {

/// True when this build was compiled with OpenSSL (MYPROT_HAS_OPENSSL).
bool TlsSupportBuilt();

/// Configure a client SSL context from config.
/// `sslContext` must point to an asio::ssl::context when TLS support is built.
/// Returns false and fills `err` on any certificate / option failure.
bool ConfigureClientTlsContext(void* sslContext,
                               const Core::TlsTransportConfig& config,
                               std::string& err);

/// True when `host` is an IP literal (SNI and hostname verification are skipped).
bool IsIpLiteral(const std::string& host);

}} // namespace MyProt::Transport
