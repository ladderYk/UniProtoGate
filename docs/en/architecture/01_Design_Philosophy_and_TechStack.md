# MyProtV2 — Design Philosophy & Tech Stack

> **Part of**: the MyProtV2 architecture design series
> **Next**: [Layered Architecture & Directory Structure](./02_Layered_Architecture.md)
>
> *Translation note: this is an English mirror; the Chinese original is
> [01_Design_Philosophy_and_TechStack.md](../../architecture/01_Design_Philosophy_and_TechStack.md).*

---

## 1. Design philosophy & core principles

### 1.1 Design philosophy

| Principle | Meaning | How it lands |
|------|------|----------|
| **Define-to-execute** | All protocol behavior is described by JSON; the engine has zero hardcoding | `RequestBuilder` single-pass expansion of `requestTemplate` (the calc second-pass scan is reserved, see 02_Engine "v1 boundary") |
| **Separation of concerns** | Transport / protocol / scheduling / presentation are each independent | Modular layering, one-way dependencies |
| **Program to interfaces** | Each layer exposes an interface; implementations are replaceable | `IChannel` / `IFrameParser` / `ProtocolLookup` / `ChannelFactory` (callback injection), etc. |
| **Fail-Fast** | Config errors are rejected at startup | `ConfigDirectoryLoader` does parse + deep validation in one pass, exiting 2 on failure |
| **Defensive programming** | All external input is untrusted | `Expected<T,E>` runs through the whole chain; no exceptions thrown |

### 1.2 Coding rules

- All I/O operations must be asynchronous (asio completion handlers, trailing `std::function<void(Expected<T>)>`); blocking the I/O thread is forbidden; composition logic is expressed via handler chains + `asio::steady_timer` + `shared_ptr`-held state (ADR-0010 §2).
- **Known exception (the only one)**: `Southbound::HttpPuller` runs a blocking HTTP/1.1 client on a dedicated worker thread ([ADR-0023](../../adr/0023-southbound-http-pull.md) *zh* §2.3). Rationale: under C++11, keep-alive / chunked decoding / timeouts read as straight-line code with a much smaller regression surface than an async state machine; the thread boundary is confined to the adapter, and frames plus health signals are posted back through `io_context::post`, so the watchdog and `TagValueSink` stay single-threaded. Constraint: **must not spread** — a second synchronous adapter requires a new ADR first, and blocking calls on the io_context thread remain forbidden.
- Shared state is lifetime-managed by `shared_ptr`; raw pointers flowing across modules are forbidden; handlers capture `shared_ptr` to extend the lifetime of async operations.
- Public interfaces must not throw exceptions; internally `assert` / `precondition` are allowed but must not leak.
- Public headers must not include platform-specific code (`<windows.h>`, etc.).
- **C++11 / VS2015 discipline** (ADR-0010 §1): C++14/17/20 features are banned (generic lambdas, relaxed constexpr, `std::optional`/`variant`/`span`/`string_view`/`filesystem`); optional values use `Core::Optional<T>`, byte views use `Core::ByteView`, error handling uses the hand-written `Core::Expected<T>`; `constexpr` is written with a single return statement; aggregate initialization does not rely on edge-case behavior predating U3.

---

## 2. Tech stack

> **Adjudication source**: [ADR-0010](../../adr/0010-vs2015-cpp11-toolchain.md) *zh* (source delivery must compile under VS2015). All dependencies are vendored under `third_party/` (customer builds have zero network dependencies); versions marked "candidate" are subject to the M0 milestone's VS2015 compile-verification result.

| Category | Choice | Version requirement | Notes |
|------|------|----------|------|
| Compiler | MSVC (VS2015) | **v140, Update 3** (`_MSC_FULL_VER` ≥ 190024215) | Delivery hard constraint; Win32 + x64 |
| Language standard | C++11 | C++11 only, higher-standard features banned | Gaps filled by hand-written Core facilities (Expected/Optional/ByteView) |
| Build system | Windows: VS2015 solution (sole); Linux: CMake ([ADR-0025](../../adr/0025-dual-build-systems.md)) | `.sln` + `.vcxproj` (v140, Win32 + x64); `CMakeLists.txt` (CMake ≥ 3.13, GCC/Clang, incl. ARM cross-compilation) | Both share one source tree and must keep the same target set and file lists; CMake does not produce Windows deliverables (ADR-0013 §2.1 is superseded by ADR-0025) |
| Dependency management | **third_party vendoring** | Versions and provenance recorded in `third_party/README.md` | No vcpkg; upgrades must re-pass VS2015 compile verification |
| Async I/O | standalone asio | vendored (already VS2015-compile-verified) | Callback API only, coroutines not enabled; `ASIO_STANDALONE` (per-bus strand withdrawn, see ADR-0002 §6) |
| JSON | nlohmann/json | **3.7.3** | The last version line supporting VS2015; config loading (the hot path does not touch JSON) |
| Logging | in-house `Core::Log` facade (`LOG_*` macros) | Core header-only | Synchronous output to stdout / file rotation (in-house, no external log dependency) |
| HTTP server | in-house HTTP/1.1 server (`WebApiServer`) + minimal in-house HTTP client (`HttpPuller`) | WebApi / Southbound modules | cpp-httplib 0.14.3 needs C++14, not introduced; management-plane TLS reserved (ADR-0008); southbound HTTPS pull implemented (ADR-0023 / ADR-0024) |
| TLS | OpenSSL | 1.1.1+ / 3.x (system install or OpenSSL-Win64) | Implemented: `TlsChannel` and HTTPS pull share `TlsContext` (TLS 1.2+, CA/host-name/SNI, mTLS, ADR-0024); compiles to a `NotImplemented` stub when OpenSSL is absent |
| Error handling | hand-written `Expected<T>` | Core header-only | Replaces tl::expected (VS2015 compile risk) |
| Config reload | `ConfigStore` explicit reload | Service module | No file watching introduced; triggered by PUT /api/config, POST /api/config/reload |
| Testing | in-house E2E suite (`src/Tests/E2EMain.cpp`) + in-house MiniTest unit tests | MyProt.E2E standalone process / tests/ | E2E shares the RuntimeGlue assembly with production; unit tests need no external framework (MiniTest.hpp); Mocks are hand-written fakes (trompeloeil removed) |
| Performance testing | google-benchmark | **not introduced** | Currently unit tests only |

---

> **Doc version**: v4.1 (southbound TLS per ADR-0024 and dual build systems per ADR-0025 are reflected in the current state)
> **Next**: [Layered Architecture & Directory Structure](./02_Layered_Architecture.md)
