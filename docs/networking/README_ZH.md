# CoreDeck 高级网络功能指南

**状态：**研究与集成规格。本文中标记为计划中的功能尚不能视为已经实现。

## 1. 设计原则

抗审查不能被简化成一个“反 DPI”按钮。伊朗、俄罗斯和中国的过滤行为会因运营商、移动/固定网络、目标地址、时间和协议而变化。CoreDeck 必须测试端到端真实流量，而不能只依赖 TCP connect、ICMP ping 或握手成功。

应用应分别显示节点可达性、隧道建立、DNS 正确性、数据传输和出口 IP；自动选择必须可解释、可取消，并且不能承诺一定绕过封锁或提供匿名性。只有在当前核心版本确实支持时，界面才应显示相应选项。

## 2. CoreDeck 当前已有能力

当前 master 源码包括：
- 每个 Instance 独立运行 Xray 和 sing-box 进程，并用所选可执行文件验证配置；
- 通过 Xray 支持 VLESS/REALITY、TLS 指纹和传输设置；
- 通过 sing-box 生成 Hysteria2、TUIC、AnyTLS、NaiveProxy、ShadowTLS、Shadowsocks、SSH 和用户态 WireGuard Endpoint；
- Hysteria2 分享链接解析和端口跳跃设置；
- Xray TLS fragmentation 与 sing-box TCP/TLS fragmentation；
- 每个 Instance 独立 DNS/路由 JSON 和多跳链；
- 本地 SOCKS/HTTP 代理模式。

当前 Builder 已包含受 sing-box-lx 限制的 MASQUE/WARP、XHTTP 和 AmneziaWG 参数路径；但 WARP identity 注册和精确 Build Tag 检测尚未完成。现有 WireGuard 是用户态 Endpoint，不是系统级 TUN。全局 TUN 管理器和完整 Kill Switch 生命周期也尚未实现。

## 3. 协议及实际限制

### VLESS + REALITY

REALITY 与 VLESS 配合使用，并不是独立 VPN 核心。UUID、SNI/server name、公钥、short ID、fingerprint、flow 和 transport 必须完整保留。配置错误必须在启动前明确报错。

不同版本的 Xray 和 sing-box 对新 Xray 扩展的支持并不完全相同。sing-box-lx 声称支持较新的 Xray REALITY，包括 X25519MLKEM768 混合密钥共享；这取决于核心版本，必须用实际二进制验证，不能静默删除未知字段。TLS fragmentation 用于 TCP/TLS 握手，不能以相同方式应用于 QUIC。ECH、fingerprint 和 fragmentation 是不同机制，均不保证连接成功。

### Hysteria 2

Hysteria 2 基于 QUIC，使用 UDP。Salamander 混淆 QUIC 数据报；兼容实现中的 Gecko 还会对握手数据报进行分片和填充。两者都不会把 Hysteria2 转换为 TCP。如果 UDP 被完全封锁，启用 Salamander 或 Gecko 无法解决。

CoreDeck 已经解析 Hysteria2 链接并生成 sing-box outbound，也支持端口跳跃。混淆模式必须按实际核心版本验证；如果当前核心不支持 Gecko，就不能在界面中提供该选项。

### AmneziaWG

AmneziaWG 改变 WireGuard 数据包在网络上的外部特征，但保留 WireGuard 的密码学基础。它不是新的加密算法，也不提供匿名性。客户端和服务端版本必须兼容，混淆参数必须匹配。

主要版本系列：
- 1.x：junk packets、padding 和消息类型替换；
- 2.0：decoy packets 和范围化参数；
- 3.x：头部保护、内容填充和时间变化。

普通 sing-box 不包含该 fork 的 AWG 实现。sing-box-lx 在 WireGuard 实现中通过 `with_awg` build tag 提供 AWG。如果二进制没有该 tag，必须明确拒绝配置，不能静默降级成普通 WireGuard。

### MASQUE

MASQUE 是一组机制：
- CONNECT-UDP（RFC 9298）：通过 HTTP 转发 UDP 数据报；
- CONNECT-IP（RFC 9484）：通过 HTTP 传输 IP 数据包，可建立完整 IP 隧道；
- 普通 HTTP CONNECT：TCP 代理，本身并不等于 MASQUE。

Cloudflare WARP 的 MASQUE 模式使用 CONNECT-IP。HTTP/3 运行在 QUIC/UDP 上；HTTP/2 运行在 TCP/TLS 上。每个 MASQUE 配置都应明确 CONNECT 类型和 HTTP 版本。

SNI 是 TLS 服务器名称，不是通用的 DPI 绕过开关。随意填写无关域名可能导致证书验证、pinning 或服务路由失败。默认应使用核心/服务提供方指定的 SNI，手动覆盖必须验证并提示风险。

## 4. 由 CoreDeck 原生实现 WARP 与 MASQUE

CoreDeck 不会把 Aether、Lantern 或 Psiphon 等独立 VPN/代理客户端作为运行时或链式代理节点。数据平面只由选定的 Core 执行；WARP identity 注册、Endpoint 发现、连接验证、线路选择、安全存储和生命周期管理均由 CoreDeck 自行实现。

WARP Manager 已实现设备注册、P-256 密钥生成、Endpoint 公钥验证、Endpoint 与隧道 IP 前缀获取、账户刷新、License 更新和设备删除。API 请求可以通过指定 Instance 的 SOCKS 或 Tor 转发；注册前必须明确接受 Cloudflare 服务条款。

**API 限制：** 当前使用消费版接口 \`api.cloudflareclient.com/v0a4471\`。该接口不是具有稳定版本契约的公开 API，Cloudflare 服务端变更可能导致注册流程失效。它不同于 Cloudflare One/Zero Trust API。

**密钥保护：** 账户使用 AES-256-GCM 加密。密钥存储在 Linux Secret Service（通过 \`secret-tool\`）、Windows 当前用户 DPAPI，以及 macOS 原生 Keychain（\`kSecAttrAccessibleWhenUnlockedThisDeviceOnly\`）。macOS 密钥不会通过 iCloud Keychain 同步。系统密钥存储不可用时注册会安全失败，不会回退到明文密钥文件。账户和密钥文件不会进入普通 Backup。

- Profile 只保存 \`warpManaged\` 标记；生成临时 MASQUE 配置时才向 Builder 注入密钥。
- MASQUE H2/H3 必须匹配所选 sing-box-lx Core 的精确 Schema，并由同一 Core 验证。
- AmneziaWG 和 XHTTP 需要兼容的 sing-box-lx 版本及 Build Tag。
- 不得将 Aether/Lantern/Psiphon 添加为 Runtime 或外部 Chain Hop。

支持导入 WireGuard/AmneziaWG \`.conf\` 文件，可包含多个 Peer，并要求明确选择 Standard WireGuard、AWG 2.0 或 AWG 3.x。保存前会检查密钥、CIDR、Endpoint 和不兼容字段。文件中的 DNS 会作为警告显示，需要在 Profile 网络设置中配置。

**AmneziaWG 版本：** 当前 Runtime 不支持 AWG 1.x；3.x 专属字段不能用于 2.0 配置。sing-box-lx 目前是全局选择，尚不是每个 Instance 独立选择。

**智能线路选择：** Auto Select 会通过该 Instance 选择的 Core 和真实 Tunnel 主动测试兼容服务器，再次测试排名前五的候选项，并根据延迟、近期成功历史和抖动评分。最近一次成功线路按 Profile 和网络 Fingerprint 保存。独立 DNS/TLS/UDP 探测、自动吞吐量测量，以及运行中隧道断开后的自动恢复仍未完成。

## 5. DPI 感知的连接选择

自动模式应执行可测量的流程：
1. 收集可用候选节点和 Endpoint。
2. 执行有并发上限、每个主机请求限制和取消功能的探测。
3. 测试真实隧道握手。
4. 通过隧道发送 HTTP 请求并验证响应。
5. 测量延迟、持续下载/上传速度、丢包、超时和重连稳定性。
6. 只对成功路径排序，并显示协议、TCP/UDP carrier、HTTP 版本和测试时间。
7. 为当前网络保存上次可用路径，但网络变化后重新验证。
8. 只执行协议兼容的 fallback。例如 MASQUE 可以从 H3 尝试 H2；Hysteria2 不会自动变成 TCP。

TCP connect 时间不等于隧道延迟；握手成功不等于数据平面正常；速度测试也不保证未来性能。

## 6. DNS 与泄漏保护

DNS Routing 应支持按域名、后缀、IP/CIDR、协议和网络范围为规则指定 DNS。代理目标的 DNS 查询必须通过指定 tunnel/detour。只有当前核心支持时才显示加密 DNS。必须防止 bootstrap 循环，并定义安全的 bootstrap resolver。

泄漏检查应覆盖 IPv4 路由、IPv6 路由、物理网卡 DNS、启动/重连/关闭期间的流量，以及崩溃后 routes/firewall 的清理。

Kill Switch 需要明确的生命周期和回滚机制。隧道启动失败时应恢复原 routes 和 firewall；严格模式必须 fail closed，不能静默恢复直连。

## 7. Proxy 与 Global TUN

Proxy 模式只代理配置为使用 CoreDeck 本地 SOCKS/HTTP 的应用。Global TUN 则改变操作系统的 IP 路由。CoreDeck 当前的用户态 WireGuard Endpoint 不是系统级 TUN。

Global TUN 需要独立 Linux 网络服务，负责创建接口、routes、policy routing、DNS、nftables/firewall 和 rollback。任何时刻只允许一个 CoreDeck Instance 拥有 Global TUN。其他 Instance 保持 Proxy 模式，并可在路由关系有效时作为链路 hop。

界面必须分别显示代理已启用、TUN 接口已启用、默认路由已切换和 DNS 已保护。仅改变按钮颜色不能证明功能已生效。

## 8. CoreDeck 架构建议

- 域模型和协议解析不依赖具体引擎。
- 为每个可执行文件维护带版本的 capabilities：版本、build tags、协议、transport、安全模式和功能。
- 在 Core Manager 中增加独立 sing-box-lx provider，验证 SHA-256 并调用原生配置检查器。
- 在 CoreDeck 内实现 WARP identity 管理、Endpoint 发现、数据平面验证和连接选择。
- 增加 WARP/MASQUE 与 AWG 数据模型，并在导入/导出时保留未知字段。
- 保留 Xray adapter 处理 Xray 专属功能。
- 将 Global TUN 实现为只有一个 owner 的独立服务，并支持权限管理和回滚。
- DNS、routing 和泄漏诊断放在 C++ 服务中，而不是 QML。

## 9. 完成标准

每种 URI/config 格式都要有导入导出往返测试；生成的配置必须通过实际所选核心的 native checker；缺少 build tag 或版本不兼容时必须明确报错；编写真实流量集成测试，但没有执行输出时不能声称通过；identity 权限必须严格且日志不能泄露密钥；SOCKS 默认只绑定 loopback；DNS/IPv4/IPv6 泄漏测试覆盖启动、重连、故障和关闭；禁止同时启动两个 Global TUN；失败时回滚；四种语言均提供完整设置和故障排除说明。

## 10. 主要资料

- [L×Box](https://github.com/Leadaxe/LxBox)、[协议目录](https://github.com/Leadaxe/LxBox/blob/main/docs/PROTOCOLS.md)、[核心说明](https://github.com/Leadaxe/LxBox/blob/main/docs/KERNEL.md)
- [sing-box-lx](https://github.com/Leadaxe/sing-box-lx) 与[AmneziaWG 技术说明](https://github.com/Leadaxe/sing-box-lx/blob/lx/docs-lx/amneziawg-explained.md)
- [AmneziaWG 官方文档](https://docs.amnezia.org/documentation/amnezia-wg/)
- [Hysteria 2](https://www.hy2.io/docs/advanced/Full-Client-Config/)
- [sing-box Outbound](https://sing-box.sagernet.org/en/docs/configuration/outbound/)
- [RFC 9298 CONNECT-UDP](https://www.rfc-editor.org/rfc/rfc9298)，[RFC 9484 CONNECT-IP](https://www.rfc-editor.org/rfc/rfc9484)
- [Cloudflare WARP](https://developers.cloudflare.com/warp-client/warp-modes/)
- [OONI 俄罗斯研究](https://ooni.org/post/2024-russia-report/)
- [USENIX Security 2025 中国 QUIC 研究](https://www.usenix.org/conference/usenixsecurity25/presentation/zohaib)
- [帕德博恩大学 SNI/QUIC 研究](https://upb-syssec.github.io/blog/2025/quic-china/)
- [OONI 中国报告](https://ooni.org/post/2023-china-blocks-ooni/)，[OONI 伊朗 2022 年互联网中断与封锁分析报告](https://ooni.org/documents/OONI-Iran-multi-stakeholder-report.pdf)，[IEEE S&P 2025：伊朗和中国的 TLS 层 SNI 审查研究](https://censorbib-papers.t3.tigrisfiles.io/Niere2025a.pdf)
