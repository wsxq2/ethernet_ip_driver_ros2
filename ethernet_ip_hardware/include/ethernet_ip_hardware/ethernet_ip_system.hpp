#pragma once

#include <optional>

#include <ethernet_ip_interface/scanner.hpp>
#include <hardware_interface/system_interface.hpp>

#include "ethernet_ip_hardware/interface_binding.hpp"

namespace ethernet_ip_hardware
{
class EthernetIpSystem final : public hardware_interface::SystemInterface
{
public:
  using CallbackReturn = hardware_interface::CallbackReturn;
  using State = rclcpp_lifecycle::State;

  CallbackReturn on_configure(const State &) override;
  CallbackReturn on_activate(const State &) override;
  CallbackReturn on_deactivate(const State &) override;
  CallbackReturn on_cleanup(const State &) override;
  CallbackReturn on_error(const State &) override;
  CallbackReturn on_shutdown(const State &) override;

  hardware_interface::return_type read(const rclcpp::Time &, const rclcpp::Duration &) override;
  hardware_interface::return_type write(const rclcpp::Time &, const rclcpp::Duration &) override;

private:
  Bindings bind_interfaces(const ethernet_ip_interface::ConnectionConfig & config);
  void update_status(bool valid);

  ethernet_ip_interface::ConnectionConfig config_;
  std::optional<ethernet_ip_interface::Scanner> scanner_;
  Bindings bindings_;
  std::vector<uint8_t> output_;
  bool zero_output_on_timeout_ = false;
  bool set_nan_on_loss_ = true;
  bool feedback_valid_ = false;
};
}  // namespace ethernet_ip_hardware
