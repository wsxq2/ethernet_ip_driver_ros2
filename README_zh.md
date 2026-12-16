# ethernet_ip_driver_ros2

面向 ROS 2 Jazzy 的 EtherNet/IP Scanner，计划通过 ros2_control 接入 Class 1 周期 I/O 设备。

0.0.1 提供六个包的工程骨架、[详细设计](docs/README.md)和[离线示例](docs/examples.md)。协议栈构建、Scanner、硬件插件与 EDS 转换工具待实现。

在 Ubuntu 24.04 安装 Jazzy、colcon 和 rosdep 后，按[构建步骤](README.md)展开示例。作为 Git 子模块使用时，在父工作空间根目录执行定向构建即可。

[MIT 许可证](LICENSE)
