# 设备 YAML v1

[完整示例](../ethernet_ip_examples/config/generic_io.yaml) 使用合成数据。文件采用 UTF-8，键区分大小写，禁止重复键。

| 路径 | 类型与约束 |
|---|---|
| version | 整数 1，未知版本拒绝加载 |
| device | 可选映射，vendor_name、product_name 为展示字符串 |
| connections.<key> | key 为稳定的连接标识，name 为可选说明 |
| path | 已解析的连接路径字节序列，元素 0…255，按原顺序传递 |
| input、output | 各含 assembly 整数引用和 run_idle_header 布尔值，按方向独立配置 |
| assemblies.<id> | 十进制实例号，size 为有效载荷字节数，排除协议头；name 可选 |
| fields | 列表，允许空列表和间隙。每项含 name、type、offset，BOOL 另含 bit。可选字符串 unit 和 description 分别表示单位和说明，不参与编解码 |
| offset、bit | 字节下标从 0 开始，位号 0…7 从最低位开始 |

同一实例可被多个连接引用。路径为 1 至 255 个 16 位字。固定长度 Assembly 至少 1 字节。加上 2 字节 Class 1 序号和该方向可选的 4 字节 Run/Idle 头后，连接长度字段最多表示 65535 字节。服务选择属于运行参数，见[连接设计](interface.md)。连接路径保留配置实例等设备信息，生成时检查可识别的连接点与方向引用一致。无法确定长度、路径或头格式时报告缺失项。重复字段名、越界、位区间重叠和悬空引用均为配置错误。

设备文件保存原始单位。运行地址、RPI、超时、接口别名和缩放由部署时的硬件描述提供。
