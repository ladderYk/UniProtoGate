# UniProtoGate — 精简版协议网关

**简体中文** | [English](README.md)

UniProtoGate 是 [MyProt](../MyProt-master) 的**精简发行版**：保留「配置驱动的多协议、多设备采集」主干，内置 6 份协议定义并**只读保护**；移除北向 MQTT、南向接入、协议仿真与试渲染等扩展面。

目标场景只有一个：**选协议 → 配设备与标签 → 看实时数据**。不需要改协议、不需要写代码、不需要现场仿真。

---

## 保留与移除

### 保留

| 能力 | 说明 |
|------|------|
| 配置驱动协议引擎 | 请求模板 + 变量池 + 派生表达式，C++11 实现，协议由 JSON 描述 |
| 6 份内置协议 | `mitsubishi-mc-3e`、`modbus-tcp`、`omron-fins-tcp`、`s7-1200`、`seer`、`twincat-ads` |
| 多设备采集 | `configs/tags.json` 中的 `devices`，可增删改，支持批量轮询与分组 |
| 标签与写入 | 标签定义、读/写操作、写回读（`readBack`）、质量码与最新值缓存 |
| 实时监控 | WebUI 实时值、质量、时间戳；SSE 推送 |
| 配置管理 | 设备/标签配置的增删改、备份、回滚、热重载 |
| 深度校验 | 保存前 Schema + 语义 + 试渲染校验，错误配置直接阻断 |
| 管理面安全 | Token 鉴权、速率限制、Crash 诊断（管理面为明文 HTTP；南向设备通道可选 TLS） |
| 可观测性 | 结构化日志、`/metrics`（Prometheus）、`/health` |

### 移除

| 已移除 | 原因 |
|--------|------|
| 北向 MQTT 发布 | 精简版只做本地采集与控制台展示，不承担上行集成 |
| 南向 MQTT / TCP / HTTP Pull 接入 | 数据来源只保留「网关主动轮询」 |
| 协议仿真器（产品运行时） | 不需要在网关进程内合成从站；E2E 仍用 `Simulation` 库做回归 |
| 试渲染 / 响应预览 API | 属于协议开发工具，随「协议只读」一起移除 |
| MQTT 探针面板 | 依赖北向 MQTT |
| 协议新增 / 修改 / 删除 / 回滚 | 内置协议由发布包提供，运行时只读 |

> 源码中的 `src/Simulation` 仍然保留，但**只被 E2E 测试链接**，不会进入 `UniProtoGate.exe`。

---

## 快速开始

### 构建

要求 Visual Studio 2015（v140，C++11）与 Windows SDK 8.1+。

```bat
scripts\build.bat Release x64
```

产物：

```
build\Release\x64\bin\UniProtoGate.exe
build\Release\x64\bin\tests\MyProt.*.Tests.exe
build\Release\x64\bin\MyProt.E2E.exe
```

> 库工程、测试工程与 C++ 命名空间仍使用 `MyProt` 前缀，便于与上游同步；对外交付物只有 `UniProtoGate.exe`。

### 运行

```bat
build\Release\x64\bin\UniProtoGate.exe --config configs --port 8080
```

- 无参数：使用当前目录下的 `configs/`，管理面监听 `127.0.0.1:8080`
- `--config <dir>`：指定配置目录（建议使用纯 ASCII 路径，见「已知限制」）
- `--port N`：管理面端口
- `--bind <ipv4>`：管理面绑定地址（默认 `127.0.0.1`，仅环回；远程访问需显式设 `0.0.0.0` 并开启鉴权）
- `--version` / `--help`：版本与参数

浏览器打开 `http://127.0.0.1:8080` 进入管理控制台。

### 管理面只读契约

网关启动时会调用 `SetProtocolsReadOnly(true)`，并通过 `/health` 对外声明：

```json
{"status":"ok","version":"2.1.0-rc.1","authRequired":false,"tls":false,
 "edition":"lite","protocolsReadOnly":true,"variablesOnly":false}
```

| 请求 | 结果 |
|------|------|
| `GET /api/config/protocols` | 200（可查看） |
| `GET /api/config/protocols/<name>` | 200 |
| `PUT /api/config/protocols/<name>` | **403** |
| `DELETE /api/config/protocols/<name>` | **403** |
| `POST /api/config/protocols/<name>/backups/<tag>/restore` | **403** |
| `PUT/DELETE /api/config/tags/<name>` | 200（设备与标签仍可编辑） |

WebUI 读取 `/health` 后会把协议页切换为**只读 JSON 查看器**：隐藏新建、删除、保存与回滚入口，并在编辑器状态栏提示「只读 — 内置协议不可修改」。服务端 403 是最终兜底，即使绕过 UI 直接调用 API 也无法修改协议。

---

## 目录结构

```
UniProtoGate/
├── UniProtoGate.sln          # Windows 主构建入口
├── CMakeLists.txt            # Linux / CI 构建入口
├── src/
│   ├── Core/                 # Expected<T,E>、配置 POCO、日志、指标
│   ├── Transport/            # IChannel、TCP/TLS/串口、成帧
│   ├── Engine/               # 请求构建、响应解析、表达式
│   ├── Service/              # 配置存储、深度校验、目录加载
│   ├── Gateway/              # 协议门面、连接池、读/写服务
│   ├── Polling/              # 分组轮询与最新值缓存
│   ├── WebApi/               # REST 管理面（含协议只读开关）
│   ├── Simulation/           # 仅 E2E 使用的仿真库
│   └── App/                  # UniProtoGate 生产入口 + RuntimeGlue
├── configs/
│   ├── protocols/*.json      # 6 份内置协议（只读）
│   └── tags.json             # 设备、标签、WebApi、韧性配置（可写）
├── webui/                    # Vue 3 + Element Plus 管理控制台
├── scripts/
│   ├── build.bat             # MSBuild 构建
│   ├── ci.ps1                # 构建 + 单测 + E2E + WebUI + API 冒烟
│   ├── smoke.ps1             # 精简版只读契约冒烟
│   └── package-windows.ps1   # 生成 dist zip + sha256
├── docs/                     # 设计文档（含上游完整版参考章节）
└── UPSTREAM.md               # 与 MyProt 上游的同步与漂移说明
```

---

## 回归与打包

```powershell
# 一键门禁：构建 + 4 个单测 + E2E + WebUI 单测/构建 + 只读契约冒烟
powershell -ExecutionPolicy Bypass -File scripts\ci.ps1

# 仅跑精简版契约冒烟（要求已构建）
powershell -ExecutionPolicy Bypass -File scripts\smoke.ps1

# 打包：dist\UniProtoGate-<version>-Windows-x64.zip + .sha256
powershell -ExecutionPolicy Bypass -File scripts\package-windows.ps1
```

当前基线：单元测试 4 个套件全绿，E2E `356 passed, 0 failed`，WebUI 单测 `57 passed`，API 冒烟 9 项全过。

---

## 采集变量维护模式（现场运维分权）

面向「只让现场使用者维护采集变量」的场景，可通过环境变量开启：

```bat
set UNIPROTOGATE_VARIABLES_ONLY=1
build\Release\x64\bin\UniProtoGate.exe --config configs --port 8080
```

开启后 `/health` 上报 `"variablesOnly":true`，前后端按职责分权：

| 面 | 工程态（默认关闭时） | 采集变量模式（开启后） |
|----|------|------|
| 内置协议 | 只读（403） | 只读（403） |
| `devices` / `resilience` / `webApi` | 可编辑 | **锁定**，整份 `tags.json` 的 PUT/DELETE/回滚一律 403 |
| 采集变量 `tags` | 随 `tags.json` 编辑 | 仅经 `PUT /api/variables` 维护 `tags` 数组 |
| WebUI | 总览 / 实时监控 / 配置（协议 + 设备与标签） | 总览 / 实时监控 / **采集变量**（点位类型预设 + 增删改，隐藏高级模式） |

- `GET /api/variables` 返回 `{devices, tags}`（设备只读供选择）；`PUT /api/variables` 接收 `{"tags":[...]}`，服务端读取现 `tags.json`、**仅替换 `tags` 数组**，其余字段原样保留，并复用 `ConfigStore::Save` 的校验→备份→原子写→热重载（失败自动回滚）。
- WebUI 的「采集变量」页按设备协议提供**点位类型预设**（如 Modbus 保持寄存器 UInt16、S7 DB 字、SEER 机器人状态），使用者只需填设备、点位类型、变量名、地址与周期，预设自动推导 `operation` / `variables` / `finalType` / `coalesce` 等底层字段；选设备/点位类型时显示协议与点位用途提示，并实时预览自动生成的底层字段。
- 工程态「设备与标签」页的「操作名」/「写操作」下拉同样带用途说明（展开选项即可看到每个操作的功能码、读写方向、数据类型与所需地址参数），选中后在下方显示完整说明。
- 默认不开启，保持工程态完整编辑能力与既有回归行为。

## Linux 部署（采集程序）

Linux 构建使用 CMake（C++11，仅依赖 pthread，可选 OpenSSL），产物为单个 `UniProtoGate` + `configs/` + `webui/dist/`：

```bash
cmake -S . -B build-linux -DCMAKE_BUILD_TYPE=Release \
      -DMYPROT_BUILD_TESTS=OFF -DMYPROT_WITH_TLS=OFF
cmake --build build-linux -j$(nproc)
cmake --install build-linux --prefix /opt/uniprotogate
```

运行（**配置目录请用纯 ASCII 路径**，见下方已知限制）：

```bash
cd /opt/uniprotogate
UNIPROTOGATE_VARIABLES_ONLY=1 ./bin/UniProtoGate --config configs --port 8080
```

浏览器访问 `http://<主机IP>:8080` 进入「采集变量」维护页。若需从其他主机访问管理面，在 `configs/tags.json` 的 `webApi.bindAddress` 设为 `0.0.0.0` 并设 `requireAuth=true` + 环境变量 `UNIPROTOGATE_API_TOKEN`。

## 已知限制

1. **配置目录请使用纯 ASCII 路径**。当前版本在非 ASCII 路径（例如用户名含中文的 `%TEMP%`）下枚举 `protocols/` 会失败，网关将以退出码 2 结束。`scripts/smoke.ps1` 因此把临时配置放在仓库的 `build/` 下。
2. **协议不可新增**。需要新协议或协议调试工具，请使用完整版 MyProt。
3. **不含北向/南向/仿真**。相关管理 API 与 UI 面板已从产品中移除。
4. **CMake 通道未在本机验证**。本机只验证了 MSBuild（v140）；CMake 目标已同步改名，但需在具备 cmake 的 Linux/CI 环境实测。

---

## 与上游的关系

UniProtoGate 从 MyProt 的提交 `2ba7f9b` 分叉，采用「独立仓库」而非单仓库双目标：

- **库层**（Core / Engine / Transport / Gateway / Polling / Service / WebApi）尽量与上游保持一致，便于同步修复；
- **产品层**（App / webui / scripts / docs）允许分叉，并以 ADR 记录差异；
- 同步流程、漂移检查与冲突处理见 [UPSTREAM.md](UPSTREAM.md)。

设计决策见 [docs/adr/0026-lite-edition-scope.md](docs/adr/0026-lite-edition-scope.md)。
