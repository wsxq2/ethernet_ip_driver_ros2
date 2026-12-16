# ethernet_ip_driver_ros2

面向 ROS 2 Jazzy 的 EtherNet/IP Scanner，计划通过 ros2_control 接入 Class 1 周期 I/O 设备。

已实现 EIPScanner 静态库、Class 1 点对点 Scanner、YAML v1 解析及 Assembly 编解码。使用 `ros2 run ethernet_ip_tools eds_to_yaml device.eds device.yaml` 转换 EDS，依赖安装见英文说明。见[详细设计](docs/README.md)、[离线示例](docs/examples.md)和[测试步骤](README.md#tests)。

在 Ubuntu 24.04 安装 Jazzy、colcon 和 rosdep 后，按[构建步骤](README.md)展开示例。作为 Git 子模块使用时，在父工作空间根目录执行定向构建即可。

[MIT 许可证](LICENSE)
