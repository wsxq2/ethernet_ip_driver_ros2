# ethernet_ip_driver_ros2

ROS 2 Jazzy project for an EtherNet/IP Class 1 Scanner with ros2_control integration. [中文说明](README_zh.md) · [Detailed design (Chinese)](docs/README.md)

[AM522 hardware test report (Chinese)](docs/tests/am522.md)

The C++20 library supports fixed-size point-to-point Class 1 I/O, device YAML v1 and scalar Assembly fields. The offline converter generates device YAML from EDS files.

From the repository root on Ubuntu 24.04 with ROS 2 Jazzy, colcon and rosdep installed:

```bash
source /opt/ros/jazzy/setup.bash
# Install python3-pip first if needed. Keep the parser outside the system environment.
python3 -m pip install --target "$PWD/.venv/eds" eds-pie==1.2.0
export PYTHONPATH="$PWD/.venv/eds:$PYTHONPATH"
rosdep install --from-paths . --ignore-src -r -y
colcon build --packages-up-to ethernet_ip_driver_ros2
source install/setup.bash
ros2 run ethernet_ip_tools eds_to_yaml ethernet_ip_examples/config/generic_io.eds /tmp/device.yaml
xacro "$(ros2 pkg prefix --share ethernet_ip_examples)/urdf/generic_io.urdf.xacro"
```

The last command prints the example robot description offline.

## ros2_control example

```bash
ros2 run ethernet_ip_interface scanner /tmp/device.yaml Connection1
ros2 launch ethernet_ip_examples generic_io.launch.py device_config:=/tmp/device.yaml
```

The scanner command above checks the generated layout offline. Adding an IP address and RPI
in microseconds opens an Exclusive Owner connection with zero output and prints one input sample.

The launch file loads GenericIO **inactive** with detached scheduling. Use `is_async:=false`
for synchronous operation. Override `ip_address` and adapt the [Xacro](ethernet_ip_examples/urdf/generic_io.urdf.xacro)
to match the device. The plugin uses double interfaces for GPIOs, joints and sensor states.
Fields bind by name or via `field`. State conversion is `raw * scale + bias`, commands use
the inverse. Optional driver states are `connected`, `feedback_valid` and `feedback_age_ms`.

Mapped inputs default to NaN while feedback is invalid. Set
`<param name="set_nan_on_loss">false</param>` to retain last values. This option leaves driver
status and output handling unchanged.

Integer commands truncate toward zero after inverse scaling. New connections and unmapped
outputs start at raw zero. While feedback is invalid the stack repeats the last submitted
frame by default. Set `<param name="zero_output_on_timeout">true</param>` in the hardware
block to submit zero frames instead. Recovery uses the current command handles, so a
previous command can resume. A closed connection requires lifecycle recovery.

## C++ interface

Use `find_package(ethernet_ip_interface REQUIRED)` and link
`ethernet_ip_interface::ethernet_ip_interface`. Include
`<ethernet_ip_interface/scanner.hpp>`. Load the [device layout](ethernet_ip_examples/config/generic_io.yaml)
with `ethernet_ip_interface::load_connection(path, "Connection1")`, then set
`ip_address`, `rpi` (microseconds) and `feedback_timeout` (milliseconds, greater than the RPI).
Constructing a Scanner opens the connection. Initial output is zero. Set the full output before
the first poll and call `poll()` often enough to service the requested interval. Check
`feedback_valid()` before decoding `input()`. Destruction closes the connection.

## Tests

```bash
colcon test --packages-up-to ethernet_ip_driver_ros2 --return-code-on-test-failure
colcon test-result --verbose
```

The local adapter test needs free TCP port 44818 and UDP port 2222. For offline builds,
configure eipscanner_vendor with `-DFETCHCONTENT_SOURCE_DIR_EIPSCANNER=/absolute/path/to/EIPScanner`
using the [pinned revision](docs/vendor.md). See [MIT license](LICENSE).

Optional URDF parameter `forward_open_mode` accepts `auto` (default), `standard` or `large`. See [examples](docs/examples.md).
