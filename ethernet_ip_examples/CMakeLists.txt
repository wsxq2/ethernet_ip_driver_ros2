cmake_minimum_required(VERSION 3.18)
project(ethernet_ip_examples LANGUAGES CXX)

find_package(ament_cmake REQUIRED)

install(DIRECTORY config urdf DESTINATION share/${PROJECT_NAME})

ament_package()
