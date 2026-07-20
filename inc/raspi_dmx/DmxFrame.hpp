#pragma once

#include "raspi_dmx/Constants.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace raspi_dmx {

struct ChannelChange {
    std::size_t channel = 0;
    uint8_t old_value = 0;
    uint8_t new_value = 0;
};

struct DmxUpdate {
    bool changed = false;
    bool initial = false;
    std::vector<ChannelChange> changes;
};

class DmxFrame {
public:
    DmxUpdate update(const uint8_t* data, std::size_t length);

    const std::array<uint8_t, kMaxDmxChannels>& channels() const {
        return channels_;
    }

    std::size_t length() const {
        return length_;
    }

    bool has_data() const {
        return has_data_;
    }

private:
    std::array<uint8_t, kMaxDmxChannels> channels_ {};
    std::size_t length_ = kMaxDmxChannels;
    bool has_data_ = false;
};

} // namespace raspi_dmx
