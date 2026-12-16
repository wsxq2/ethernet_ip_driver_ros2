#pragma once

#include <chrono>
#include <filesystem>

#include "ethernet_ip_interface/assembly.hpp"

namespace ethernet_ip_interface
{
enum class ForwardOpenMode { Auto, Standard, Large };

ForwardOpenMode parse_forward_open_mode(const std::string & mode);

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

  ForwardOpenMode forward_open_mode = ForwardOpenMode::Auto;
  bool uses_large_forward_open() const;
  void validate_layout() const;
};

ConnectionConfig load_connection(const std::filesystem::path & path, const std::string & key);
}  // namespace ethernet_ip_interface
