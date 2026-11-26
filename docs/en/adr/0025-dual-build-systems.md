# ADR-0025: Dual build systems (Windows solution + Linux CMake)

| Item | Content |
|------|---------|
| Status | **ACCEPTED** · 2026-11-25 |
| Date | 2026-11-25 |
| Related | [ADR-0013](./0013-infrastructure-admission.md) (this ADR supersedes its §2.1) · [ADR-0010](./0010-vs2015-cpp11-toolchain.md) (§5 toolchain/build) · [ADR-0015](./0015-service-engine-dependency-direction.md) (build files must list files together) · [ADR-0024](./0024-southbound-tls.md) (OpenSSL as an optional dependency) · [architecture/01](../architecture/01_Design_Philosophy_and_TechStack.md) · [architecture/05](../architecture/05_Observability_Config_Build.md) |
| Origin | Architecture review (2026-11-25): ADR-0013 states that `MyProt.sln` is the **only** build system, yet the repo already has a top-level `CMakeLists.txt`, a Linux CI channel and Linux/ARM packaging scripts — **the rule and reality have diverged for a long time** |

---

## Background

### 1. What the rule says

[ADR-0013 §2.1](./0013-infrastructure-admission.md) decided:

- The **only** build system is `MyProt.sln`;
- Reintroducing CMake requires a top-level `CMakeLists.txt`, corrected relative paths, a defined asio acquisition method, one verified build **in an environment that can actually run cmake**, and **a new ADR**.

### 2. What actually happened

All restoration conditions have been met, except the final "new ADR" step:

| Condition | Status | Evidence |
|-----------|--------|----------|
| Top-level CMakeLists | Repo-root `CMakeLists.txt` (331 lines): 10 static libs + App + 6 unit-test executables + E2E | `CMakeLists.txt` |
| Paths and dependency acquisition | Include directories, `third_party/asio`, `find_package(OpenSSL QUIET)` in place; Linux build passes | `scripts/ci-linux.sh` |
| Real-environment build verification | Linux CI channel (CMake + GCC, 6 unit suites + E2E) | `.github/workflows/ci.yml` |
| New ADR | **Missing** | Filled in by this ADR |

CMake is also no longer merely a verification tool: Linux release packages and ARM cross-compilation are produced by it (`scripts/package-linux.sh`, `package-linux-arm64.sh`, `package-linux-armv7.sh`), and the "Verification" sections of ADRs since ADR-0016 have relied on Linux/CMake builds.

### 3. Conclusion

The rule must catch up with reality; otherwise the premise that "ADRs are the source of truth" collapses and future choices can bypass adjudication by citing established practice. This ADR adds no capability — it writes the already-stable dual-build layout down as a rule.

---

## Decision

### 2.1 One build per platform

| Platform | Delivery / developer build | Toolchain | Role |
|----------|----------------------------|-----------|------|
| Windows | `MyProt.sln` | MSVC **v140** (VS2015 Update 3), Win32 + x64 | Customer delivery, local developer builds, Windows CI |
| Linux | Top-level `CMakeLists.txt` | CMake ≥ 3.13 + GCC/Clang, C++11 | Customer delivery (tar.gz), CI, ARM64/ARMv7 cross-compilation |

- Both builds **share one source tree and the same include directories**: no copied sources, no second directory layout, no generated code.
- "One" holds per platform: Windows must not gain a second delivery build, and Linux must not gain a second CMake hierarchy.
- The `if(WIN32)` branches in CMake exist only for CI and local diagnosis; they are **not a Windows delivery commitment**. Windows artifacts are produced only by `MyProt.sln`.
- This ADR **supersedes ADR-0013 §2.1** (the "single build system / CMake must be reintroduced by a new ADR" clause). ADR-0013 §2.2 (no shell tests), §2.3 (CI gate) and §2.4 (dependency admission) **remain in force**; the §2.3 gate now spans both platforms.

### 2.2 Equivalence contract (must always hold)

- **Identical target set**:

  | Kind | Targets |
  |------|---------|
  | Static libraries | `Core` / `Engine` / `Transport` / `Gateway` / `Polling` / `Service` / `Simulation` / `WebApi` / `Northbound` / `Southbound` |
  | Application | `MyProt.App` (production entry) |
  | Tests | `MyProt.{Core,Engine,Service,Transport,Northbound,Southbound}.Tests` + `MyProt.E2E` |

- **File lists move together**: adding, deleting or renaming a source file must update both `.vcxproj` and `CMakeLists.txt` **in the same commit** (ADR-0015 already requires this for Service; this ADR extends it to every module). Dual-platform CI is the only safety net.
- **Differences are allowed only in the build-description layer**: toolchain, dependency discovery (vendoring vs `find_package`) and artifact layout. Using `#ifdef` to distinguish build systems and change runtime semantics is forbidden; only `_WIN32` and `MYPROT_HAS_OPENSSL` are allowed as platform/feature macros.
- **One version source**: `src/Core/include/MyProt/Core/Version.hpp` is the only place a release version lives — CMake parses its macros at configure time and MSBuild compiles the header directly. Package names, `--version`, `/health` and packaging scripts must not carry their own version literals.
- A compile failure on either platform fails the commit; "Linux green, Windows red" must not persist.

### 2.3 Toolchain and optional dependencies

- **Windows**: v140 remains a hard delivery constraint. Hosted CI runners do not ship v140, so the Windows channel overrides the toolset with `/p:PlatformToolset=v143`; that **verifies sources and project files only** and does not change the developer's local v140 chain (ADR-0010 remains in force).
- **OpenSSL**: both build systems treat it as an **optional dependency** with identical semantics — when found, define `MYPROT_HAS_OPENSSL` / `MyProtHasOpenSsl=true` and enable TLS; when absent, `TlsChannel` compiles to a `NotImplemented` stub and every other feature keeps working (ADR-0024). CMake emits a WARNING when it is missing; the MSBuild side degrades silently to a no-op via `MyProt.OpenSSL.props`. The only permitted difference is whether a notice is printed.
- **Version floor**: CMake ≥ 3.13 (`-S/-B` and the `OpenSSL::SSL` imported target); C++ stays at C++11 and `CMAKE_CXX_STANDARD` must not be raised.

### 2.4 Verification and admission

- Every push / PR runs three independent channels in `.github/workflows/ci.yml`:
  - `linux`: CMake + GCC, 6 unit suites + E2E;
  - `windows`: MSBuild with the v143 override;
  - `webui`: Vitest unit tests + Vite production build.
- Local gates remain `scripts/ci.ps1` (Windows) and `scripts/ci-linux.sh` (Linux), with the same exit-code contract (0 = all green, non-zero = number of failed steps).
- `scripts/ci-linux.sh` is the only Linux entry point; pipelines must not bypass it by stitching ad-hoc commands.

---

## Consequences

| Kind | Change |
|------|--------|
| Build | Dual systems become legitimate; `CMakeLists.txt` turns from "leftover" into the official Linux build description |
| Rules | ADR-0013 §2.1 is superseded; §2.2–§2.4 stay |
| Docs | architecture/01 tech-stack table, architecture/02 directory tree and architecture/05 §13.1 are aligned with this ADR; English mirrors updated |
| Runtime | **No behavioral change** |

### Explicitly out of scope

- A Windows CMake delivery path (would need its own ADR and a v140 verification).
- Coverage and performance baselines in the gate (still pending).
- Build caches / distributed compilation (ccache, sccache) and package managers (Conan/vcpkg) are not introduced.

---

## Revisit triggers

- A second build description appears on either platform (for example Bazel/Meson on Linux);
- A target cannot be aligned across the two builds (for example a Windows-only library);
- VS2015/v140 is dropped, or CI can run v140 natively.