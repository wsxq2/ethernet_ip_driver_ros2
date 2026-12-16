cmake_minimum_required(VERSION 3.18)
project(ethernet_ip_interface LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(ament_cmake REQUIRED)
find_package(eipscanner_vendor REQUIRED)
find_package(yaml_cpp_vendor REQUIRED)
find_package(yaml-cpp REQUIRED)

add_library(${PROJECT_NAME} SHARED
  src/assembly.cpp src/connection_config.cpp src/scanner.cpp)
target_compile_features(${PROJECT_NAME} PUBLIC cxx_std_20)
target_compile_options(${PROJECT_NAME} PRIVATE -Wall -Wextra -Wpedantic)
target_include_directories(${PROJECT_NAME} PUBLIC
  "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>"
  "$<INSTALL_INTERFACE:include>")
target_link_libraries(${PROJECT_NAME} PRIVATE eipscanner_vendor::EIPScannerS yaml-cpp)
install(TARGETS ${PROJECT_NAME} EXPORT export_interface LIBRARY DESTINATION lib)
install(DIRECTORY include/ DESTINATION include)
ament_export_targets(export_interface HAS_LIBRARY_TARGET)

add_executable(scanner examples/scanner.cpp)
target_link_libraries(scanner PRIVATE ${PROJECT_NAME})
install(TARGETS scanner DESTINATION lib/${PROJECT_NAME})

if(BUILD_TESTING)
  find_package(ament_cmake_gtest REQUIRED)
  find_package(Python3 REQUIRED COMPONENTS Interpreter)
  set(example "${CMAKE_CURRENT_SOURCE_DIR}/../ethernet_ip_examples/config/generic_io.yaml")
  ament_add_gtest(test_interface test/test_interface.cpp)
  target_compile_definitions(test_interface PRIVATE EXAMPLE_FILE="${example}")
  target_link_libraries(test_interface ${PROJECT_NAME})

  add_executable(loopback_client test/loopback_client.cpp)
  target_link_libraries(loopback_client PRIVATE ${PROJECT_NAME})
  ament_add_test(loopback TIMEOUT 15 GENERATE_RESULT_FOR_RETURN_CODE_ZERO
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/test/loopback.py"
      "$<TARGET_FILE:loopback_client>" "${example}" "$<TARGET_FILE:scanner>")
endif()

ament_package()
