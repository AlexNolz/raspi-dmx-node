#pragma once

#include "raspi_dmx/Config.hpp"
#include "raspi_dmx/DmxFrame.hpp"
#include "raspi_dmx/DmxOutput.hpp"

#include <cstddef>
#include <cstdint>
#include <iosfwd>
#include <netinet/in.h>
#include <string>

namespace raspi_dmx {

class ArtNetNode {
public:
    explicit ArtNetNode(Config config);
    ArtNetNode(const ArtNetNode&) = delete;
    ArtNetNode& operator=(const ArtNetNode&) = delete;
    ~ArtNetNode();

    bool open(std::ostream& error);
    bool process_once(DmxOutput& output, std::ostream& log, std::ostream& error);
    void close();

private:
    bool handle_artdmx(
        const uint8_t* packet,
        std::size_t size,
        const sockaddr_in& source,
        DmxOutput& output,
        std::ostream& log);
    void send_poll_reply(const sockaddr_in& destination);
    in_addr reply_address_for(const sockaddr_in& peer) const;

    Config config_;
    int socket_fd_ = -1;
    DmxFrame frame_;
    bool has_ignored_universe_ = false;
    uint16_t last_ignored_universe_ = 0;
};

} // namespace raspi_dmx
