#pragma once

#include <hardware_interface/handle.hpp>
#include <ethernet_ip_interface/assembly.hpp>

namespace ethernet_ip_hardware
{
template<class Handle>
struct InterfaceBinding
{
  ethernet_ip_interface::Field field;
  Handle handle;
  double scale;
  double bias;
};

using StateHandle = hardware_interface::StateInterface::SharedPtr;
using StateBinding = InterfaceBinding<StateHandle>;
using CommandBinding = InterfaceBinding<hardware_interface::CommandInterface::SharedPtr>;

struct Bindings
{
  std::vector<StateBinding> inputs;
  std::vector<CommandBinding> outputs;
  StateHandle connected;
  StateHandle valid;
  StateHandle age;
};
}  // namespace ethernet_ip_hardware
