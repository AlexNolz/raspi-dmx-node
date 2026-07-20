#include "raspi_dmx/DmxFrame.hpp"

#include <algorithm>

namespace raspi_dmx {

DmxUpdate DmxFrame::update(const uint8_t* data, std::size_t length) {
    DmxUpdate result;
    result.initial = !has_data_;

    const std::size_t clamped_length = std::min(length, channels_.size());
    result.changed = result.initial || clamped_length != length_;

    for (std::size_t i = 0; i < clamped_length; ++i) {
        const uint8_t old_value = result.initial ? 0 : channels_[i];
        const uint8_t new_value = data[i];

        if (result.initial) {
            if (new_value != 0) {
                result.changes.push_back(ChannelChange {i + 1, 0, new_value});
            }
        } else if (old_value != new_value) {
            result.changed = true;
            result.changes.push_back(ChannelChange {i + 1, old_value, new_value});
        }

        channels_[i] = new_value;
    }

    for (std::size_t i = clamped_length; i < length_; ++i) {
        if (channels_[i] != 0) {
            result.changed = true;
            result.changes.push_back(ChannelChange {i + 1, channels_[i], 0});
            channels_[i] = 0;
        }
    }

    for (std::size_t i = clamped_length; i < channels_.size(); ++i) {
        channels_[i] = 0;
    }

    length_ = clamped_length;
    has_data_ = true;
    return result;
}

} // namespace raspi_dmx
