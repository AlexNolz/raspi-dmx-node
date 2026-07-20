#pragma once

#include <cstdint>
#include <iosfwd>
#include <string>

namespace raspi_dmx {

struct Config {
    uint16_t artnet_port = 6454;
    uint16_t artnet_universe = 0;
    std::string short_name = "raspi-dmx";
    std::string long_name = "raspi-dmx Art-Net to DMX";

    bool enable_dmx_output = true;
    std::string dmx_device = "/dev/serial0";
    unsigned dmx_refresh_rate = 40;
    int rse_gpio = -1;

    bool accept_any_universe = false;
    bool debug_artdmx = false;
    bool log_all_dmx = false;
    bool log_polls = true;
    bool log_dmx_changes = true;
    bool show_help = false;
};

bool parse_config(int argc, char** argv, Config& config, std::ostream& error);
void print_usage(std::ostream& out, const char* program);

} // namespace raspi_dmx
