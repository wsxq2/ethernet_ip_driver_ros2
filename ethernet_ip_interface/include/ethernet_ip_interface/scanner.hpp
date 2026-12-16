#pragma once

#include <memory>

#include "ethernet_ip_interface/connection_config.hpp"

namespace ethernet_ip_interface
{
// Single-threaded. Construction opens the session and the Class 1 connection.
class Scanner
{
public:
  explicit Scanner(const ConnectionConfig & config);
  ~Scanner();

  Scanner(const Scanner &) = delete;
  Scanner & operator=(const Scanner &) = delete;

  void poll();
  bool connected() const;
  bool feedback_valid() const;
  double feedback_age_ms() const;
  // Copy before the next poll if a stable snapshot is needed.
  std::span<const uint8_t> input() const;
  void set_output(const std::vector<uint8_t> & data);

private:
  struct Impl;
  std::unique_ptr<Impl> impl_;
};
}  // namespace ethernet_ip_interface
