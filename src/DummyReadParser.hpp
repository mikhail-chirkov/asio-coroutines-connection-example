#pragma once

#include <print>
#include <span>

namespace connection {

/// @brief A dummy message layer parser
class DummyReadParser {
 public:
  /// @brief This function should parse and split raw data to the message
  /// structs and store remaining data until the next read
  auto feed(std::span<std::byte> readData) -> void {
    // just output the received data
    for (auto byte : readData) {
      std::print("{:02x} ", static_cast<unsigned>(byte));
    }
    std::print("\n");
  }
};
}  // namespace connection