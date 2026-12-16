# ethernet_ip_driver_ros2

ROS 2 Jazzy project for an EtherNet/IP Class 1 Scanner with ros2_control integration. [中文说明](README_zh.md) · [Detailed design (Chinese)](docs/README.md)

**Stage 0.0.1** provides six buildable package skeletons and offline YAML/Xacro examples. The vendor library, Scanner, hardware plugin and EDS converter are planned for implementation.

From the repository root on Ubuntu 24.04 with ROS 2 Jazzy, colcon and rosdep installed:

```bash
source /opt/ros/jazzy/setup.bash
rosdep install --from-paths . --ignore-src -r -y
colcon build --packages-up-to ethernet_ip_driver_ros2
source install/setup.bash
xacro "$(ros2 pkg prefix --share ethernet_ip_examples)/urdf/generic_io.urdf.xacro"
```

The last command prints the example robot description offline. See [MIT license](LICENSE).
