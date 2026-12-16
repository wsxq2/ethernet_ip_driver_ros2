#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace ethernet_ip_interface
{
enum class DataType { BOOL, SINT, USINT, BYTE, INT, UINT, WORD, DINT, UDINT, DWORD, REAL, LREAL };

struct Field
{
  std::string name;
  DataType type;
  std::size_t offset;
  uint8_t bit = 0;

  std::size_t width() const;
  double decode(std::span<const uint8_t> data) const;
  bool encode(double value, std::span<uint8_t> data) const;
};

struct AssemblyLayout
{
  uint32_t instance = 0;
  std::size_t size = 0;
  std::vector<Field> fields;

  const Field & field(const std::string & name) const;
};
}  // namespace ethernet_ip_interface
