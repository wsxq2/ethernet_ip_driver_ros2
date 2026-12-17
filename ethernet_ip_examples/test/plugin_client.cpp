#include <chrono>
#include <cmath>
#include <fstream>
#include <stdexcept>
#include <thread>

#include <hardware_interface/component_parser.hpp>
#include <hardware_interface/system_interface.hpp>
#include <pluginlib/class_loader.hpp>
#include <rclcpp/rclcpp.hpp>

using namespace std::chrono_literals;
using hardware_interface::CallbackReturn;
using hardware_interface::return_type;

void check(bool ok, const char * message)
{
  if (!ok) {
    throw std::runtime_error(message);
  }
}

int main(int argc, char ** argv)
{
  rclcpp::init(argc, argv);
  std::ifstream file(argv[1]);
  const std::string xml((std::istreambuf_iterator<char>(file)), {});
  hardware_interface::HardwareComponentParams params;
  params.hardware_info = hardware_interface::parse_control_resources_from_urdf(xml).at(0);
  params.hardware_info.hardware_parameters["feedback_timeout_ms"] = "150";
  params.clock = std::make_shared<rclcpp::Clock>();
  auto executor = std::make_shared<rclcpp::executors::SingleThreadedExecutor>();
  params.executor = executor;

  // Exercise all component groups with the same synthetic device.
  auto & info = params.hardware_info;
  const auto setting = info.hardware_parameters.find("set_nan_on_loss");
  const bool nan_on_loss = setting == info.hardware_parameters.end() || setting->second == "true";
  auto & gpio = info.gpios.at(0);
  hardware_interface::ComponentInfo joint;
  joint.name = "axis";
  joint.type = "joint";
  joint.command_interfaces.push_back(gpio.command_interfaces.at(1));
  gpio.command_interfaces.erase(gpio.command_interfaces.begin() + 1);
  auto & velocity = joint.command_interfaces.front();
  velocity.name = "velocity";
  velocity.parameters["scale"] = "0.5";
  velocity.parameters["bias"] = "2";
  info.joints.push_back(joint);

  hardware_interface::ComponentInfo sensor;
  sensor.name = "encoder";
  sensor.type = "sensor";
  sensor.state_interfaces.push_back(gpio.state_interfaces.at(1));
  gpio.state_interfaces.erase(gpio.state_interfaces.begin() + 1);
  info.sensors.push_back(sensor);

  pluginlib::ClassLoader<hardware_interface::SystemInterface> loader(
    "hardware_interface", "hardware_interface::SystemInterface");
  auto system = loader.createSharedInstance(params.hardware_info.hardware_plugin_name);
  check(system->init(params) == CallbackReturn::SUCCESS, "init");
  system->on_export_state_interfaces();
  system->on_export_command_interfaces();
  const rclcpp_lifecycle::State state;
  const rclcpp::Time now(0, 0);
  const auto period = rclcpp::Duration::from_seconds(0.002);
  check(system->on_configure(state) == CallbackReturn::SUCCESS, "configure");
  for (int cycle = 0; cycle < 2; ++cycle) {
    system->set_command("io/Enable", 1.0);
    system->set_command("axis/velocity", 7.0);
    system->set_command("io/Counter", 100.9);
    check(system->on_activate(state) == CallbackReturn::SUCCESS, "activate");
    check(system->get_state<double>("io/connected") == 1, "connected");
    check(std::isnan(system->get_state<double>("io/feedback_age_ms")), "initial age");
    const auto wait_for_input = [&] {
      const auto deadline = std::chrono::steady_clock::now() + 1s;
      while (system->get_state<double>("io/feedback_valid") == 0) {
        check(std::chrono::steady_clock::now() < deadline, "feedback timeout");
        check(system->read(now, period) == return_type::OK, "read");
        check(system->write(now, period) == return_type::OK, "write");
        std::this_thread::sleep_for(1ms);
      }
    };
    wait_for_input();
    check(system->get_state<double>("io/Status") == 7, "status");
    check(system->get_state<double>("encoder/actual_speed") == 2.5, "scaled speed");
    check(system->write(now, period) == return_type::OK, "submit");
    std::this_thread::sleep_for(110ms);
    check(system->read(now, period) == return_type::OK, "send");
    std::this_thread::sleep_for(55ms);
    check(system->read(now, period) == return_type::OK, "expire feedback");
    check(system->get_state<double>("io/feedback_valid") == 0, "expired");
    const double status = system->get_state<double>("io/Status");
    const double speed = system->get_state<double>("encoder/actual_speed");
    check(nan_on_loss ? std::isnan(status) : status == 7, "expired GPIO");
    check(nan_on_loss ? std::isnan(speed) : speed == 2.5, "expired sensor");
    check(system->get_state<double>("io/connected") == 1, "connected during timeout");
    check(system->get_state<double>("io/feedback_age_ms") >= 150, "expired age");
    system->set_command("io/Counter", 101.0);
    check(system->write(now, period) == return_type::OK, "timeout output");
    std::this_thread::sleep_for(55ms);
    check(system->read(now, period) == return_type::OK, "send timeout frame");
    wait_for_input();
    check(system->get_state<double>("io/Status") == 8, "recovered GPIO");
    check(system->get_state<double>("encoder/actual_speed") == 2.5, "recovered sensor");
    check(system->get_command<double>("io/Counter") == 101, "preserve command");
    std::this_thread::sleep_for(110ms);
    check(system->read(now, period) == return_type::OK, "send recovered frame");
    system->set_command("io/Counter", -1.0);
    check(system->write(now, period) == return_type::ERROR, "out of range");
    check(system->on_deactivate(state) == CallbackReturn::SUCCESS, "deactivate");
    check(system->get_state<double>("io/connected") == 0, "disconnected");
  }
  check(system->on_activate(state) == CallbackReturn::ERROR, "expected rejected connection");
  check(system->on_cleanup(state) == CallbackReturn::SUCCESS, "cleanup");
  system.reset();
  rclcpp::shutdown();
}
