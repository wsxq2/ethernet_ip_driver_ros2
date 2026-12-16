#include "ethernet_ip_interface/connection_config.hpp"

#include <yaml-cpp/yaml.h>

#include <map>
#include <set>
#include <stdexcept>

namespace ethernet_ip_interface
{
namespace
{
void check_keys(const YAML::Node & node, unsigned depth = 0)
{
  if (depth > 16) {
    throw std::invalid_argument("Recursive or excessively nested YAML");
  }
  if (node.IsMap()) {
    std::set<std::string> keys;
    for (const auto & item : node) {
      const auto key = item.first.as<std::string>();
      if (!keys.insert(key).second) {
        throw std::invalid_argument("Duplicate key: " + key);
      }
      check_keys(item.second, depth + 1);
    }
  } else if (node.IsSequence()) {
    for (const auto & item : node) {
      check_keys(item, depth + 1);
    }
  }
}

template<class T>
T required(const YAML::Node & node, const std::string & key)
{
  try {
    return node[key].as<T>();
  } catch (const YAML::Exception & error) {
    throw std::invalid_argument(key + ": " + error.what());
  }
}

Field parse_field(const YAML::Node & node)
{
  using enum DataType;
  static const std::map<std::string, DataType> types{
    {"BOOL", BOOL}, {"SINT", SINT}, {"USINT", USINT}, {"BYTE", BYTE},
    {"INT", INT}, {"UINT", UINT}, {"WORD", WORD}, {"DINT", DINT},
    {"UDINT", UDINT}, {"DWORD", DWORD}, {"REAL", REAL}, {"LREAL", LREAL}};

  const auto name = required<std::string>(node, "name");
  const auto type = types.find(required<std::string>(node, "type"));
  if (type == types.end()) {
    throw std::invalid_argument("Unsupported type for " + name);
  }
  Field field{name, type->second, required<std::size_t>(node, "offset")};
  if (field.type == BOOL) {
    const auto bit = required<unsigned>(node, "bit");
    if (bit > 7) {
      throw std::invalid_argument("Invalid bit for " + name);
    }
    field.bit = static_cast<uint8_t>(bit);
  } else if (node["bit"]) {
    throw std::invalid_argument("Only BOOL accepts bit: " + name);
  }
  return field;
}

AssemblyLayout parse_layout(const YAML::Node & assemblies, const YAML::Node & direction)
{
  AssemblyLayout layout;
  layout.instance = required<uint32_t>(direction, "assembly");
  const auto id = std::to_string(layout.instance);
  const YAML::Node node = assemblies[id];
  if (!node.IsMap() || !node["fields"].IsSequence()) {
    throw std::invalid_argument("Missing Assembly or fields: " + id);
  }
  layout.size = required<std::size_t>(node, "size");
  for (const auto & field : node["fields"]) {
    layout.fields.push_back(parse_field(field));
  }
  return layout;
}

void check_layout(const AssemblyLayout & layout)
{
  std::vector<uint8_t> occupied(layout.size);
  std::set<std::string> names;
  for (const auto & field : layout.fields) {
    if (field.name.empty() || !names.insert(field.name).second) {
      throw std::invalid_argument("Empty or duplicate field: " + field.name);
    }
    const auto width = field.width();
    if (field.offset >= layout.size || width > layout.size - field.offset || field.bit > 7) {
      throw std::invalid_argument("Field outside Assembly: " + field.name);
    }
    const uint8_t mask = field.type == DataType::BOOL ? 1u << field.bit : 0xff;
    for (std::size_t i = field.offset; i < field.offset + width; ++i) {
      if (occupied[i] & mask) {
        throw std::invalid_argument("Overlapping field: " + field.name);
      }
      occupied[i] |= mask;
    }
  }
}
}  // namespace

ForwardOpenMode parse_forward_open_mode(const std::string & mode)
{
  if (mode == "auto") {
    return ForwardOpenMode::Auto;
  } else if (mode == "standard") {
    return ForwardOpenMode::Standard;
  } else if (mode == "large") {
    return ForwardOpenMode::Large;
  }
  throw std::invalid_argument("forward_open_mode must be auto, standard or large");
}

bool ConnectionConfig::uses_large_forward_open() const
{
  const auto needs_large = [this](std::size_t size, bool header, const std::string & direction) {
    const std::size_t overhead = 2 + (header ? 4 : 0);
    const bool standard = forward_open_mode == ForwardOpenMode::Standard;
    const auto limit = (standard ? 511 : 65535) - overhead;
    if (size == 0 || size > limit) {
      throw std::invalid_argument(
        direction + (standard ? " Standard" : " Large") +
        " Forward Open requires Assembly size 1.." + std::to_string(limit) +
        ", got " + std::to_string(size));
    }
    return size > 511 - overhead;
  };
  const bool o2t = needs_large(output.size, output_run_idle_header, "O2T");
  const bool t2o = needs_large(input.size, input_run_idle_header, "T2O");
  return forward_open_mode == ForwardOpenMode::Large || o2t || t2o;
}

void ConnectionConfig::validate_layout() const
{
  if (path.empty() || path.size() > 510 || path.size() % 2 != 0) {
    throw std::invalid_argument("Connection path must contain 1 to 255 words");
  }
  uses_large_forward_open();
  check_layout(input);
  check_layout(output);
}

ConnectionConfig load_connection(const std::filesystem::path & path, const std::string & key)
{
  try {
    const YAML::Node root = YAML::LoadFile(path.string());
    check_keys(root);
    if (required<int>(root, "version") != 1) {
      throw std::invalid_argument("Unsupported YAML version");
    }
    const YAML::Node connection = root["connections"][key];
    if (!connection["path"].IsSequence()) {
      throw std::invalid_argument("Missing connection path");
    }
    ConnectionConfig config;
    for (const auto & item : connection["path"]) {
      const auto byte = item.as<unsigned>();
      if (byte > 255) {
        throw std::invalid_argument("Invalid path byte");
      }
      config.path.push_back(static_cast<uint8_t>(byte));
    }
    const auto input = connection["input"];
    const auto output = connection["output"];
    config.input = parse_layout(root["assemblies"], input);
    config.output = parse_layout(root["assemblies"], output);
    config.input_run_idle_header = required<bool>(input, "run_idle_header");
    config.output_run_idle_header = required<bool>(output, "run_idle_header");
    config.validate_layout();
    return config;
  } catch (const std::exception & error) {
    throw std::invalid_argument(path.string() + " [" + key + "]: " + error.what());
  }
}
}  // namespace ethernet_ip_interface
