# ADR-0027：采集变量维护模式（现场运维分权）

| 项 | 内容 |
|----|------|
| 状态 | **已接受（ACCEPTED）** · 2026-12-26 |
| 日期 | 2026-12-26 |
| 相关文档 | [ADR-0026](./0026-lite-edition-scope.md)（精简版范围与协议只读）· [ADR-0008](./0008-management-plane-security.md)（管理面安全）· [UPSTREAM.md](../../UPSTREAM.md) |
| 提案来源 | 精简版部署到 Linux 现场主机后，需要让现场使用者只维护采集变量，而设备连接、韧性、管理面等工程态配置由工程人员锁定 |

---

## 背景

ADR-0026 将内置协议设为只读，但 `tags.json` 仍是单文件，同时承载 `devices` / `resilience` / `webApi` / `tags` 四块，且整份文件可写。现场使用者增删采集点位时，若直接编辑 `tags.json`，会连带改到设备连接地址、熔断阈值、管理面鉴权开关等工程态字段，带来误操作风险。

因此不能只按 `ConfigScope` 拦截（协议与 tags 两个 scope 粒度太粗），需要更细的「只改采集变量」权限。

---

## 决策

### 1. 运行时开关，不引入构建宏

与 ADR-0026 一致，版本/模式差异通过运行时开关表达，受 ADR-0025 约束：

- 环境变量 `UNIPROTOGATE_VARIABLES_ONLY=1`（或 `true`/`TRUE`/`yes`）在 `main.cpp` 读取，调用 `WebApiServer::SetVariablesOnlyMode(true)`；
- 默认关闭，保持工程态完整编辑能力与既有回归行为；
- `/health` 上报 `"variablesOnly":true|false`，供 WebUI 切换视图。

### 2. 后端锁整文件 + 开专用变量接口

| 层 | 措施 |
|----|------|
| 声明 | `/health` 返回 `"variablesOnly":true` |
| 拦截 | `WebApiServer` 在 `variablesOnly` 下对 `PUT`/`DELETE /api/config/tags/*` 及 `POST .../tags/*/backups/:tag/restore` 返回 403（与协议只读同样三层闭环；所有 GET 与 `/api/config/reload` 保留） |
| 专用写口 | App 层 `GET/PUT /api/variables`：读取磁盘现 `tags.json`，**仅替换 `tags` 数组**，保留 `devices`/`resilience`/`webApi`/`schemaVersion` 原样，再经 `ConfigStore::Save` 走完整校验→备份→原子写→热重载（失败自动回滚） |

`GET /api/variables` 返回 `{devices, tags}`（设备只读供选择）；`PUT /api/variables` 接受 `{"tags":[...]}`。工程态字段无论怎么调用 API 都碰不到，服务端 403 是最终兜底。

### 3. 前端职责分权与点位类型预设

- `/health` 的 `variablesOnly` 为真时，WebUI 用「采集变量」页（`VariablesPanel.vue`）替换工程态「配置」页，隐藏高级模式开关与工程态入口；总览快捷跳转统一收口到采集变量页。
- 「采集变量」页按设备协议提供**点位类型预设**（`webui/src/utils/pointPresets.js`，覆盖 6 份内置协议）：现场填设备、点位类型、变量名、地址与周期，预设通过 `buildTagFromPreset` 自动推导 `operation` / `variables` / `finalType` / `bitOffset` / `coalesce` / `writeOperation`。
- 选设备/点位类型时显示协议与点位用途提示，并实时预览自动生成的底层字段；工程态「操作名」/「写操作」下拉同样统一维护用途说明（`webui/src/utils/operationHelp.js`，与 `configs/protocols/*.json` 交叉校验）。

### 4. 与协议只读的关系

两层开关正交：`SetProtocolsReadOnly` 保护协议定义，`SetVariablesOnlyMode` 保护 `tags.json` 的工程态字段；两者均默认只在精简版产品入口装配。库层（`WebApiServer` / `ConfigStore`）只提供开关与通用能力，业务默认值留在 App 层。

---

## 后果

- 现场使用者只需理解「设备 + 点位类型 + 地址 + 周期」，不再接触协议操作名与底层变量；
- 工程态与现场态职责清晰，现场误操作改不坏设备连接与韧性参数；
- 预设与提示文案按内置协议维护，新增内置协议时需同步补 `pointPresets.js` 与 `operationHelp.js`；
- `PUT /api/variables` 的「读现文件→合并→保存」在 `Get` 与 `Save` 之间非原子，并发 PUT 存在丢失更新的低危竞态（管理面低频单人操作下可忽略）。

---

## 验证

| 项 | 结果 |
|----|------|
| 构建 | MSBuild v140 Release/Debug x64，`UniProtoGate.exe` 生成 |
| 单元测试 | 4 套全绿；E2E `356 passed, 0 failed` |
| WebUI | Vitest 7 文件 57 用例全绿（含 `pointPresets` / `operationHelp` / `i18n` 覆盖）；Vite 生产构建成功 |
| 契约实测 | `variablesOnly=1` 下 `/health` 上报 `variablesOnly:true`；PUT/DELETE tags 整文件、tags 回滚、协议写入均 403；`GET/PUT /api/variables` 仅替换 `tags` 数组，`devices`/`resilience`/`webApi` 未变；非法 body 400；默认模式行为不变 |
| CI 门禁 | `scripts/ci.ps1` 8/8 全绿 |
