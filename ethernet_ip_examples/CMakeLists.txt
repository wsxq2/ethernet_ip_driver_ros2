cmake_minimum_required(VERSION 3.18)
project(ethernet_ip_examples LANGUAGES CXX)

find_package(ament_cmake REQUIRED)

install(DIRECTORY config urdf launch DESTINATION share/${PROJECT_NAME})

if(BUILD_TESTING)
  find_package(ament_cmake_test REQUIRED)
  find_package(hardware_interface REQUIRED)
  find_package(pluginlib REQUIRED)
  find_package(rclcpp REQUIRED)
  find_package(Python3 REQUIRED COMPONENTS Interpreter)
  add_executable(plugin_client test/plugin_client.cpp)
  ament_target_dependencies(plugin_client hardware_interface pluginlib rclcpp)
  ament_add_test(plugin_loopback TIMEOUT 20 GENERATE_RESULT_FOR_RETURN_CODE_ZERO
    APPEND_ENV "PYTHONPATH=${CMAKE_CURRENT_SOURCE_DIR}/../ethernet_ip_interface/test"
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/test/plugin_test.py"
      "$<TARGET_FILE:plugin_client>" "${CMAKE_CURRENT_SOURCE_DIR}/urdf/generic_io.urdf.xacro")
endif()

ament_package()
