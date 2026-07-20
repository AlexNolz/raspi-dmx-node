#include "raspi_dmx/ArtNetNode.hpp"
#include "raspi_dmx/Config.hpp"
#include "raspi_dmx/DmxOutput.hpp"
#include "raspi_dmx/SerialDmxOutput.hpp"

#include <csignal>
#include <iostream>
#include <memory>

namespace {

volatile std::sig_atomic_t g_should_stop = 0;

void handle_signal(int) {
    g_should_stop = 1;
}

} // namespace

int main(int argc, char** argv) {
    using namespace raspi_dmx;

    Config config;
    if (!parse_config(argc, argv, config, std::cerr)) {
        return 1;
    }

    if (config.show_help) {
        print_usage(std::cout, argv[0]);
        return 0;
    }

    std::signal(SIGINT, handle_signal);
    std::signal(SIGTERM, handle_signal);

    std::unique_ptr<DmxOutput> output;
    if (config.enable_dmx_output) {
        output = std::make_unique<SerialDmxOutput>(
            config.dmx_device,
            config.dmx_refresh_rate,
            config.rse_gpio);
    } else {
        output = std::make_unique<NullDmxOutput>();
    }

    if (!output->start(std::cerr)) {
        return 1;
    }

    ArtNetNode node(config);
    if (!node.open(std::cerr)) {
        output->stop();
        return 1;
    }

    std::cout << config.short_name
              << " listening on UDP port " << config.artnet_port
              << ", universe " << config.artnet_universe
              << ", output " << output->name();

    if (config.enable_dmx_output) {
        std::cout << " on " << config.dmx_device
                  << " at " << config.dmx_refresh_rate << " fps";
        if (config.rse_gpio >= 0) {
            std::cout << ", RSE GPIO " << config.rse_gpio;
        }
    }

    std::cout << '\n';

    bool ok = true;
    while (!g_should_stop) {
        if (!node.process_once(*output, std::cout, std::cerr)) {
            ok = false;
            break;
        }
    }

    node.close();
    output->stop();
    std::cout << "Stopped.\n";
    return ok ? 0 : 1;
}
