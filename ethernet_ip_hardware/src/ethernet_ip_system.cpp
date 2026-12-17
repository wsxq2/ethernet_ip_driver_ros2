#include "ethernet_ip_hardware/ethernet_ip_system.hpp"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <limits>
#include <set>
#include <stdexcept>

#include <pluginlib/class_list_macros.hpp>

namespace ethernet_ip_hardware
{
namespace
{
using hardware_interface::InterfaceInfo;
using hardware_interface::return_type;
using ethernet_ip_interface::ConnectionConfig;

template<typename T>
T parse(const std::string & value, const std::string & name)
{
  T result{};
  const auto end = value.data() + value.size();
  const auto parsed = std::from_chars(value.data(), end, result);
  if (parsed.ec != std::errc{} || parsed.ptr != end || !std::isfinite(result)) {
    throw std::invalid_argument("Invalid " + name + ": " + value);
  }
  return result;
}

template<class Handle>
InterfaceBinding<Handle> bind_field(
  const InterfaceInfo & info, const ethernet_ip_interface::AssemblyLayout & layout,
  const Handle & handle)
{
  const auto & params = info.parameters;
  const auto & name = params.contains("field") ? params.at("field") : info.name;
  const auto scale = params.contains("scale") ? parse<double>(params.at("scale"), "scale") : 1.0;
  const auto bias = params.contains("bias") ? parse<double>(params.at("bias"), "bias") : 0.0;
  if (scale == 0 || info.data_type != "double" || params.contains("source")) {
    throw std::invalid_argument("Invalid mapping for " + handle->get_name());
  }
  return {layout.field(name), handle, scale, bias};
}

void bind_status(Bindings & bindings, const InterfaceInfo & info, const StateHandle & handle)
{
  if (info.data_type != "double" || info.parameters.at("source") != "driver") {
    throw std::invalid_argument("Invalid status source for " + handle->get_name());
  }
  if (info.name == "connected" && !bindings.connected) {
    bindings.connected = handle;
  } else if (info.name == "feedback_valid" && !bindings.valid) {
    bindings.valid = handle;
  } else if (info.name == "feedback_age_ms" && !bindings.age) {
    bindings.age = handle;
  } else {
    throw std::invalid_argument("Unknown or duplicate driver status: " + info.name);
  }
}
}  // namespace

Bindings EthernetIpSystem::bind_interfaces(const ConnectionConfig & config)
{
  Bindings result;
  std::set<std::string> written;
  for (const auto * group : {&info_.gpios, &info_.joints, &info_.sensors}) {
    for (const auto & component : *group) {
      const auto prefix = component.name + "/";
      if (group == &info_.sensors && !component.command_interfaces.empty()) {
        throw std::invalid_argument("Sensor cannot expose commands: " + component.name);
      }
      for (const auto & info : component.state_interfaces) {
        const auto & handle = get_state_interface_handle(prefix + info.name);
        if (info.parameters.contains("source")) {
          bind_status(result, info, handle);
        } else {
          result.inputs.push_back(bind_field(info, config.input, handle));
        }
      }
      for (const auto & info : component.command_interfaces) {
        const auto & handle = get_command_interface_handle(prefix + info.name);
        auto binding = bind_field(info, config.output, handle);
        if (!written.insert(binding.field.name).second) {
          throw std::invalid_argument("Duplicate command mapping: " + binding.field.name);
        }
        result.outputs.push_back(std::move(binding));
      }
    }
  }
  return result;
}

EthernetIpSystem::CallbackReturn EthernetIpSystem::on_configure(const State &)
{
  try {
    const auto & params = info_.hardware_parameters;
    auto config = ethernet_ip_interface::load_connection(
      params.at("device_config"), params.at("connection"));
    if (params.contains("forward_open_mode")) {
      config.forward_open_mode = ethernet_ip_interface::parse_forward_open_mode(
        params.at("forward_open_mode"));
      config.uses_large_forward_open();
    }
    config.ip_address = params.at("ip_address");
    config.rpi = std::chrono::microseconds(parse<uint32_t>(params.at("rpi_us"), "rpi_us"));
    config.feedback_timeout = std::chrono::milliseconds(
      parse<uint32_t>(params.at("feedback_timeout_ms"), "feedback_timeout_ms"));
    if (config.ip_address.empty() || config.rpi.count() == 0 || config.feedback_timeout <= config.rpi) {
      throw std::invalid_argument("Expected address and feedback timeout > RPI > 0");
    }
    const auto flag = [&params](const std::string & name, bool fallback) {
      const auto it = params.find(name);
      if (it == params.end()) {
        return fallback;
      }
      if (it->second == "false") {
        return false;
      }
      if (it->second != "true") {
        throw std::invalid_argument(name + " must be true or false");
      }
      return true;
    };
    const bool zero = flag("zero_output_on_timeout", false);
    const bool nan_on_loss = flag("set_nan_on_loss", true);
    auto bindings = bind_interfaces(config);
    zero_output_on_timeout_ = zero;
    set_nan_on_loss_ = nan_on_loss;
    output_.assign(config.output.size, 0);
    config_ = std::move(config);
    bindings_ = std::move(bindings);
    update_status(false);
    RCLCPP_INFO(get_logger(), "Configured %s: %zu input bytes, %zu output bytes",
      config_.ip_address.c_str(), config_.input.size, config_.output.size);
    return CallbackReturn::SUCCESS;
  } catch (const std::exception & error) {
    RCLCPP_ERROR(get_logger(), "Configuration failed: %s", error.what());
    return CallbackReturn::ERROR;
  }
}

void EthernetIpSystem::update_status(bool valid)
{
  feedback_valid_ = valid;
  if (!valid && set_nan_on_loss_) {
    for (const auto & binding : bindings_.inputs) {
      set_state(binding.handle, std::numeric_limits<double>::quiet_NaN(), false);
    }
  }
  if (bindings_.connected) {
    set_state(bindings_.connected, scanner_ && scanner_->connected() ? 1.0 : 0.0, false);
  }
  if (bindings_.age) {
    const double age = scanner_ ? scanner_->feedback_age_ms() : std::numeric_limits<double>::quiet_NaN();
    set_state(bindings_.age, age, false);
  }
  if (bindings_.valid) {
    set_state(bindings_.valid, valid ? 1.0 : 0.0, false);
  }
}

EthernetIpSystem::CallbackReturn EthernetIpSystem::on_activate(const State &)
{
  try {
    scanner_.emplace(config_);
    update_status(false);
    RCLCPP_INFO(get_logger(), "Opened EtherNet/IP connection to %s", config_.ip_address.c_str());
    return CallbackReturn::SUCCESS;
  } catch (const std::exception & error) {
    scanner_.reset();
    RCLCPP_ERROR(get_logger(), "Activation failed: %s", error.what());
    return CallbackReturn::ERROR;
  }
}

EthernetIpSystem::CallbackReturn EthernetIpSystem::on_deactivate(const State &)
{
  scanner_.reset();
  update_status(false);
  return CallbackReturn::SUCCESS;
}

EthernetIpSystem::CallbackReturn EthernetIpSystem::on_cleanup(const State & state)
{
  on_deactivate(state);
  bindings_ = {};
  output_.clear();
  config_ = {};
  return CallbackReturn::SUCCESS;
}

EthernetIpSystem::CallbackReturn EthernetIpSystem::on_shutdown(const State & state)
{
  return on_cleanup(state);
}

EthernetIpSystem::CallbackReturn EthernetIpSystem::on_error(const State & state)
{
  return on_cleanup(state);
}

return_type EthernetIpSystem::read(const rclcpp::Time &, const rclcpp::Duration &)
{
  if (!scanner_) {
    return return_type::OK;
  }
  try {
    scanner_->poll();
    if (!scanner_->connected()) {
      update_status(false);
      RCLCPP_ERROR(get_logger(), "EtherNet/IP connection closed");
      return return_type::ERROR;
    }
    bool valid = scanner_->feedback_valid();
    if (valid) {
      for (const auto & binding : bindings_.inputs) {
        const double raw = binding.field.decode(scanner_->input());
        valid &= set_state(binding.handle, raw * binding.scale + binding.bias, false);
      }
    }
    update_status(valid);
    return return_type::OK;
  } catch (const std::exception & error) {
    update_status(false);
    RCLCPP_ERROR(get_logger(), "Read failed: %s", error.what());
    return return_type::ERROR;
  }
}

return_type EthernetIpSystem::write(const rclcpp::Time &, const rclcpp::Duration &)
{
  if (!scanner_) {
    return return_type::OK;
  }
  try {
    if (!feedback_valid_ && !zero_output_on_timeout_) {
      return return_type::OK;
    }
    std::fill(output_.begin(), output_.end(), 0);
    if (feedback_valid_) {
      for (const auto & binding : bindings_.outputs) {
        double command;
        if (!get_command(binding.handle, command, false)) {
          return return_type::OK;
        }
        const double raw = (command - binding.bias) / binding.scale;
        if (!binding.field.encode(raw, output_)) {
          RCLCPP_ERROR(get_logger(), "Invalid command for %s", binding.field.name.c_str());
          return return_type::ERROR;
        }
      }
    }
    scanner_->set_output(output_);
    return return_type::OK;
  } catch (const std::exception & error) {
    RCLCPP_ERROR(get_logger(), "Write failed: %s", error.what());
    return return_type::ERROR;
  }
}
}  // namespace ethernet_ip_hardware

PLUGINLIB_EXPORT_CLASS(ethernet_ip_hardware::EthernetIpSystem, hardware_interface::SystemInterface)
