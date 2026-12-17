# ethernet_ip_driver_ros2

面向 ROS 2 Jazzy 的 EtherNet/IP Scanner，计划通过 ros2_control 接入 Class 1 周期 I/O 设备。

[AM522 实机测试报告](docs/tests/am522.md)

已实现 EIPScanner 静态库、Class 1 点对点 Scanner、YAML v1 解析及 Assembly 编解码。使用 `ros2 run ethernet_ip_tools eds_to_yaml device.eds device.yaml` 转换 EDS，依赖安装见英文说明。见[详细设计](docs/README.md)、[离线示例](docs/examples.md)和[测试步骤](README.md#tests)。

在 Ubuntu 24.04 安装 Jazzy、colcon 和 rosdep 后，按[构建步骤](README.md)展开示例。作为 Git 子模块使用时，在父工作空间根目录执行定向构建即可。

## 示例

```bash
ros2 run ethernet_ip_tools eds_to_yaml ethernet_ip_examples/config/generic_io.eds /tmp/device.yaml
ros2 run ethernet_ip_interface scanner /tmp/device.yaml Connection1
ros2 launch ethernet_ip_examples generic_io.launch.py device_config:=/tmp/device.yaml
```

上述 Scanner 命令离线检查布局。额外传入 IP 和微秒 RPI 时会以全零输出建立连接，打印首帧反馈后退出。示例启动文件默认使用 detached 调度，将硬件配置为 inactive。同步模式加 `is_async:=false`。

插件支持 GPIO、关节和传感器状态，字段可按同名或 `field` 映射，支持 scale 和 bias。整数命令逆转换后向零截断。新连接和未映射输出使用原始零。反馈无效时默认将输入映射置为 NaN，硬件参数 `set_nan_on_loss` 设为 false 时保留上次输入值，驱动诊断状态不受影响。反馈失效时默认持续发送上次提交帧。在 hardware 中配置 `<param name="zero_output_on_timeout">true</param>` 可改为发送全零帧。恢复后使用当前命令，原命令可能再次生效。见[插件详细设计](docs/hardware.md)。

[MIT 许可证](LICENSE)

可选 URDF 参数 `forward_open_mode` 支持 `auto`（默认）、`standard` 和 `large`，见[示例](docs/examples.md)。
