"""Configure the sample hardware without establishing an I/O connection."""

from launch import LaunchDescription
from launch.actions import DeclareLaunchArgument
from launch.substitutions import Command, FindExecutable, LaunchConfiguration, PathJoinSubstitution
from launch_ros.actions import Node
from launch_ros.parameter_descriptions import ParameterValue
from launch_ros.substitutions import FindPackageShare


def generate_launch_description():
    share = FindPackageShare("ethernet_ip_examples")
    description = PathJoinSubstitution([share, "urdf", "generic_io.urdf.xacro"])
    command = [FindExecutable(name="xacro"), " ", description]
    arguments = []
    for name, default in (
        ("ip_address", "192.0.2.10"),
        ("device_config", PathJoinSubstitution([share, "config", "generic_io.yaml"])),
        ("forward_open_mode", "auto"),
        ("is_async", "true"),
    ):
        arguments.append(DeclareLaunchArgument(name, default_value=default))
        command.extend([" ", name, ":=", LaunchConfiguration(name)])

    return LaunchDescription([
        *arguments,
        Node(
            package="robot_state_publisher",
            executable="robot_state_publisher",
            parameters=[{"robot_description": ParameterValue(Command(command), value_type=str)}],
        ),
        Node(
            package="controller_manager",
            executable="ros2_control_node",
            output="screen",
            parameters=[{
                "update_rate": 500,
                "hardware_components_initial_state.inactive": ["GenericIO"],
            }],
        ),
    ])
