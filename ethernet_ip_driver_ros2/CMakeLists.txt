cmake_minimum_required(VERSION 3.18)
project(ethernet_ip_driver_ros2 LANGUAGES CXX)

find_package(ament_cmake REQUIRED)

install(DIRECTORY ../docs DESTINATION share/${PROJECT_NAME})
install(DIRECTORY ../ethernet_ip_examples/config ../ethernet_ip_examples/urdf ../ethernet_ip_examples/launch
  DESTINATION share/${PROJECT_NAME}/ethernet_ip_examples)

ament_package()
