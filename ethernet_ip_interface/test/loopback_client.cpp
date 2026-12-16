#include <chrono>
#include <cmath>
#include <iostream>
#include <thread>

#include "ethernet_ip_interface/scanner.hpp"

using namespace std::chrono_literals;

int main(int argc, char ** argv)
{
  if (argc != 2) {
    return 1;
  }
  auto config = ethernet_ip_interface::load_connection(argv[1], "Connection1");
  config.ip_address = "127.0.0.1";
  config.rpi = 100ms;
  config.feedback_timeout = 150ms;
  ethernet_ip_interface::Scanner scanner(config);
  if (!scanner.connected() || scanner.feedback_valid() || !std::isnan(scanner.feedback_age_ms())) {
    return 2;
  }
  try {
    scanner.set_output({1});
    return 3;
  } catch (const std::invalid_argument &) {
    // A partial frame must not enter the send buffer.
  }
  scanner.set_output({1, 0, 0, 0x20, 0x41, 100, 0});
  const auto wait_until = [&](auto ready) {
    const auto deadline = std::chrono::steady_clock::now() + 1s;
    while (!ready()) {
      if (std::chrono::steady_clock::now() > deadline) {
        throw std::runtime_error("Loopback receive timeout");
      }
      scanner.poll();
      std::this_thread::sleep_for(1ms);
    }
  };
  wait_until([&] {return scanner.feedback_valid();});
  if (scanner.input()[0] != 7) {
    return 4;
  }
  std::cout << "send malformed" << std::endl;
  wait_until([&] {return !scanner.feedback_valid();});
  if (scanner.feedback_age_ms() >= 150 || scanner.input()[0] != 7) {
    return 5;
  }
  std::cout << "send recovery" << std::endl;
  wait_until([&] {return scanner.feedback_valid();});
  if (scanner.input()[0] != 8) {
    return 6;
  }
  std::this_thread::sleep_for(160ms);
  return scanner.connected() && !scanner.feedback_valid() ? 0 : 7;
}
