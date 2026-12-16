#pragma once

#include <chrono>
#include <filesystem>

#include "ethernet_ip_interface/assembly.hpp"

namespace ethernet_ip_interface
{
struct ConnectionConfig
{
  std::string ip_address;
  std::chrono::microseconds rpi{};
  std::chrono::milliseconds feedback_timeout{};
  std::vector<uint8_t> path;
  AssemblyLayout input;
  AssemblyLayout output;
  bool input_run_idle_header = false;
  bool output_run_idle_header = false;

  void validate_layout() const;
};

ConnectionConfig load_connection(const std::filesystem::path & path, const std::string & key);
}  // namespace ethernet_ip_interface
