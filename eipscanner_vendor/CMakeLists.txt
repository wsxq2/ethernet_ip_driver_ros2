cmake_minimum_required(VERSION 3.18)
project(eipscanner_vendor LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(ament_cmake REQUIRED)

include(FetchContent)
FetchContent_Declare(eipscanner
  GIT_REPOSITORY https://github.com/nimbuscontrols/EIPScanner.git
  GIT_TAG 12c89a57ec2e7449efb1348be52af10be9ef9701)
FetchContent_Populate(eipscanner)
find_package(Git REQUIRED)

set(snapshot "${CMAKE_CURRENT_BINARY_DIR}/snapshot")
file(REMOVE_RECURSE "${snapshot}/src")
file(COPY "${eipscanner_SOURCE_DIR}/src" "${eipscanner_SOURCE_DIR}/CMakeLists.txt"
  "${eipscanner_SOURCE_DIR}/EIPScanner.pc.in" DESTINATION "${snapshot}"
  PATTERN "vendor" EXCLUDE)
foreach(change io_timing io_lifecycle)
  set(diff "${CMAKE_CURRENT_SOURCE_DIR}/patches/${change}.patch")
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${diff}")
  # Keep git apply local to the snapshot even inside a parent checkout.
  execute_process(COMMAND "${CMAKE_COMMAND}" -E env
    "GIT_CEILING_DIRECTORIES=${CMAKE_CURRENT_BINARY_DIR}"
    "${GIT_EXECUTABLE}" apply "${diff}"
    WORKING_DIRECTORY "${snapshot}" RESULT_VARIABLE result)
  if(NOT result EQUAL 0)
    message(FATAL_ERROR "Failed to apply ${diff}")
  endif()
endforeach()

set(ENABLE_VENDOR_SRC OFF CACHE BOOL "Build upstream vendor extensions" FORCE)
add_subdirectory("${snapshot}" upstream EXCLUDE_FROM_ALL)
add_custom_target(build_static ALL DEPENDS EIPScannerS)
set_target_properties(EIPScannerS PROPERTIES POSITION_INDEPENDENT_CODE ON)
target_include_directories(EIPScannerS PRIVATE src)
target_include_directories(EIPScannerS INTERFACE
  "$<INSTALL_INTERFACE:include/EIPScanner>")
install(TARGETS EIPScannerS EXPORT export_eipscanner_vendor ARCHIVE DESTINATION lib)
install(DIRECTORY "${snapshot}/src/" DESTINATION include/EIPScanner FILES_MATCHING PATTERN "*.h")
install(FILES "${eipscanner_SOURCE_DIR}/LICENSE" DESTINATION share/${PROJECT_NAME}/EIPScanner)
ament_export_targets(export_eipscanner_vendor HAS_LIBRARY_TARGET)

if(BUILD_TESTING)
  find_package(ament_cmake_gtest REQUIRED)
  ament_add_gtest(test_timer test/test_timer.cpp)
  target_include_directories(test_timer PRIVATE src)
endif()
ament_package()
