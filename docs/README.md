# 总体详细设计

目标平台为 Ubuntu 24.04、ROS 2 Jazzy 和 C++20。本文描述首版设计。工程覆盖 EDS 转换、独立 Scanner、硬件插件及启动示例。协议栈和插件使用本机模拟 Adapter 做回环测试。

实机验证见 [AM522 测试报告](tests/am522.md)，包括周期分布、全核加压和立即重新激活的抓包时序。

| 模块详细设计 | 范围 |
|---|---|
| [eipscanner_vendor](vendor.md) | 上游版本、补丁、构建和导出 |
| [ethernet_ip_interface](interface.md) | 连接配置、编解码、Scanner |
| [ethernet_ip_hardware](hardware.md) | 生命周期、接口绑定、调度 |
| [ethernet_ip_tools](tools.md) | EDS 解析、转换、文件生成 |
| [ethernet_ip_examples](examples.md) | 样例组织与验收 |
| [设备 YAML v1](yaml.md) | 共享数据约定 |

元包 ethernet_ip_driver_ros2 聚合硬件、工具和示例，安装本设计索引。

```mermaid
flowchart LR
  EDS --> tools --> YAML
  YAML --> interface
  URDF --> hardware
  hardware --> interface --> vendor --> EIPScanner
  examples --> YAML
  examples --> URDF
```

- 每个硬件实例管理一个 Adapter 的一条 Class 1 点对点 Exclusive Owner 连接。多实例并发需单独验证端口与连接标识。
- input 表示 T→O，output 表示 O→T。设备定义和接口声明分离。完整配置只保存一份。
- 配置和激活允许异常，ROS 生命周期边界记录英文错误。周期内用状态表达无报文、超时等预期情况。
- 同步和 detached 共用周期逻辑。轮询频率、控制更新频率和 RPI 独立设置，使用单调时钟测量间隔。
- 自动重连、显式消息服务、多播及专用设备插件留待后续设计。
