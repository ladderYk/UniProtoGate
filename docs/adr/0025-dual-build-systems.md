# ADR-0025：双构建系统（Windows 解决方案 + Linux CMake）

| 项 | 内容 |
|----|------|
| 状态 | **已接受（ACCEPTED）** · 2026-11-25 |
| 日期 | 2026-11-25 |
| 相关文档 | [ADR-0013](./0013-infrastructure-admission.md)（本 ADR 取代其 §2.1）· [ADR-0010](./0010-vs2015-cpp11-toolchain.md)（§5 工具链/构建）· [ADR-0015](./0015-service-engine-dependency-direction.md)（构建文件须同步列文件）· [ADR-0024](./0024-southbound-tls.md)（OpenSSL 可选依赖）· [architecture/01](../architecture/01_Design_Philosophy_and_TechStack.md) · [architecture/05](../architecture/05_Observability_Config_Build.md) |
| 提案来源 | 架构评审（2026-11-25）：ADR-0013 规定"构建系统唯一为 `MyProt.sln`"，但仓库实际已存在顶层 `CMakeLists.txt`、Linux CI 通道与 Linux/ARM 发布脚本，**规则与事实长期不一致** |

---

## 背景

### 1. 规则原文

[ADR-0013 §2.1](./0013-infrastructure-admission.md) 决策：

- 构建系统**唯一**为 `MyProt.sln`；
- 若要恢复 CMake，须先补齐顶层 `CMakeLists.txt`、修正各级相对路径、明确 asio 获取方式、在**能真正执行 cmake 的环境**完成一次构建验证，**并以新 ADR 重新引入**。

### 2. 实际发生的事

恢复条件在后续迭代中**已全部满足**，但缺少最后一步"新 ADR"：

| 恢复条件 | 落地情况 | 证据 |
|----------|----------|------|
| 顶层 CMakeLists | 仓库根 `CMakeLists.txt`（331 行），统一 10 个静态库 + App + 6 个单测 + E2E | `CMakeLists.txt` |
| 路径与依赖获取 | 头文件目录、`third_party/asio`、`find_package(OpenSSL QUIET)` 均已就位；Linux 构建通过 | `scripts/ci-linux.sh` |
| 真实环境构建验证 | Linux CI 通道（CMake + GCC，6 个单测 + E2E） | `.github/workflows/ci.yml` |
| 新 ADR | **缺失** | 本 ADR 补齐 |

此外，CMake 已不只是"验证工具"：Linux 发布包与 ARM 交叉编译都由它产出（`scripts/package-linux.sh`、`package-linux-arm64.sh`、`package-linux-armv7.sh`），各 ADR 的"验证"节也长期以 Linux/CMake 构建作为证据（自 ADR-0016 起）。

### 3. 结论

规则必须追上事实，否则"ADR 是事实源"这一治理前提失效：后续任何技术选择都可以援引"既成事实"绕过裁决。本 ADR 不新增能力，只把已稳定的双构建格局写成规则。

---

## 决策

### 2.1 按平台分工，各自唯一

| 平台 | 交付 / 开发构建 | 工具链 | 角色 |
|------|------------------|--------|------|
| Windows | `MyProt.sln` | MSVC **v140**（VS2015 Update 3），Win32 + x64 | 客户交付、开发者本机构建、Windows CI |
| Linux | 顶层 `CMakeLists.txt` | CMake ≥ 3.13 + GCC/Clang，C++11 | 客户交付（tar.gz）、CI、ARM64/ARMv7 交叉编译 |

- 两套构建**共享同一份源码树与头文件目录**：不复制源文件、不引入第二套目录组织、不生成代码。
- "唯一"按平台成立：Windows 不允许出现第二个交付构建，Linux 不允许出现第二份 CMake 体系。
- CMake 中的 `if(WIN32)` 分支仅服务 CI 与本地排查，**不构成 Windows 交付承诺**；Windows 发布物只能由 `MyProt.sln` 产出。
- 本 ADR **取代 ADR-0013 §2.1** 中"唯一构建系统 / CMake 须以新 ADR 重新引入"的表述。ADR-0013 §2.2（空壳测试禁止）、§2.3（CI 门禁）、§2.4（依赖准入）**继续有效**，其中 §2.3 的门禁范围扩展为两个平台。

### 2.2 等价性契约（必须始终成立）

- **目标集合一致**：

  | 类别 | 目标 |
  |------|------|
  | 静态库 | `Core` / `Engine` / `Transport` / `Gateway` / `Polling` / `Service` / `Simulation` / `WebApi` / `Northbound` / `Southbound` |
  | 应用 | `MyProt.App`（生产入口） |
  | 测试 | `MyProt.{Core,Engine,Service,Transport,Northbound,Southbound}.Tests` + `MyProt.E2E` |

- **文件清单同步**：新增 / 删除 / 改名源文件时，`.vcxproj` 与 `CMakeLists.txt` 必须在**同一个提交**内同步（ADR-0015 已对 Service 提出同样要求，此处推广到全部模块）。CI 的双平台编译是唯一兜底。
- **差异只允许出现在构建描述层**：工具链、依赖发现方式（vendoring vs `find_package`）、产物布局。禁止用 `#ifdef` 区分构建系统来改变运行语义；平台/功能宏只允许 `_WIN32` 与 `MYPROT_HAS_OPENSSL`。
- **版本号唯一**：`src/Core/include/MyProt/Core/Version.hpp` 是唯一版本源 —— CMake 在配置期解析宏，MSBuild 直接编译该头文件。包名、`--version`、`/health` 与打包脚本不得各自维护版本字面量。
- 任一平台编译失败即视为该提交失败；不接受"Linux 绿、Windows 红"长期共存。

### 2.3 工具集与可选依赖

- **Windows**：v140 仍是交付硬约束。CI 的 hosted runner 不预装 v140，Windows 通道用 `/p:PlatformToolset=v143` 覆盖工具集，**只验证源码与工程文件完整**，不改变开发者本地的 v140 构建链（ADR-0010 继续有效）。
- **OpenSSL**：两个构建系统都把它当**可选依赖**，语义必须一致 —— 找到则定义 `MYPROT_HAS_OPENSSL` / `MyProtHasOpenSsl=true` 并启用 TLS；未找到则 `TlsChannel` 编译为 `NotImplemented` 桩，其余功能不受影响（ADR-0024）。CMake 在未找到时输出 WARNING，MSBuild 侧由 `MyProt.OpenSSL.props` 静默降级为 no-op；差异仅限"是否提示"。
- **版本门槛**：CMake ≥ 3.13（`-S/-B` 与 `OpenSSL::SSL` 导入目标）；C++ 标准固定 C++11，禁止提升 `CMAKE_CXX_STANDARD`。

### 2.4 验证与准入

- 每次 push / PR 由 `.github/workflows/ci.yml` 执行三条独立通道：
  - `linux`：CMake + GCC，6 个单测 + E2E；
  - `windows`：MSBuild + v143 覆盖；
  - `webui`：Vitest 单测 + Vite 生产构建。
- 本地门禁保持 `scripts/ci.ps1`（Windows）与 `scripts/ci-linux.sh`（Linux），退出码契约不变（0 = 全绿，非 0 = 失败步骤数）。
- `scripts/ci-linux.sh` 是 Linux 侧唯一入口；流水线不得绕过它直接拼接零散命令。

---

## 影响

| 类别 | 变化 |
|------|------|
| 构建 | 双系统合法化；`CMakeLists.txt` 从"残留物"变为 Linux 侧正式构建描述 |
| 规则 | ADR-0013 §2.1 被取代；§2.2–§2.4 保留 |
| 文档 | architecture/01 技术栈表、architecture/02 目录结构、architecture/05 §13.1 与本 ADR 对齐；英文镜像同步 |
| 运行时 | **无行为变更** |

### 明确的不进范围

- Windows 上的 CMake 交付路径（如未来需要，另出 ADR 并完成 v140 验证）。
- 覆盖率、性能基线纳入门禁（仍待定）。
- 构建缓存 / 分布式编译（ccache、sccache）与包管理器（Conan/vcpkg）不引入。

---

## 复审触发条件

- 任一平台出现第二套构建描述（例如 Linux 新增 Bazel/Meson）；
- 出现无法在两侧对齐的目标（例如 Windows 专属库）；
- 放弃 VS2015/v140，或 CI 能原生运行 v140。