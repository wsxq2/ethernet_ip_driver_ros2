# ethernet_ip_tools 详细设计

ament_python 包，计划入口 eds_to_yaml device.eds device.yaml。模块 ethernet_ip_tools/eds_to_yaml.py 使用 argparse、pathlib、eds_pie 和 PyYAML。使用 eds-pie 1.2.0，按 UTF-8 解码并兼容 BOM。

| 函数 | 输入 | 处理与结果 |
|---|---|---|
| parse_eds | 文件字节 | CIP_EDS 解析后取 to_json() 字典，保留 Param、Assem、Connection 原始键 |
| resolve_connection | 连接条目与参数表 | 逐项展开路径引用和默认值，建立方向引用，解析头格式 |
| build_assembly | Assembly 条目与成员表 | 按成员位长度移动游标，保留填充，生成字段和有效载荷长度 |
| convert | 解析结果 | 按实例号去重，输出 [设备 YAML v1](yaml.md) 字典 |
| main | 输入输出路径 | 检查必要项，safe_dump 保留顺序和 Unicode，同目录临时文件写完后原子替换 |

将 Param 的 Units 和 Help String 分别写入字段的 unit 和 description，省略空值。

成员起始位除以 8 的商为 offset，余数为 bit。非 BOOL 标量要求字节对齐。已知宽度但无类型说明的成员仅推进游标并报告缺失。缺少全部字段且总长度明确时输出空列表。缺少宽度导致后续位置不确定时停止转换，报告原始条目及字段。

同一实例的冲突定义、无法展开的路径引用及无法确定的连接长度均返回非零退出码，保留原输出文件。仅有 EDS 条目序号时不可将其直接当作实例号。手工补充的设备文件应与重新生成的文件分别保存。

转换范围为固定长度、点对点、周期 Class 1 Exclusive Owner。跳过其它模式并记录警告。由 Assembly 类逻辑路径的两个连接点依次确定 output、input 实例。支持带填充的 8、16 和 32 位逻辑段，路径中的单字节 Param 引用取默认值。头格式支持 modeless 和 32 位 Run/Idle。无法识别的路径或头格式终止转换。

EDS 转换按 [Large 长度字段](interface.md#forward-open-服务选择) 校验两个方向，不因超出标准服务范围而丢弃布局。YAML 不记录运行模式。EDS 容量规格不能证明设备支持某一服务或最大可用长度。
