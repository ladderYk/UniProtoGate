# WebUI 使用指南

基于 Vue 3 + Element Plus 的配置与监控前端，位于 `webui/`。产物 `webui/dist/` 由 C++ `WebApiServer` 直接托管（`webApi.webRoot`，默认 `webui/dist`）。

> 精简版（Lite）：内置协议由发布包提供、运行时只读；不提供协议新增/修改/删除、仿真器面板、MQTT 测试面板与试渲染/响应预览等协议开发工具。本次交付新增「采集变量维护模式」与操作名/点位提示。

## 启动与构建

```bash
cd webui
npm install
npm run dev        # 开发模式, 5173, /api 与 /health 代理到 127.0.0.1:8080
npm run build      # 产物 dist/, base='./' 支持子路径部署
npm run test       # Vitest 单元测试
```

生产构建由 `scripts/ci.ps1`（`WebUI.Build`）与 `webui/build.ps1` 调用；单元测试由 `scripts/ci.ps1`（`WebUI.Unit`）调用。当前 7 个测试文件、57 个用例全绿：

| 测试文件 | 覆盖 |
|----------|------|
| `i18n.test.js` | 所有字面量 `t()` key 在 `en.js` 中有译文 |
| `pointPresets.test.js` | 点位类型预设目录、`buildTagFromPreset` 展开、协议/点位提示完整性 |
| `operationHelp.test.js` | 操作名用途说明与协议定义交叉核对（不缺不漏不陈旧） |
| `tagBatch.test.js` | 批量新增的类型宽度/地址步长/命名模板/粘贴解析 |
| `protocol.test.js` | operationProfiles 解析合并 |
| `lineDiff.test.js` | 备份回滚的行级 diff |
| `useRuntimeStatus.test.js` | 运行状态快照聚合 |

`vite.config.js`：开发代理 `/api` → `127.0.0.1:8080`，`fs.allow: ['..']` 以允许 import 仓库内 `configs/protocols/*.json`；生产 `base: './'`，面板按页异步拆 chunk。

## 导航与页面结构

顶部导航按任务分组，默认落地 **总览**，之后在 `localStorage`（`upg.ui.view`）记住上次页面。

| 分组 | 页面 | 功能 |
|------|------|------|
| 总览 | 总览 (Overview) | 状态卡、开始使用（清单/就绪摘要）、配置健康、设备概览、配置包导入导出 |
| 运行 | 实时监控 (Live) | SSE 实时值、迷你趋势图、行内写与写入抽屉 |
| 配置 | 配置 (Config) | 同一工作台内切换「协议」与「设备与标签」两个子页 |
| 维护 | 采集变量 (Variables) | **仅采集变量维护模式出现**：点位类型预设 + 变量增删改 |

- 工程态（默认）：导航为「总览 / 运行 / 配置」，顶栏有高级模式开关、手动热重载、帮助、退出登录、中英切换。
- 采集变量维护模式（`UNIPROTOGATE_VARIABLES_ONLY=1`，见 [采集变量维护模式](#采集变量维护模式)）：读取 `/health` 的 `variablesOnly` 后，配置页被「采集变量」页取代，隐藏高级模式开关与工程态配置入口；总览的快捷跳转也统一收口到采集变量页。

配置页的两个子页由 `PageHeader` 右侧分段控件切换（默认协议）；旧版保存的 `protocols` / `tags` 视图键在启动时迁移为 `config` + 对应子页。内置协议只读，协议页切换为**只读 JSON 查看器**（由 `/health` 的 `protocolsReadOnly` 驱动），不提供新建/删除/保存/回滚入口；设备与标签子页仍可编辑。

### 简单模式与高级模式

顶栏「简单 / 高级」开关（`upg.ui.advanced`，默认简单；采集变量模式下隐藏）决定低频入口是否出现：

- **简单模式**：协议页只保留表单与可视化编辑，隐藏页面级「表单 / JSON」切换、握手「JSON 模式」和请求模板「原始文本」；工具栏只留「保存」，自检 / 历史备份 / 删除收进「更多」下拉。
- **高级模式**：恢复上述全部入口，适合排障。配置文件 JSON 损坏时，JSON 编辑入口无条件保留以便修复。
- 质量码在界面上统一显示为「正常 / 异常 / 不确定」，引擎与 API 仍使用 `Good` / `Bad` / `Uncertain`。

## 采集变量维护模式

面向「现场使用者只维护采集变量」的分权场景，由后端环境变量 `UNIPROTOGATE_VARIABLES_ONLY=1` 开启（详见 [README.zh.md](../README.zh.md#采集变量维护模式现场运维分权)）。后端锁死整份 `tags.json` 的 PUT/DELETE/回滚，仅开放 `GET/PUT /api/variables` 维护 `tags` 数组；前端提供 `VariablesPanel.vue`。

- **只读设备清单**：`GET /api/variables` 返回 `{devices, tags}`，设备列表只读供选择，现场无法改连接参数。
- **点位类型预设**：按设备协议给出预设目录（`webui/src/utils/pointPresets.js`，覆盖 6 份内置协议），如 Modbus 保持寄存器 UInt16 / Int32 / Float、线圈 Bool、S7 DB 字/位/浮点、SEER 机器人状态/位置/电量。使用者只填「设备 + 点位类型 + 变量名 + 地址 + 周期」，预设通过 `buildTagFromPreset` 自动推导 `operation` / `variables` / `finalType` / `bitOffset` / `coalesce` / `writeOperation` 等底层字段。
- **选中即提示**：选设备后显示协议级提示（寻址约定，如「寄存器号按 1 寄存器 = 2 字节自动换算」）；选点位类型后显示该点位类型的用途说明；表单底部实时预览自动生成的底层字段。
- **增删改与保存**：支持变量表格的新增/编辑/删除、唯一性检查与「放弃修改」；保存走 `PUT /api/variables` → `ConfigStore::Save` 完整校验→备份→原子写→热重载，失败展示结构化校验清单。

预设与提示文案均为中文原文即 i18n key，中英双语；`pointPresets.js` 为纯函数模块，供面板与单测共用。

## 操作名与点位提示

为降低现场/工程人员理解成本，两处下拉均带用途说明，文案集中在 `webui/src/utils/operationHelp.js`（按协议 + 操作名组织，与内置只读协议一一对应，中文即 i18n key）：

- **工程态「设备与标签」页的「操作名」/「写操作」下拉**（`TagsForm.vue`）：展开选项即在每个操作名下方显示灰色用途说明（功能码/命令、读写方向、数据类型、所需地址参数）；选中后在下拉下方以浅色提示条显示完整说明。新增内置协议时在此补一份映射即可。
- **采集变量页的设备/点位类型下拉**：见上一节，协议提示来自 `pointPresets.js` 的 `PROTOCOL_HINTS`，点位类型提示来自每个预设的 `hint`。

## 总览与首次使用

总览页是首次配置的主入口，不使用强制遮罩或分步弹窗：

- **状态卡行**：设备在线/总数、正常点位/总数、协议数，点击可跳到对应页面。
- **开始使用**（0/4）：未就绪时展开四步清单（至少 1 个协议 → 至少 1 个设备 → 至少 1 个标签 → 至少 1 个正常值），每步带一键跳转；全部完成后自动折叠为一行「配置已就绪」。已配置但无正常值时提示检查连接或地址配置。
- **配置健康**：标签配置的校验错误/警告数与最近一次热重载结果。
- **配置包**：导出/导入配置包。
- **设备概览表**：设备 ID、协议、标签数、正常/异常、最后更新时间，点击行定位到该设备。

运行状态统一由 `useRuntimeStatus` 每 5 秒轮询（页面隐藏时暂停），顶栏、总览与实时监控共用同一份快照，避免重复请求触发限流。实时监控开启 SSE 后，推送直接写入这份快照并暂停 REST 快照轮询（停止推送或离开页面时恢复并立即补一次）。

所有配置保存成功后自动触发热重载；也可手动 `POST /api/config/reload`。

## 构建与产物体积

- **Element Plus 按需注册**：`webui/src/element.js` 列出模板实际使用的组件及其样式入口；新增 `<el-xxx>` 时须在 `COMPONENTS` 与样式导入两处各加一行。`ElInput` / `ElSelect` 仍走全局注册，供 `controlled-input-fix.js` 覆盖。
- **面板异步加载**：`App.vue` 用 `defineAsyncComponent` 拆出配置工作台、采集变量、实时监控三个页面；总览与登录页保持同步导入，保证首屏。
- 实测（vite build）：入口 JS ≈ 569KB（gzip ≈ 210KB），入口 CSS ≈ 180KB（gzip ≈ 25KB）；配置工作台独立 chunk ≈ 169KB（gzip ≈ 53KB），采集变量页 ≈ 14KB（gzip ≈ 5KB），进入对应页才加载。

## 设计系统

- `webui/src/styles/tokens.css`：自研组件的色值/度量来源（`--mp-*`），与 Element Plus 默认视觉对齐；深色顶栏单独使用 `--mp-topbar-*` 一组 token。
- `webui/src/style.css`：全局基础与 `.btn` 按钮体系。
- 新组件不硬编码色值；数值与标识符（协议名、操作名、变量名、表达式、寄存器值）统一使用 `--mp-font-mono`。

## 交互约定

- 长表单页使用 `PageHeader`（标题 / 说明 / 状态 / 右侧动作）与吸顶工具栏；协议页为带序号的三个步骤页签（1 传输与成帧 → 2 操作定义 → 3 协议变量），每段底部给出「下一步」按钮；标签编辑的段内页签为吸顶分段控件。
- 设备与标签页的设备视图不使用页签：基本信息与连接参数同屏展示，标签列表由左侧设备树承担。
- 实时监控默认**双击数值行内写**（Enter 提交 / Esc 或失焦取消）；字节 (hex)、多写标签切换、`String`/`ByteArray` 等场景仍走右侧 420px 抽屉。表头吸顶、数值右对齐、质量徽标统一。实时监控表以 `device + name` 为行键原地合并，只有值/质量/时间戳真正变化的单元格重渲染；值变化行短亮 900ms 后熄灭。
- 协议配置的校验问题为可折叠横幅：默认显示「错误 N / 警告 M」，展开后点击条目可跨段定位。
- 「协议变量」段提供**卡片 / 表格**两种呈现（默认卡片，选择记在 `localStorage`）。
- 工具栏只常驻「保存」；自检、历史备份回滚与删除收进「更多」下拉。编辑区使用 `v-show` 复用表单/JSON 双模实例，切换不丢选中态；JSON 模式为深色代码面板，仅在高级模式下开放。
- 帮助抽屉（顶栏「帮助」）包含快速上手、当前页面要点、协议概念速查与校验说明。

## 批量与复制（设备 / 标签）

左侧设备树下方的 **「批量新增」** 面向"连续点位一次配完"：

- **区间生成**：选设备、操作名、数据类型，填起始地址 / 数量 / 步长，按命名模板（`{dev}` 设备 ID、`{addr}` 地址、`{i}` 序号）生成。起始地址默认接在该设备同操作最后一个点位之后；步长以当前协议的地址单位计，默认按类型宽度推导并可手改。
- **表格粘贴**：从 Excel 直接粘贴 `名称<TAB>地址<TAB>类型<TAB>单位`（后两列可省），首行表头自动识别；名称与现有标签重复时自动追加 `_2/_3`。行内有 TAB 时只按 TAB 切分，无 TAB 时退回逗号/分号。
- 生成前先预览（最多前 10 条），确认后一次性写入 `tags`；保存仍走完整的服务端校验。
- 解析与命名规则的唯一实现在 `webui/src/utils/tagBatch.js`，单测见 `webui/tests/tagBatch.test.js`。

详情区右上角的 **「复制设备」/「复制标签」**：复制设备末尾数字 +1 并连带复制其下标签；复制标签紧跟原标签插入、名称追加 `_copy`、地址顺延一个类型步长。

## 实时监控展示约定

- 整张表只有一个表头；设备名作为分组行插入表体，右侧显示该组最近更新时间，点击分组行可折叠该设备。
- 名称列优先显示标签配置的 `label`（中文/显示名），下一行以等宽小字显示全局唯一的 `name`；数值列在值后追加 `unit`；离线或无值时隐藏单位。
- 搜索框同时匹配 `name`、`deviceId` 与 `label`，可直接输入中文名过滤。
- 可写行的数值单元格双击进入行内编辑，「写后读回」对行内写生效并记忆在 `localStorage`；行内写提交 `{tag, value}` 标量，需要 hex 字节或非标量类型时走右侧抽屉。
- `label` / `unit` 仅为展示元数据，不参与采集与数据面协议；字段定义见 [Config_Schema.md §5](./Config_Schema.md)。

## 校验可见化（保存前自检 / 保存被拒解释）

配置保存要过服务端深度校验（帧长一致性、引用完整性等），不通过即拒绝并回滚：

- 工具栏 **「自检」**：不落盘，对当前编辑器内容跑同一套校验，直接给出结构化问题清单。
- **保存被拒时**：除顶部横幅的纯文本原因外，自动把同一份结构化清单渲染成**可折叠横幅**（默认只显示计数，展开为问题列表）。
- **点击条目跳转**：每条带 `ruleId` / 主体 / 建议定位路径；点击后自动切回「表单」模式并跳到对应位置。

对接的只读端点：`GET /api/validate` 校验磁盘现值、`POST /api/validate` 校验候选内容；响应 `issues[]` 形如 `{severity, ruleId, subject, field, message}`，`warning` 不阻断保存。

## 三个可视化组件

协议配置页（只读查看）与标签配置页复用以下可视化组件：

- **FrameBuilder — 帧构建器**：把 `requestTemplate` 的 hex 段编辑变成字段表格（hex 字面量 / 变量占位符 / raw 载荷），可视化 ↔ 原文双 Tab 实时互转。变量行输入变量名时自动补全。
- **ExprBuilder — 表达式构建器**：为 `derivedLength.expr` 提供可视化拼装（运算符按钮 + 变量下拉 + 常用片段库），输入上下文变量值即可实时求值预览。
- **VariableTable / HandshakeEditor / FieldHelp**：协议变量卡片/表格切换、握手步骤编辑、字段说明徽标（悬浮显示后端 `GET /api/config/schema` 下发的字段描述）。

## API 客户端

`webui/src/api.js` 统一携带 Bearer token（`localStorage` 的 `uniprotogate_token`），错误统一为 `ApiError`，内置客户端令牌桶节流、429 退避重试、GET 在途去重与 15s 超时。主要端点：

| 分组 | 函数 |
|------|------|
| 探针 | `health()` |
| 配置 CRUD | `listConfigs` / `getConfig` / `saveConfig` / `deleteConfig` |
| 采集变量 | `getVariables` / `saveVariables` |
| 校验 | `validateConfig` |
| 备份/回滚/重载 | `listBackups` / `getBackupContent` / `restoreBackup` / `reloadConfig` |
| 字段注册表 | `getSchema` |
| 实时数据面 | `latestValues` / `writeTag` / `dataStreamUrl` |
