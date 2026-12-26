# ADR-0026：精简版（UniProtoGate）范围与协议只读

| 项 | 内容 |
|----|------|
| 状态 | **已接受（ACCEPTED）** · 2026-11-26 |
| 日期 | 2026-11-26 |
| 相关文档 | [ADR-0025](./0025-dual-build-systems.md)（禁止用构建宏改变运行语义）· [ADR-0013](./0013-infrastructure-admission.md)（CI 门禁）· [UPSTREAM.md](../../UPSTREAM.md) |
| 提案来源 | 产品需要两个发行版本：完整版 MyProt 与只做「多协议 + 多设备采集」的精简版 UniProtoGate |

---

## 背景

完整版 MyProt 同时承担协议作者工具、仿真联调、北向 MQTT 发布与南向接入。现场交付时，大量能力并不需要，且协议可写会带来两个风险：

1. 现场误改内置协议，导致同一发布包在不同机器上行为不一致；
2. 协议 JSON 与代码契约强耦合，现场改协议后难以复现问题。

目标是把产品收敛为三个动作：**选协议 → 配设备与标签 → 看实时数据**，同时保持库层与上游可同步。

---

## 决策

### 1. 独立仓库分叉，而非单仓库双目标

精简版以独立仓库维护，产品级改名（solution、App 工程、EXE、打包、UI 品牌、日志），但 **C++ 命名空间与 include 路径保持 `MyProt`**，以降低库层同步成本。

被拒方案：单仓库双构建目标。理由是 UI 与 App 装配分叉会长期污染上游构建矩阵，且两套产物的测试矩阵难以隔离。

### 2. 用目标图收窄表达版本差异

精简版不引入 `UNIPROTOGATE_LITE` 之类的预处理宏。受 ADR-0025 约束，版本差异只允许通过：

- 目标图：`UniProtoGate.exe` 不编译 `SimApi.cpp`、`PreviewApi.cpp`、`MqttProbeApi.cpp`；
- 链接图：App 不链接 `myprot_northbound` / `myprot_southbound`；
- 运行时开关：`WebApiServer::SetProtocolsReadOnly(true)`。

被拒方案：用 `#ifdef` 编译出两套运行语义。理由是同一份源码在不同构建下行为不同，违反「定义即执行」与单一事实源。

### 3. 协议只读采用三层闭环

| 层 | 措施 |
|----|------|
| 声明 | `/health` 返回 `"edition":"lite"` 与 `"protocolsReadOnly":true` |
| 展示 | WebUI 协议页切换为只读 JSON 查看器，隐藏新建/删除/保存/回滚 |
| 兜底 | `PUT`/`DELETE` 协议与 backup restore 在服务端返回 403 |

设备与标签不在只读范围内：`PUT/DELETE /api/config/tags/<name>` 保持可写，否则现场无法完成设备接入。

### 4. 移除仿真运行时，保留仿真库给 E2E

产品 EXE 不再包含仿真控制面板与 `/api/sim/*`；`src/Simulation` 仍作为静态库被 `MyProt.E2E` 链接，通过 `AppContext::applySim` 回调注入仿真生命周期。这样既满足「精简版无仿真」，又不丢失端到端回归能力。

### 5. 环境变量采用新名优先、旧名回退

`UNIPROTOGATE_API_TOKEN` / `UNIPROTOGATE_LOG_LEVEL` / `UNIPROTOGATE_LOG_FILE` 为首选名，`MYPROT_*` 作为兼容回退。升级部署脚本无需一次性切换。

---

## 后果

- 精简版与上游在 `src/App`、`webui`、`scripts`、`docs` 上形成稳定分叉，漂移检查需按层判断；
- 新增协议只能通过发布包内置，现场无法扩展；这是产品边界，不是缺陷；
- 协议只读的最终证据是服务端 403，UI 隐藏只是体验优化；
- 若未来需要「可写协议的精简版」，应新增 edition 并重新评审本 ADR，而不是在构建脚本里临时打开写入口。

---

## 验证

| 项 | 结果 |
|----|------|
| 构建 | MSBuild v140 Release x64，`UniProtoGate.exe` 生成 |
| 单元测试 | Core / Engine / Transport / Service 共 4 套全绿 |
| E2E | `356 passed, 0 failed` |
| WebUI | 单测 `57 passed`，Vite 生产构建成功 |
| 契约冒烟 | `/health` edition=lite；协议 PUT/DELETE/restore 均 403；tags PUT 200 |
