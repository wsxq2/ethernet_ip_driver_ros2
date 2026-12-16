#include <charconv>
#include <chrono>
#include <iostream>
#include <string_view>
#include <thread>

#include "ethernet_ip_interface/scanner.hpp"

using namespace std::chrono_literals;

int main(int argc, char ** argv)
{
  if (argc < 3 || argc > 6) {
    std::cerr << "Usage: scanner DEVICE.yaml CONNECTION [IP_ADDRESS RPI_US] [auto|standard|large]\n"
              << "With an address the scanner sends zero output and reads one sample.\n";
    return 2;
  }
  try {
    auto config = ethernet_ip_interface::load_connection(argv[1], argv[2]);
    std::cout << "Output Assembly " << config.output.instance << ": " << config.output.size
              << " bytes, input Assembly " << config.input.instance << ": "
              << config.input.size << " bytes\n";
    if (argc == 4 || argc == 6) {
      config.forward_open_mode = ethernet_ip_interface::parse_forward_open_mode(argv[argc - 1]);
    }
    std::cout << (config.uses_large_forward_open() ? "Large (0x5B)" : "Standard (0x54)") << '\n';
    if (argc <= 4) {
      return 0;
    }

    const std::string_view text(argv[4]);
    uint32_t rpi = 0;
    const auto end = text.data() + text.size();
    const auto parsed = std::from_chars(text.data(), end, rpi);
    if (parsed.ec != std::errc{} || parsed.ptr != end || rpi == 0) {
      throw std::invalid_argument("Expected a positive RPI in microseconds");
    }
    config.ip_address = argv[3];
    config.rpi = std::chrono::microseconds(rpi);
    config.feedback_timeout = std::chrono::ceil<std::chrono::milliseconds>(4 * config.rpi);
    ethernet_ip_interface::Scanner scanner(config);
    const auto deadline = std::chrono::steady_clock::now() + config.feedback_timeout;
    while (scanner.connected() && std::chrono::steady_clock::now() < deadline) {
      scanner.poll();
      if (scanner.feedback_valid()) {
        for (const auto & field : config.input.fields) {
          std::cout << field.name << " = " << field.decode(scanner.input()) << '\n';
        }
        return 0;
      }
      std::this_thread::sleep_for(config.rpi / 5);
    }
    std::cerr << "No valid feedback received\n";
  } catch (const std::exception & error) {
    std::cerr << "Scanner failed: " << error.what() << '\n';
  }
  return 1;
}
