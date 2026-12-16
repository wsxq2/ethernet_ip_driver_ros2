#include "ethernet_ip_interface/assembly.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstring>
#include <limits>
#include <stdexcept>
#include <type_traits>

namespace ethernet_ip_interface
{
namespace
{
template<class Operation>
auto with_type(DataType type, Operation operation)
{
  switch (type) {
    case DataType::BOOL:
    case DataType::BYTE:
    case DataType::USINT: return operation(uint8_t{});
    case DataType::SINT: return operation(int8_t{});
    case DataType::INT: return operation(int16_t{});
    case DataType::WORD:
    case DataType::UINT: return operation(uint16_t{});
    case DataType::DINT: return operation(int32_t{});
    case DataType::DWORD:
    case DataType::UDINT: return operation(uint32_t{});
    case DataType::REAL: return operation(float{});
    case DataType::LREAL: return operation(double{});
  }
  throw std::invalid_argument("Unknown CIP data type");
}

template<class T>
void swap_if_big_endian(T & value)
{
  if constexpr (std::endian::native == std::endian::big) {
    auto bytes = reinterpret_cast<unsigned char *>(&value);
    std::reverse(bytes, bytes + sizeof(T));
  }
}
}  // namespace

std::size_t Field::width() const
{
  return with_type(type, [](auto value) {return sizeof(value);});
}

double Field::decode(std::span<const uint8_t> data) const
{
  return with_type(type, [&](auto value) -> double {
    if (offset >= data.size() || sizeof(value) > data.size() - offset || bit > 7) {
      throw std::out_of_range("Invalid input field: " + name);
    }
    if (type == DataType::BOOL) {
      return (data[offset] >> bit) & 1;
    }
    std::memcpy(&value, data.data() + offset, sizeof(value));
    swap_if_big_endian(value);
    return value;
  });
}

bool Field::encode(double value, std::span<uint8_t> data) const
{
  return with_type(type, [&](auto raw) {
    using T = decltype(raw);
    if (offset >= data.size() || sizeof(T) > data.size() - offset || !std::isfinite(value)) {
      return false;
    }
    if (type == DataType::BOOL) {
      if (bit > 7 || (value != 0 && value != 1)) {
        return false;
      }
      const auto mask = 1u << bit;
      data[offset] = value == 1 ? data[offset] | mask : data[offset] & ~mask;
      return true;
    }
    if constexpr (std::is_integral_v<T>) {
      if (value != std::trunc(value)) {
        return false;
      }
    }
    if (value < std::numeric_limits<T>::lowest() || value > std::numeric_limits<T>::max()) {
      return false;
    }
    raw = static_cast<T>(value);
    swap_if_big_endian(raw);
    std::memcpy(data.data() + offset, &raw, sizeof(raw));
    return true;
  });
}

const Field & AssemblyLayout::field(const std::string & name) const
{
  const auto it = std::ranges::find(fields, name, &Field::name);
  if (it == fields.end()) {
    throw std::invalid_argument("Unknown Assembly field: " + name);
  }
  return *it;
}
}  // namespace ethernet_ip_interface
