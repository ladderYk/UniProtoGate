# 上游同步说明（UniProtoGate ← MyProt）

UniProtoGate 是 MyProt 的独立分叉仓库，不是单仓库内的第二个构建目标。

| 项 | 值 |
|----|----|
| 本仓库远程（`origin`） | `https://github.com/ladderYk/UniProtoGate.git` |
| 上游 | MyProt（完整版） |
| 上游远程（`upstream`） | `d:\workSpaces\c++\MyProt-master`（本地完整版仓库，供漂移检查） |
| 分叉提交 | `2ba7f9b` |
| 分叉方式 | `git clone` 到独立目录后做目标图裁剪与改名 |
| 产品入口 | `UniProtoGate.exe`（库工程与 C++ 命名空间仍为 `MyProt`） |

---

## 分层同步策略

| 层 | 目录 | 策略 |
|----|------|------|
| 核心库 | `src/Core`、`src/Engine`、`src/Transport`、`src/Gateway`、`src/Polling`、`src/Service` | **尽量同源**：上游修复优先 cherry-pick |
| 管理面 | `src/WebApi` | 同源，但保留精简版只读开关（`SetProtocolsReadOnly`）与采集变量维护模式开关（`SetVariablesOnlyMode`） |
| 仿真库 | `src/Simulation` | 同源；只被 E2E 链接，不进产品 EXE |
| 产品入口 | `src/App` | **已分叉**：移除仿真/北向/南向/预览装配，只保留轮询与配置管理；自有 `VariablesApi.cpp` 只替换 `tags.json` 的 `tags` 数组，配合 `UNIPROTOGATE_VARIABLES_ONLY` 实现现场分权 |
| 控制台 | `webui/` | **已分叉**：移除仿真、MQTT、南向、试渲染、变量追踪面板 |
| 配置 | `configs/protocols` | 与上游一致；协议内容视为发布物 |
| 脚本/文档 | `scripts/`、`docs/`、`README*` | 本仓自有，仅参考上游 |

---

## 漂移检查

```powershell
powershell -ExecutionPolicy Bypass -File scripts\check-upstream-drift.ps1
powershell -ExecutionPolicy Bypass -File scripts\check-upstream-drift.ps1 -Upstream D:\workSpaces\c++\MyProt-master
```

- 对比对象：核心库、管理面与内置协议目录的逐文件 SHA256；
- 退出码：`0` = 无漂移，`1` = 存在漂移（可用于 CI 提醒）；
- 输出按 `same / changed / forkOnly / upstreamOnly` 汇总，并列出差异文件名。

默认跳过 `build/`、`node_modules/` 与二进制文件。

---

## 同步流程

1. 在上游 MyProt 完成修复或特性，并跑通上游 CI；
2. 在 UniProtoGate 中 `git cherry-pick`，或按漂移报告手工应用；
3. 若改动触及 `src/App`、`webui/`、`configs` 的只读语义，先更新 ADR 再改代码；
4. 运行 `scripts/ci.ps1`，要求 8 个门禁步骤全绿；
5. 若引入新的上游模块，明确它属于「保留」还是「移除」，并同步更新 README 的保留/移除表。

---

## 禁止事项

1. **不要整体覆盖** `src/App/main.cpp`、`RuntimeGlue.cpp`、`AppContext.hpp` —— 上游版本会重新装配北向、南向与仿真。
2. **不要重新打开协议写入口** —— `PUT/DELETE /api/config/protocols/*` 与 restore 必须保持 403。
3. **不要用 `#ifdef` 区分精简版** —— 受 ADR-0025 约束，版本差异只能通过目标图与运行时开关表达。
4. **不要把 `src/Simulation` 链入 `UniProtoGate.exe`** —— 它只服务于 E2E。
