#include "raspi_dmx/Config.hpp"

#include <cstdlib>
#include <cstring>
#include <iostream>
#include <limits>

namespace raspi_dmx {
namespace {

bool parse_unsigned(const char* text, unsigned min, unsigned max, unsigned& value) {
    if (text == nullptr || *text == '\0') {
        return false;
    }

    char* end = nullptr;
    const unsigned long parsed = std::strtoul(text, &end, 10);
    if (*end != '\0' || parsed < min || parsed > max) {
        return false;
    }

    value = static_cast<unsigned>(parsed);
    return true;
}

bool parse_int(const char* text, int min, int max, int& value) {
    if (text == nullptr || *text == '\0') {
        return false;
    }

    char* end = nullptr;
    const long parsed = std::strtol(text, &end, 10);
    if (*end != '\0' || parsed < min || parsed > max) {
        return false;
    }

    value = static_cast<int>(parsed);
    return true;
}

const char* option_value(int& index, int argc, char** argv, const char* option, std::ostream& error) {
    if (index + 1 >= argc) {
        error << option << " needs a value\n";
        return nullptr;
    }

    ++index;
    return argv[index];
}

} // namespace

void print_usage(std::ostream& out, const char* program) {
    out << "Usage: " << program << " [options]\n"
        << "\n"
        << "Options:\n"
        << "  --dmx-device PATH     UART device for DMX output (default: /dev/serial0)\n"
        << "  --no-dmx              Receive Art-Net and log, but do not write RS485/DMX\n"
        << "  --universe N          Art-Net universe to output (default: 0)\n"
        << "  --any-universe        Accept and output ArtDMX from any universe\n"
        << "  --debug-artdmx        Log every received ArtDMX packet header\n"
        << "  --log-all-dmx         Log every accepted ArtDMX frame, not only changes\n"
        << "  --fps N               DMX refresh rate, 1..44 Hz (default: 40)\n"
        << "  --rse-gpio N          Optional RS485 direction GPIO for manual RSE mode\n"
        << "  --quiet-polls         Do not log ArtPoll packets\n"
        << "  --quiet-dmx           Do not log ArtDMX changes\n"
        << "  --help                Show this help\n";
}

bool parse_config(int argc, char** argv, Config& config, std::ostream& error) {
    for (int i = 1; i < argc; ++i) {
        const char* arg = argv[i];

        if (std::strcmp(arg, "--help") == 0 || std::strcmp(arg, "-h") == 0) {
            config.show_help = true;
            continue;
        }

        if (std::strcmp(arg, "--no-dmx") == 0) {
            config.enable_dmx_output = false;
            continue;
        }

        if (std::strcmp(arg, "--quiet-polls") == 0) {
            config.log_polls = false;
            continue;
        }

        if (std::strcmp(arg, "--quiet-dmx") == 0) {
            config.log_dmx_changes = false;
            continue;
        }

        if (std::strcmp(arg, "--any-universe") == 0) {
            config.accept_any_universe = true;
            continue;
        }

        if (std::strcmp(arg, "--debug-artdmx") == 0) {
            config.debug_artdmx = true;
            continue;
        }

        if (std::strcmp(arg, "--log-all-dmx") == 0) {
            config.log_all_dmx = true;
            continue;
        }

        if (std::strcmp(arg, "--dmx-device") == 0) {
            const char* value = option_value(i, argc, argv, arg, error);
            if (value == nullptr) {
                return false;
            }
            config.dmx_device = value;
            continue;
        }

        if (std::strcmp(arg, "--universe") == 0) {
            const char* value = option_value(i, argc, argv, arg, error);
            unsigned parsed = 0;
            if (value == nullptr || !parse_unsigned(value, 0, 32767, parsed)) {
                error << "--universe must be in range 0..32767\n";
                return false;
            }
            config.artnet_universe = static_cast<uint16_t>(parsed);
            continue;
        }

        if (std::strcmp(arg, "--fps") == 0) {
            const char* value = option_value(i, argc, argv, arg, error);
            unsigned parsed = 0;
            if (value == nullptr || !parse_unsigned(value, 1, 44, parsed)) {
                error << "--fps must be in range 1..44\n";
                return false;
            }
            config.dmx_refresh_rate = parsed;
            continue;
        }

        if (std::strcmp(arg, "--rse-gpio") == 0) {
            const char* value = option_value(i, argc, argv, arg, error);
            int parsed = -1;
            if (value == nullptr || !parse_int(value, 0, 255, parsed)) {
                error << "--rse-gpio must be a GPIO number in BCM numbering\n";
                return false;
            }
            config.rse_gpio = parsed;
            continue;
        }

        error << "Unknown option: " << arg << '\n';
        print_usage(error, argv[0]);
        return false;
    }

    return true;
}

} // namespace raspi_dmx
