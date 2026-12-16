#include "ethernet_ip_interface/scanner.hpp"

#include <ConnectionManager.h>
#include <SessionInfo.h>
#include <cip/connectionManager/NetworkConnectionParametersBuilder.h>
#include <cip/connectionManager/NetworkConnectionParams.h>

#include <algorithm>
#include <iostream>
#include <limits>
#include <optional>
#include <random>
#include <stdexcept>

namespace ethernet_ip_interface
{
using Clock = std::chrono::steady_clock;
using namespace std::chrono_literals;

struct Scanner::Impl
{
  std::shared_ptr<eipScanner::SessionInfo> session;
  eipScanner::ConnectionManager manager;
  eipScanner::IOConnection::WPtr connection;
  std::vector<uint8_t> input;
  std::size_t output_size;
  std::chrono::milliseconds timeout;
  std::optional<Clock::time_point> last_input;
  bool valid_frame = false;

  explicit Impl(const ConnectionConfig & config)
  : session(std::make_shared<eipScanner::SessionInfo>(config.ip_address, 44818, 500ms)),
    input(config.input.size), output_size(config.output.size), timeout(config.feedback_timeout)
  {
    using namespace eipScanner::cip::connectionManager;
    ConnectionParameters params;
    params.connectionPath = config.path;
    params.originatorSerialNumber = std::random_device{}();
    params.o2tRealTimeFormat = config.output_run_idle_header;
    params.t2oRealTimeFormat = config.input_run_idle_header;
    const bool large = config.uses_large_forward_open();
    using Builder = NetworkConnectionParametersBuilder;
    // The builder ORs size bits. Start fresh for each direction.
    // EIPScanner adds the sequence and optional Run/Idle header.
    const auto network = [large](uint16_t size) {
      return Builder(0, large).setConnectionType(Builder::P2P)
             .setPriority(Builder::SCHEDULED).setConnectionSize(size).build();
    };
    params.o2tNetworkConnectionParams = network(output_size);
    params.t2oNetworkConnectionParams = network(input.size());
    params.o2tRPI = params.t2oRPI = static_cast<uint32_t>(config.rpi.count());
    params.transportTypeTrigger = NetworkConnectionParams::CLASS1;
    connection = manager.forwardOpen(session, params, large);
  }

  ~Impl()
  {
    if (!connection.expired()) {
      try {
        manager.forwardClose(session, connection);
      } catch (const std::exception & error) {
        std::cerr << "Forward Close failed: " << error.what() << '\n';
      }
    }
  }
};

Scanner::Scanner(const ConnectionConfig & config)
{
  config.validate_layout();
  if (config.ip_address.empty() || config.rpi <= 0us ||
    config.rpi.count() > std::numeric_limits<uint32_t>::max() ||
    config.feedback_timeout <= std::chrono::duration_cast<std::chrono::milliseconds>(config.rpi))
  {
    throw std::invalid_argument("Invalid address, RPI or feedback timeout");
  }

  // CPF occupies 18 bytes before the Class 1 sequence. EIPScanner receives 8192 bytes.
  if (config.input.size + 20 + (config.input_run_idle_header ? 4 : 0) > 8192) {
    throw std::invalid_argument("T2O datagram exceeds EIPScanner receive buffer");
  }
  if (config.output.size + 20 + (config.output_run_idle_header ? 4 : 0) > 65507) {
    throw std::invalid_argument("O2T datagram exceeds IPv4 UDP payload limit");
  }

  // The completed Impl owns Forward Close even if callback registration fails.
  impl_ = std::make_unique<Impl>(config);
  auto io = impl_->connection.lock();
  if (!io) {
    throw std::runtime_error("Forward Open rejected by " + config.ip_address);
  }
  io->setDataToSend(std::vector<uint8_t>(impl_->output_size));
  io->setReceiveDataListener([this](auto, auto, const auto & data) {
    impl_->valid_frame = data.size() == impl_->input.size();
    if (impl_->valid_frame) {
      std::copy(data.begin(), data.end(), impl_->input.begin());
      impl_->last_input = Clock::now();
    }
  });
}

Scanner::~Scanner() = default;

void Scanner::poll()
{
  if (connected()) {
    impl_->manager.handleConnections(0ms);
  }
}

bool Scanner::connected() const
{
  return !impl_->connection.expired();
}

double Scanner::feedback_age_ms() const
{
  if (!impl_->last_input) {
    return std::numeric_limits<double>::quiet_NaN();
  }
  return std::chrono::duration<double, std::milli>(Clock::now() - *impl_->last_input).count();
}

bool Scanner::feedback_valid() const
{
  return connected() && impl_->valid_frame && feedback_age_ms() <= impl_->timeout.count();
}

std::span<const uint8_t> Scanner::input() const
{
  return impl_->input;
}

void Scanner::set_output(const std::vector<uint8_t> & data)
{
  if (data.size() != impl_->output_size) {
    throw std::invalid_argument("Unexpected output Assembly length");
  }
  if (auto io = impl_->connection.lock()) {
    io->setDataToSend(data);
  } else {
    throw std::runtime_error("I/O connection is closed");
  }
}
}  // namespace ethernet_ip_interface
