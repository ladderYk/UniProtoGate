# ADR-0024: Southbound TLS implementation and configuration contract (TlsChannel + HTTPS pull)

| Item | Content |
|------|---------|
| Status | **ACCEPTED** · 2026-11-10 |
| Date | 2026-11-10 |
| Related | [Config_Schema §2.1/§4.2](../Config_Schema.md) · [ADR-0002](./0002-transport-abstraction.md) · [ADR-0004](./0004-timeout-retry-budget.md) · [ADR-0008](./0008-management-plane-security.md) · [ADR-0010](./0010-vs2015-cpp11-toolchain.md) · [ADR-0023](./0023-southbound-http-pull.md) |
| Proposal source | [ROADMAP](../../ROADMAP.md) P0: field devices and REST gateways increasingly require TLS 1.2+; ADR-0002 reserved `TlsChannel` but shipped only a stub, and ADR-0023's HTTP pull accepted `http://` only |

---

## Context

The transport abstraction (ADR-0002) wrote `TransportType::Tls` and the `transport.tls` config block into the contract from the start, but two implementation gaps remained:

1. `TlsChannel` was only a `NotImplemented` stub: `transport.type = "Tls"` passed validation and parsing, then `Connect` failed at runtime;
2. `HttpPuller` (ADR-0023) parsed `http://` only and rejected `https://` as an invalid URL.

Field demand is concrete: many PLCs, vision devices and edge gateways expose only `opc.tcp`, HTTPS REST, or a private TLS port with client certificates; industrial switches also commonly require TLS 1.0/1.1 to be disabled. Leaving TLS as a stub means those devices can only be attached through an external protocol converter, which contradicts the "configuration is integration" positioning.

This ADR decides the **scope, configuration contract, validation semantics and build integration** of southbound TLS. Management-plane (WebApi) TLS is out of scope and remains reserved per ADR-0008.

## Decision

### 2.1 Client TLS channel: `TlsChannel` implements `IChannel`

`TlsChannel` is **fully isomorphic** to `TcpChannel` from the caller's perspective:

- The constructor takes `Core::TlsTransportConfig`; `Connect(ConnectionConfig, timeout, handler)` covers **DNS resolution + TCP connect + TLS handshake** under one deadline. Timeouts map to `Error::Code::Timeout`, certificate/handshake failures to `ConnectionRefused`, and context setup failures to `ConfigError`.
- After the handshake, `SendReceive` behaves exactly like `TcpChannel`: **one in-flight request per channel** (immediate `Busy` otherwise), watchdog expiry closes the underlying socket, and framing reuses the shared `StreamFrameComplete` / `StreamMaxFrameSize` (`StreamFraming.hpp`) — there is no TLS-specific framing.
- Every `Connect` rebuilds the `ssl::stream`: an SSL object left behind by a failed handshake must not be reused, otherwise a half-handshaken state leaks into the reconnect.
- TLS 1.2+ only: `no_sslv2 | no_sslv3 | no_tlsv1 | no_tlsv1_1`. This is a hard constraint, not a switch — allowing a downgrade would defeat the purpose of the whole implementation.

### 2.2 Verification semantics: on by default, explainable layer by layer

| Case | Behavior |
|------|----------|
| `verifyServer=true` + non-empty `caFile` | Verify the chain against that trust anchor **and** verify the certificate host name (`host_name_verification`) |
| `verifyServer=true` + empty `caFile` | Use the platform default trust store (`set_default_verify_paths`) |
| `verifyServer=true` + host is an IP literal | Verify the IP in the certificate SAN with `X509_check_ip_asc` (`host_name_verification` supports IP natively); the chain is verified as well |
| `verifyServer=false` | `verify_none`, intended only for isolated-network debugging; the loader must warn |
| `certFile` / `keyFile` both set | Enable mTLS and present the client certificate; setting only one is a configuration error |
| Host is a DNS name | Send SNI (`SSL_set_tlsext_host_name`) for virtual hosts and SNI-routed devices; SNI is independent of `verifyServer` |

> Implementation note: the TLS context must be configured **before** constructing `asio::ssl::stream`. `SSL_new` copies the current `verify_mode` onto the SSL object, and a later `set_verify_callback` only replaces the callback while keeping that mode; configuring after stream creation silently disables `verify_peer` (this defect was caught by the self-signed HTTPS test case).

### 2.3 Configuration contract: protocol-level `transport.tls` mirrors device-level `pull.http.tls`

```jsonc
// Protocol file: carry an existing binary protocol over TLS
"transport": {
  "type": "Tls",
  "defaultPort": 8443,
  "caFile": "/etc/myprot/plant-ca.pem",
  "certFile": "",            // optional: mTLS client certificate
  "keyFile": "",
  "verifyServer": true
}
```

```jsonc
// tags.json: HTTPS REST pull
"pull": {
  "type": "http",
  "http": {
    "url": "https://10.0.0.21:8443/api/values",
    "tls": {
      "caFile": "/etc/myprot/plant-ca.pem",
      "verifyServer": true
    }
  }
}
```

- Field names, defaults and semantics are identical in both places (one `TlsTransportConfig` POCO), avoiding the "one contract for channels, another for HTTP" split.
- `pull.http.tls` takes effect only when `url` starts with `https://`; when it is configured for an `http://` URL the fields are ignored (not an error, so switching schemes for debugging stays easy).
- URL default ports: `http://` → 80, `https://` → 443; the `Host` header omits the port at the default port, as RFC 7230 expects.
- `transport.tls.defaultPort` still follows ADR-0012 appendix A.1: when the device `connection.port=0` the protocol-level `defaultPort` is used, and if both are 0 the connection fails (no implicit 443).

### 2.4 HTTPS pull: reuse the same HTTP client

`HttpPuller` does not introduce a second HTTP implementation; TLS is a **transport-layer branch** inside the existing `HttpExchange`:

- `ParseUrl` gains a `bool& tls` overload and `Endpoint` carries the `tls` flag; `BuildHttpRequest` uses it to pick the default port.
- The same connection object owns an `asio::ssl::stream<tcp::socket&>`; request writes, response reads and the Content-Length / chunked state machine all run through the same code, with only the underlying stream type differing.
- The keep-alive reuse condition adds `_connectedTls == tls`: a plaintext connection must never be reused as a TLS one (or vice versa).
- When the build has no OpenSSL, `https://` fails at runtime with an explicit error ("HTTPS requires TLS support, but this build has no OpenSSL"); it **never silently downgrades to plaintext**.

### 2.5 Failure and reconnect: keep the existing budget model

- Handshake failures, expired/untrusted certificates, host-name mismatches and handshake timeouts all count as one **connection failure**, handled by `ChannelManager`'s next reconnect and the `resilience` retry budget (ADR-0004); the TLS layer never retries on its own.
- `TlsChannel` does not cache failure state across `Connect` calls: every reconnect resolves and handshakes again, so a rotated certificate recovers automatically.
- Certificate files are read once when the process starts / the channel is constructed; runtime hot reload is not supported in this version and a certificate rotation requires a restart (registered as a follow-up).

### 2.6 Build integration: optional dependency, stub when missing

| Build system | Integration |
|--------------|-------------|
| MSBuild (VS2015, primary path) | `MyProt.OpenSSL.props` probes `C:\Program Files\OpenSSL-Win64` or `third_party\openssl`; when found it defines `MYPROT_HAS_OPENSSL`, adds the include/lib directories, and copies the DLLs to `OutDir` after Build; override with `/p:MyProtOpenSslRoot=<path>` |
| CMake | `MYPROT_WITH_TLS` (default ON) + `find_package(OpenSSL QUIET)`; when found, link `OpenSSL::SSL` / `OpenSSL::Crypto` as `PUBLIC` and propagate `MYPROT_HAS_OPENSSL` to dependents |
| OpenSSL not found | Compile the `TlsChannel` stub: `TlsSupportBuilt()==false`, `Connect` returns `NotImplemented`; everything else (including plaintext HTTP pull) keeps working |

"Optional dependency + compile-time degradation" was chosen over a hard link requirement: the repository's admission rule (ADR-0013) requires dependencies to link out of the box, but Windows development machines do not necessarily have OpenSSL installed; a hard dependency would break the first build after clone, while a TLS-less build still covers the vast majority of Modbus/S7 scenarios.

## Alternatives considered (rejected)

- **Switch to Schannel / mbedTLS / wolfSSL**: asio's `ssl::stream` binds to OpenSSL only; another backend would require rewriting the TLS branches of `TlsChannel` and `HttpExchange`, and OpenSSL 1.0.2/1.1 prebuilt packages are the most mature for the VS2015 toolchain (ADR-0010).
- **Shell out to `openssl s_client`**: no connection reuse, no fine-grained host-name/SNI control, and subprocess management pollutes the shutdown sequence.
- **Make `TcpChannel` "transparently upgrade" to HTTPS**: the TLS handshake is connection semantics; placing it in `SendReceive` would split one timeout budget into two and violate ADR-0004's deadline propagation.
- **Default `verifyServer` to false**: contrary to secure-by-default; field debugging can opt out explicitly and accept the loader warning.
- **Write a separate HTTP client for HTTPS pull**: chunked / keep-alive / timeout semantics would fork into two sources of truth, which ADR-0023 already rejected.

## Consequences

- `Config_Schema.md` §2.1: the `Tls` block confirms `defaultPort` / `certFile` / `keyFile` / `caFile` / `verifyServer`; §4.2: `url` accepts `https://`, gains a `tls` sub-object, and the transport limitations drop "no TLS".
- `modules/03_Transport.md`: `TlsChannel` moves from stub to implementation (handshake, host-name verification, SNI, mTLS, error mapping).
- `modules/12_Southbound.md`: HTTP pull documents `https://` and the TLS-aware keep-alive reuse rule.
- Validation rules (`ValidationIssue`): remove `tls.not_implemented`; add `tls.client_pair` (cert/key must be paired) and `tls.verify_server` (warning when verification is disabled); `tls.ca_file` keeps "missing file is a warning only".
- Build docs and `README`: document the OpenSSL location, the `MYPROT_WITH_TLS` switch and the stub behavior.
- Tests: `tests/Transport.Tests/TlsChannelTests.cpp` (round trip without verification, round trip with a CA file, untrusted certificate rejection, stub behavior) and `tests/Southbound.Tests/HttpPullTests.cpp` (HTTPS probe success / verification disabled / default trust store rejecting the self-signed certificate). The self-signed fixture lives in `tests/TlsTestCerts.hpp` and is test-only.

## Known limitations and review triggers

- Management-plane (WebApi) TLS remains disabled and reserved per ADR-0008; southbound TLS does not change the management-plane security boundary.
- No CRL / OCSP, no certificate hot reload, no TLS session resumption, no custom cipher suites; if the field requires them, extend `transport.tls` through a separate ADR.
- Windows needs OpenSSL-Win64 installed or a vendored `third_party\openssl`; when a TLS protocol is configured but the build lacks OpenSSL, runtime returns `NotImplemented` and loading does not block other devices.
- If "multiple devices sharing a TLS session with one HTTPS host" becomes necessary, or if OpenSSL 1.0.2 field packages behave differently from 3.x during the handshake, revisit the build integration and context configuration strategy in this ADR.

---

> **Related**: [Config_Schema.md](../Config_Schema.md) · [ADR-0002 Transport abstraction](./0002-transport-abstraction.md) · [ADR-0023 Southbound HTTP pull](./0023-southbound-http-pull.md) · [Documentation index](../../README.md)
