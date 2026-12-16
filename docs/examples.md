# ethernet_ip_examples 详细设计

| 文件 | 设计 |
|---|---|
| [generic_io.yaml](../ethernet_ip_examples/config/generic_io.yaml) | 合成连接、7 字节输出与 5 字节输入，覆盖按位字段和非对齐浮点 |
| [generic_io.urdf.xacro](../ethernet_ip_examples/urdf/generic_io.urdf.xacro) | 展示同名绑定、别名、缩放、通信状态和 detached 调度 |

[启动文件](../ethernet_ip_examples/launch/generic_io.launch.py) 接收 ip_address、device_config 和 is_async。以 500 Hz 启动控制管理器，将 GenericIO 配置为 inactive。

CMake 将 config、urdf、launch 安装到包共享目录。Xacro 展开时按包名定位 YAML。示例地址为文档地址。

## 验收用例

| 阶段 | 检查 | 预期 |
|---|---|---|
| 离线验证 | 独立构建、安装后展开 Xacro、解析 YAML | 六包可发现，连接和方向引用存在，映射名称可解析 |
| 编解码 | 零初始化后依次写 Enable=1、TargetSpeed=10、Counter=100 | 01 00 00 20 41 64 00 |
| 状态映射 | ActualSpeed 原始值 250 | actual_speed 为 2.5 |
| 生命周期 | 激活、停用、再次激活及拒绝连接 | 无遗留会话，失败可定位 |
| 台架 | 分别使用同步与 detached，测量收发及超时 | 记录分位数、最大间隔、积包和断线恢复行为 |
| 多实例 | 同进程两台设备分别收发 | 核对端口绑定、数据归属和单独停用 |

实机验证需要与现场工程匹配的设备配置。

## 指定 Forward Open 模式

```bash
ros2 launch ethernet_ip_examples generic_io.launch.py forward_open_mode:=large
ros2 run ethernet_ip_interface scanner device.yaml Connection1 standard
```

第二条仅离线检查并显示服务。独立入口语法为 `scanner DEVICE.yaml CONNECTION [IP_ADDRESS RPI_US] [auto|standard|large]`。提供地址和 RPI 后会联网发送全零输出，仅在允许该输出的台架运行。
