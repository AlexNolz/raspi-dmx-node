#pragma once

#include <cstddef>
#include <cstdint>

namespace raspi_dmx {

constexpr uint16_t kDefaultArtNetPort = 6454;
constexpr uint16_t kOpPoll = 0x2000;
constexpr uint16_t kOpPollReply = 0x2100;
constexpr uint16_t kOpArtDmx = 0x5000;

constexpr std::size_t kArtNetHeaderSize = 10;
constexpr std::size_t kArtDmxHeaderSize = 18;
constexpr std::size_t kMaxPacketSize = 1024;

constexpr std::size_t kMaxDmxChannels = 512;
constexpr std::size_t kDmxPacketSize = kMaxDmxChannels + 1;
constexpr uint8_t kDmxStartCode = 0x00;
constexpr unsigned kDefaultDmxRefreshRate = 40;

} // namespace raspi_dmx
