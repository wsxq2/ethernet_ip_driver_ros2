# ethernet_ip_interface 详细设计

C++20 库。公开头文件放在 include/ethernet_ip_interface，源文件放在 src，按下表同名组织。公共接口使用标准库类型。

| 文件 | 类型或函数 | 数据与职责 |
|---|---|---|
| assembly | DataType、Field | 名称、类型、字节及位偏移，encode / decode 操作 span |
| assembly | AssemblyLayout | 实例、字节长度、字段列表，field(name) 在配置时查找 |
| connection_config | load_connection、ConnectionConfig | yaml-cpp 解析选中连接，保留两个方向的布局、头标志、路径和运行参数 |
| scanner | Scanner | 独占会话与连接管理器，接收缓冲、单调时间戳、反馈超时 |

## 独立调试入口

examples/scanner.cpp 接收设备 YAML 与连接键，离线加载并报告双向长度。附带地址和 RPI 时建立连接，输出全零，按 RPI 的五分之一轮询。打印首个有效输入的字段值后退出，四个 RPI 内无有效输入返回失败。

## Field 与 AssemblyLayout

| 类型 | 宽度 | 编解码 |
|---|---:|---|
| BOOL | 1 bit | 掩码读写，保留相邻位 |
| SINT、USINT、BYTE | 1 B | 有符号或无符号整数 |
| INT、UINT、WORD | 2 B | INT 有符号 |
| DINT、UDINT、DWORD | 4 B | DINT 有符号 |
| REAL、LREAL | 4、8 B | IEEE 754 浮点 |

按小端处理，允许非对齐字段。用字节复制和位转换处理浮点，避免未对齐指针解引用。数值接口为 double。整数写入先检查有限性，再向零截断并检查目标范围，BOOL 仅接受 0 和 1。编码失败返回 false。配置时依据类型宽度构造占用位区间，检查边界及交叠。

## load_connection(path, key)

读取 [v1](yaml.md) → 选择指定键 → 解析 input/output 引用 → 校验布局 → 返回值对象。缺少项时异常包含文件、键和字段。加载后释放 YAML 树。建立连接前须补齐地址、RPI 和超时。

## Scanner

```mermaid
stateDiagram-v2
  [*] --> Waiting: Forward Open 成功
  Waiting --> Fresh: 收到长度正确的帧
  Fresh --> Stale: 超时或长度错误
  Stale --> Fresh: 收到有效帧
  Fresh --> Closed: 连接释放
  Waiting --> Closed: 连接释放
  Stale --> Closed: 连接释放
  Closed --> [*]
```

1. 构造函数只在初始化时借用配置。预分配接收区，创建 SessionInfo、ConnectionManager，按方向设置长度、RPI 和头格式。Forward Open 返回的弱引用须可锁定。
2. 成功打开后立即由成员级 RAII 守卫接管 Forward Close，再注册回调。禁止复制和移动，保证回调捕获的 this 稳定。构造中途失败由已构造成员逆序释放。
3. poll() 调用 handleConnections(0ms)。回调检查帧长，正确时覆盖输入区并更新 steady_clock 时间戳，错误时标记无效。一次轮询以最后处理的帧为准。零等待仍可能处理积包。
4. feedback_age_ms() 返回最近有效帧的年龄，首帧前为 NaN。connected() 表示本地连接管理器仍持有 Class 1 I/O 连接。显式通信的 TCP 会话关闭后，只要周期 I/O 连接仍存活，该值仍为 true。poll() 处理 I/O 超时后更新连接状态。feedback_valid() 要求已连接、最近帧正确且年龄未超过超时。input() 返回只读视图，下一次轮询可覆盖内容。该标志只反映通信时效。
5. 首次发送前输出缓冲初始化为零。set_output(const std::vector<uint8_t>&) 检查长度，交给 setDataToSend 复制。后续轮询到期才发包。单线程串行调用。
6. 析构停止轮询，守卫关闭有效连接，再释放管理器、会话。清理异常记录英文日志，析构不抛出。

## Forward Open 服务选择

`ConnectionConfig::uses_large_forward_open()` 分别计算 O2T 和 T2O 所需长度。每个方向计入 Assembly、2 B Class 1 序号及该方向启用的 4 B Run/Idle 头。两方向共用一种服务。

| 模式 | 选择规则 | 网络参数 |
|---|---|---|
| auto（默认） | 两方向均 ≤ 511 B 用 0x54，任一超出用 0x5B | 随服务选择 |
| standard | 仅 0x54，超限报告方向和允许范围 | 16 位，长度占 9 位 |
| large | 强制 0x5B，包括小帧 | 32 位，长度占 16 位 |

两方向独立创建固定长度、点对点、Scheduled 优先级的参数。向 EIPScanner 传入原始 Assembly 长度，由库加上序号和头。服务拒绝后激活失败，不自动切换服务。

长度字段可编码的 Assembly 上限如下。运行时另检查 CPF 的 18 B 开销，当前 EIPScanner 接收缓冲区为 8192 B，IPv4 UDP 负载最大为 65507 B。设备和网络可能进一步限制长度。

| Run/Idle | 标准 | Large |
|---|---:|---:|
| 无 | 509 | 65533 |
| 有 | 505 | 65529 |
