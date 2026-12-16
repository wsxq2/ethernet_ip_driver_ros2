#include <gtest/gtest.h>

#include <array>
#include <cmath>
#include <fstream>
#include <limits>

#include "ethernet_ip_interface/scanner.hpp"

namespace ethernet_ip_interface
{
TEST(Assembly, ScalarRoundTrip)
{
  using enum DataType;
  for (auto type : {SINT, USINT, BYTE, INT, UINT, WORD, DINT, UDINT, DWORD, REAL, LREAL}) {
    Field field{"value", type, 1};
    std::vector<uint8_t> bytes(field.width() + 1, 0xaa);
    EXPECT_TRUE(field.encode(42, bytes));
    EXPECT_EQ(field.decode(bytes), 42);
    EXPECT_EQ(bytes.front(), 0xaa);
    bytes.pop_back();
    EXPECT_FALSE(field.encode(42, bytes));
    EXPECT_THROW(field.decode(bytes), std::out_of_range);
  }
}

TEST(Assembly, RangeAndBitPacking)
{
  std::array<uint8_t, 4> data{0x81};
  const Field flag{"flag", DataType::BOOL, 0, 2};
  EXPECT_TRUE(flag.encode(1, data));
  EXPECT_EQ(data[0], 0x85);
  EXPECT_EQ(flag.decode(data), 1);
  EXPECT_FALSE(flag.encode(2, data));
  EXPECT_TRUE(flag.encode(0, data));
  EXPECT_EQ(data[0], 0x81);
  const Field integer{"integer", DataType::DINT, 0};
  EXPECT_TRUE(integer.encode(-2147483648.0, data));
  EXPECT_EQ(integer.decode(data), -2147483648.0);
  EXPECT_FALSE(integer.encode(2147483648.0, data));
  EXPECT_TRUE(integer.encode(2.99, data));
  EXPECT_EQ(integer.decode(data), 2);
  EXPECT_TRUE(integer.encode(-2.99, data));
  EXPECT_EQ(integer.decode(data), -2);
  EXPECT_TRUE(integer.encode(0.5, data));
  EXPECT_EQ(integer.decode(data), 0);
  EXPECT_FALSE(integer.encode(NAN, data));
  const Field real{"real", DataType::REAL, 0};
  EXPECT_FALSE(real.encode(std::numeric_limits<double>::max(), data));
  const Field word{"word", DataType::DWORD, 0};
  EXPECT_FALSE(word.encode(-1, data));
  EXPECT_TRUE(word.encode(4294967295.0, data));
  EXPECT_EQ(word.decode(data), 4294967295.0);
}

TEST(Config, SampleBytes)
{
  auto config = load_connection(EXAMPLE_FILE, "Connection1");
  EXPECT_EQ(config.path.back(), 0x65);
  EXPECT_EQ(config.input.instance, 101u);
  EXPECT_TRUE(config.output_run_idle_header);
  EXPECT_FALSE(config.input_run_idle_header);
  std::vector<uint8_t> data(config.output.size);
  EXPECT_TRUE(config.output.field("Enable").encode(1, data));
  EXPECT_TRUE(config.output.field("TargetSpeed").encode(10, data));
  EXPECT_TRUE(config.output.field("Counter").encode(100, data));
  EXPECT_EQ(data, (std::vector<uint8_t>{1, 0, 0, 0x20, 0x41, 100, 0}));
  EXPECT_THROW(config.input.field("missing"), std::invalid_argument);
  EXPECT_THROW(load_connection(EXAMPLE_FILE, "missing"), std::invalid_argument);
  EXPECT_THROW(Scanner{config}, std::invalid_argument);
}

TEST(Config, RejectsInvalidDescriptions)
{
  std::ifstream file(EXAMPLE_FILE);
  const std::string sample((std::istreambuf_iterator<char>(file)), {});
  const std::pair<std::string, std::string> changes[] = {
    {"version: 1", "version: 2"}, {"version: 1", "version: 1\nversion: 1"},
    {"assembly: 100", "assembly: 102"}, {"size: 7", "size: 65530"},
    {"0x20", "256"}, {"bit: 0", "bit: 8"}, {"offset: 5", "offset: 4"},
    {"offset: 5", "offset: 6"}, {"Counter", "Enable"}, {"type: REAL", "type: STRING"}};
  for (const auto & [from, to] : changes) {
    SCOPED_TRACE(to);
    auto invalid = sample;
    invalid.replace(invalid.find(from), from.size(), to);
    std::ofstream("invalid.yaml") << invalid;
    EXPECT_THROW(load_connection("invalid.yaml", "Connection1"), std::invalid_argument);
  }
}
TEST(ConnectionConfig, DatagramLimits)
{
  auto config = load_connection(EXAMPLE_FILE, "Connection1");
  config.ip_address = "127.0.0.1";
  config.rpi = std::chrono::milliseconds(10);
  config.feedback_timeout = std::chrono::milliseconds(40);
  config.input.size = 8173;
  EXPECT_THROW(Scanner{config}, std::invalid_argument);
  config.input.size = 5;
  config.output.size = 65484;
  EXPECT_THROW(Scanner{config}, std::invalid_argument);
}

TEST(ConnectionConfig, ForwardOpenBoundaries)
{
  EXPECT_THROW(parse_forward_open_mode("invalid"), std::invalid_argument);
  for (bool header : {false, true}) {
    for (bool output : {false, true}) {
      auto config = load_connection(EXAMPLE_FILE, "Connection1");
      (output ? config.output_run_idle_header : config.input_run_idle_header) = header;
      auto & size = output ? config.output.size : config.input.size;
      size = header ? 505 : 509;
      EXPECT_FALSE(config.uses_large_forward_open());
      config.forward_open_mode = ForwardOpenMode::Large;
      EXPECT_TRUE(config.uses_large_forward_open());
      ++size;
      config.forward_open_mode = ForwardOpenMode::Auto;
      EXPECT_TRUE(config.uses_large_forward_open());
      config.forward_open_mode = ForwardOpenMode::Standard;
      EXPECT_THROW(config.validate_layout(), std::invalid_argument);
      config.forward_open_mode = ForwardOpenMode::Auto;
      size = header ? 65529 : 65533;
      EXPECT_NO_THROW(config.validate_layout());
      ++size;
      EXPECT_THROW(config.validate_layout(), std::invalid_argument);
    }
  }
}
}  // namespace ethernet_ip_interface
