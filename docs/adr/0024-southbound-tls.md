# ADR-0024：南向 TLS 实装与配置契约（TlsChannel + HTTPS 拉取）

| 项 | 内容 |
|----|------|
| 状态 | **已接受（ACCEPTED）** · 2026-11-10 |
| 日期 | 2026-11-10 |
| 相关文档 | [Config_Schema §2.1/§4.2](../Config_Schema.md) · [ADR-0002](./0002-transport-abstraction.md) · [ADR-0004](./0004-timeout-retry-budget.md) · [ADR-0008](./0008-management-plane-security.md) · [ADR-0010](./0010-vs2015-cpp11-toolchain.md) · [ADR-0023](./0023-southbound-http-pull.md) |
| 提案来源 | [ROADMAP](../ROADMAP.md) P0：工业现场设备与 REST 网关普遍要求 TLS 1.2+；ADR-0002 保留了 `TlsChannel` 但只落地为 stub，ADR-0023 的 HTTP 拉取也只接受 `http://` |

---

## 背景

传输抽象（ADR-0002）从一开始就把 `TransportType::Tls` 与 `transport.tls` 配置块写进了契约，但实现层面有两个缺口：

1. `TlsChannel` 只有 `NotImplemented` 桩：`transport.type = "Tls"` 能通过校验与解析，运行期 `Connect` 直接失败；
2. `HttpPuller`（ADR-0023）只解析 `http://`，`https://` 被当作非法 URL 拒绝。

现场需求很具体：大量 PLC / 视觉设备 / 边缘网关只开放 `opc.tcp`、HTTPS REST 或带客户端证书的私有 TLS 端口；工业交换机也普遍要求关闭 TLS 1.0/1.1。继续把 TLS 留在 stub 状态意味着这些设备只能靠外置协议转换器接入，违背"配置即接入"的定位。

本 ADR 裁决**南向 TLS 的实装范围、配置契约、校验语义与构建接入方式**。管理面（WebApi）TLS 不在本 ADR 范围内，仍按 ADR-0008 的预留状态推进。

## 决策

### 2.1 客户端 TLS 通道：`TlsChannel` 实现 `IChannel`

`TlsChannel` 与 `TcpChannel` **对上层完全同构**：

- 构造注入 `Core::TlsTransportConfig`，`Connect(ConnectionConfig, timeout, handler)` 覆盖 **DNS 解析 + TCP 连接 + TLS 握手** 一个总期限；超时统一映射 `Error::Code::Timeout`，证书/握手失败映射 `ConnectionRefused`，上下文配置失败映射 `ConfigError`。
- 握手成功后 `SendReceive` 的请求/响应语义与 `TcpChannel` 一致：**单通道单在途**（在途时立即 `Busy`）、watchdog 到期关闭底层 socket、成帧复用共享的 `StreamFrameComplete` / `StreamMaxFrameSize`（`StreamFraming.hpp`），不做 TLS 专属分帧。
- 每次 `Connect` 重建 `ssl::stream`：失败握手后的 SSL 对象不可复用，避免把半握手状态带进重连。
- 只启用 TLS 1.2+：`no_sslv2 | no_sslv3 | no_tlsv1 | no_tlsv1_1`。这是硬约束而非开关——允许降级会让整个实装失去意义。

### 2.2 校验语义：默认开启，逐层可解释

| 场景 | 行为 |
|------|------|
| `verifyServer=true` + `caFile` 非空 | 用该文件作为信任锚校验证书链；**同时**校验证书主机名（`host_name_verification`） |
| `verifyServer=true` + `caFile` 为空 | 使用平台默认信任库（`set_default_verify_paths`） |
| `verifyServer=true` + 主机为 IP 字面量 | 用 `X509_check_ip_asc` 校验证书 SAN 中的 IP（`host_name_verification` 原生支持 IP），证书链同样校验 |
| `verifyServer=false` | `verify_none`，仅用于隔离网段调试；加载期必须告警 |
| `certFile` / `keyFile` 同时提供 | 启用 mTLS，向服务端出示客户端证书；只配一个视为配置错误 |
| 主机名为 DNS 名称 | 发送 SNI（`SSL_set_tlsext_host_name`），兼容虚拟主机与 SNI 路由设备；SNI 与 `verifyServer` 无关 |

> 实现要点：TLS 上下文必须在构造 `asio::ssl::stream` **之前**完成配置。`SSL_new` 会把当时的 `verify_mode` 复制到 SSL 对象，此后 `set_verify_callback` 只替换回调而保留原 mode；先建流再配置会让 `verify_peer` 静默失效（该缺陷由 HTTPS 自签证书用例捕获）。

### 2.3 配置契约：协议级 `transport.tls` 与设备级 `pull.http.tls` 同构

```jsonc
// 协议文件: 以 TLS 承载既有二进制协议
"transport": {
  "type": "Tls",
  "defaultPort": 8443,
  "caFile": "/etc/myprot/plant-ca.pem",
  "certFile": "",            // 可选: mTLS 客户端证书
  "keyFile": "",
  "verifyServer": true
}
```

```jsonc
// tags.json: HTTPS REST 拉取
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

- 两处字段名、默认值与语义完全一致（`TlsTransportConfig` 单一 POCO），避免"通道一套、HTTP 一套"的认知分裂。
- `pull.http.tls` 仅在 `url` 以 `https://` 开头时生效；配了 `tls` 但 URL 是 `http://` 时字段被忽略（不报错，便于临时切换协议调试）。
- `url` 的默认端口：`http://` → 80，`https://` → 443；`Host` 头在默认端口时省略端口号，与 RFC 7230 一致。
- `transport.tls.defaultPort` 仍遵循 ADR-0012 附录 A.1：设备 `connection.port=0` 时回退到协议级 `defaultPort`，两者都为 0 则连接失败（不隐式假设 443）。

### 2.4 HTTPS 拉取：复用同一套 HTTP 客户端

`HttpPuller` 不引入第二套 HTTP 实现，而是把 TLS 作为**传输层分支**嵌进现有 `HttpExchange`：

- `ParseUrl` 增加 `bool& tls` 重载，`Endpoint` 携带 `tls` 标志；`BuildHttpRequest` 据此选择默认端口。
- 同一连接对象内持有 `asio::ssl::stream<tcp::socket&>`，请求写入、响应读取、Content-Length / chunked 状态机全部走同一段代码，仅底层流类型不同。
- keep-alive 复用条件增加 `_connectedTls == tls`：禁止把明文连接当作 TLS 连接复用（反之亦然）。
- 构建期无 OpenSSL 时，`https://` 在运行期返回明确错误（"HTTPS 需要 TLS 支持, 但当前构建未包含 OpenSSL"），**不静默降级为明文**。

### 2.5 失败与重连：沿用现有预算模型

- 握手失败、证书过期/不受信、主机名不匹配、握手超时都归类为一次**连接失败**，交由 `ChannelManager` 的下一轮重连与 `resilience` 重试预算（ADR-0004）处理；TLS 层不自行重试。
- `TlsChannel` 不缓存失败原因到下一次 `Connect`：每次重连重新解析、重新握手，便于证书轮换后自动恢复。
- 证书文件在**进程启动/通道构造时**读取一次，本版不支持运行期热加载；轮换证书需重启（登记为后续扩展）。

### 2.6 构建接入：可选依赖，缺失即降级为桩

| 构建系统 | 接入方式 |
|----------|----------|
| MSBuild（VS2015，主路径） | `MyProt.OpenSSL.props` 自动探测 `C:\Program Files\OpenSSL-Win64` 或 `third_party\openssl`；找到则定义 `MYPROT_HAS_OPENSSL`、追加 include/lib 目录，并在 Build 后把 DLL 复制到 `OutDir`；可用 `/p:MyProtOpenSslRoot=<path>` 覆盖 |
| CMake | `MYPROT_WITH_TLS`（默认 ON）+ `find_package(OpenSSL QUIET)`；找到则 `PUBLIC` 链接 `OpenSSL::SSL` / `OpenSSL::Crypto` 并向依赖目标传播 `MYPROT_HAS_OPENSSL` |
| 未找到 OpenSSL | 编译 `TlsChannel` 的 stub：`TlsSupportBuilt()==false`，`Connect` 返回 `NotImplemented`；其余功能（含明文 HTTP 拉取）不受影响 |

选择"可选依赖 + 编译期降级"而不是"强制链接"：仓库的既有准入规则（ADR-0013）要求依赖开箱可链接，但 Windows 开发机不一定预装 OpenSSL；强制依赖会让克隆后首次构建直接失败，而不带 TLS 的构建对绝大多数 Modbus/S7 场景仍然可用。

## 备选方案（未采纳）

- **改用 Schannel / mbedTLS / wolfSSL**：asio 的 `ssl::stream` 只对接 OpenSSL；换后端要重写 `TlsChannel` 与 `HttpExchange` 的 TLS 分支，且 VS2015 工具链（ADR-0010）下 OpenSSL 1.0.2/1.1 预编译包最成熟。
- **在应用层调用 `openssl s_client` 子进程**：无法复用连接、无法做主机名/SNI 精细控制，进程管理还会污染关闭时序。
- **把 HTTPS 塞进 `TcpChannel` 做"透明升级"**：TLS 握手属于连接语义，放进 `SendReceive` 会把一次超时预算拆成两段，违背 ADR-0004 的截止时间传播。
- **`verifyServer` 默认 false**：与"安全默认"相反；现场调试需要时显式关闭并接受加载期告警，比默认全开风险端口更可控。
- **HTTPS 拉取单独实现一套 HTTP 客户端**：chunked / keep-alive / 超时语义会出现两份真源，ADR-0023 已否决同类分叉。

## 影响

- `Config_Schema.md` §2.1：`Tls` 段确认 `defaultPort` / `certFile` / `keyFile` / `caFile` / `verifyServer`；§4.2：`url` 支持 `https://`，新增 `tls` 子对象，传输限制移除"不支持 TLS"。
- `modules/03_Transport.md`：`TlsChannel` 从 stub 更新为实装（握手、主机名校验、SNI、mTLS、错误映射）。
- `modules/12_Southbound.md`：HTTP 拉取补充 `https://` 与 `keep-alive` 的 TLS 复用判定。
- 校验规则（`ValidationIssue`）：移除 `tls.not_implemented`；新增 `tls.client_pair`（cert/key 成对）与 `tls.verify_server`（关闭校验的告警）；`tls.ca_file` 保留"文件不存在仅 Warning"。
- 构建文档与 `README`：说明 OpenSSL 安装位置、`MYPROT_WITH_TLS` 开关与 stub 行为。
- 测试：`tests/Transport.Tests/TlsChannelTests.cpp`（无校验往返、CA 校验往返、不受信证书拒绝、stub 行为）与 `tests/Southbound.Tests/HttpPullTests.cpp`（HTTPS Probe 成功 / 关闭校验 / 默认信任库拒绝自签证书）。自签证书固定件在 `tests/TlsTestCerts.hpp`，仅测试使用。

## 已知限制与复核触发

- 管理面（WebApi）TLS 未启用，仍按 ADR-0008 预留；南向 TLS 的实装不改变管理面的安全边界。
- 不支持 CRL / OCSP、证书热加载、TLS 会话复用（session resumption）与自定义密码套件；如现场要求这些能力，另立 ADR 扩展 `transport.tls`。
- Windows 侧需安装 OpenSSL-Win64 或提供 `third_party\openssl`；仅配置了 TLS 协议但构建无 OpenSSL 时，运行期会得到 `NotImplemented`，加载期不阻断其它设备。
- 若后续需要"同一 HTTPS 主机多设备共享 TLS 会话"，或 OpenSSL 1.0.2 现场包与 3.x 行为差异影响握手，应复核本 ADR 的构建接入与上下文配置策略。

---

> **相关文档**: [Config_Schema.md](../Config_Schema.md) · [ADR-0002 传输抽象](./0002-transport-abstraction.md) · [ADR-0023 南向 HTTP 拉取](./0023-southbound-http-pull.md) · [文档索引](../README.md)
