#include "raspi_dmx/ArtNetNode.hpp"

#include "raspi_dmx/Constants.hpp"

#include <algorithm>
#include <array>
#include <arpa/inet.h>
#include <cerrno>
#include <cstring>
#include <iomanip>
#include <iostream>
#include <sys/socket.h>
#include <sys/time.h>
#include <utility>
#include <unistd.h>

namespace raspi_dmx {
namespace {

uint16_t read_le16(const uint8_t* data) {
    return static_cast<uint16_t>(data[0]) |
           static_cast<uint16_t>(data[1] << 8);
}

uint16_t read_be16(const uint8_t* data) {
    return static_cast<uint16_t>(data[0] << 8) |
           static_cast<uint16_t>(data[1]);
}

void write_le16(uint8_t* data, uint16_t value) {
    data[0] = static_cast<uint8_t>(value & 0xff);
    data[1] = static_cast<uint8_t>((value >> 8) & 0xff);
}

void write_be16(uint8_t* data, uint16_t value) {
    data[0] = static_cast<uint8_t>((value >> 8) & 0xff);
    data[1] = static_cast<uint8_t>(value & 0xff);
}

std::string endpoint_to_string(const sockaddr_in& address) {
    char ip[INET_ADDRSTRLEN] = {};
    ::inet_ntop(AF_INET, &address.sin_addr, ip, sizeof(ip));

    return std::string(ip) + ":" + std::to_string(ntohs(address.sin_port));
}

bool is_artnet_packet(const uint8_t* packet, std::size_t size) {
    constexpr char kArtNetId[] = "Art-Net";
    return size >= kArtNetHeaderSize &&
           std::memcmp(packet, kArtNetId, sizeof(kArtNetId) - 1) == 0 &&
           packet[7] == 0x00;
}

void copy_fixed(uint8_t* destination, std::size_t size, const std::string& text) {
    const std::size_t copied = std::min(size - 1, text.size());
    std::memcpy(destination, text.data(), copied);
}

void log_dmx_update(
    std::ostream& out,
    const std::string& source,
    uint16_t universe,
    const DmxFrame& frame,
    const DmxUpdate& update) {
    constexpr std::size_t kLoggedChannels = 16;
    constexpr std::size_t kLoggedChanges = 12;

    out << "ArtDMX from " << source
        << " universe=" << universe
        << " channels=" << frame.length()
        << " first=";

    const std::size_t shown = std::min(frame.length(), kLoggedChannels);
    const auto& channels = frame.channels();
    for (std::size_t i = 0; i < shown; ++i) {
        if (i != 0) {
            out << ' ';
        }
        out << std::setw(3) << static_cast<unsigned>(channels[i]);
    }

    if (frame.length() > shown) {
        out << " ...";
    }

    if (update.initial) {
        out << " initial";
    }

    if (!update.changes.empty()) {
        out << " changed=";
        const std::size_t changes_shown = std::min(update.changes.size(), kLoggedChanges);
        for (std::size_t i = 0; i < changes_shown; ++i) {
            if (i != 0) {
                out << ", ";
            }
            out << "ch" << update.changes[i].channel
                << ' ' << static_cast<unsigned>(update.changes[i].old_value)
                << "->" << static_cast<unsigned>(update.changes[i].new_value);
        }
        if (update.changes.size() > changes_shown) {
            out << ", ...";
        }
    } else if (!update.initial) {
        out << " unchanged";
    }

    out << '\n';
}

} // namespace

ArtNetNode::ArtNetNode(Config config)
    : config_(std::move(config)) {
}

ArtNetNode::~ArtNetNode() {
    close();
}

bool ArtNetNode::open(std::ostream& error) {
    socket_fd_ = ::socket(AF_INET, SOCK_DGRAM, 0);
    if (socket_fd_ < 0) {
        error << "Failed to create UDP socket: " << std::strerror(errno) << '\n';
        return false;
    }

    int reuse = 1;
    if (::setsockopt(socket_fd_, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse)) < 0) {
        error << "SO_REUSEADDR failed: " << std::strerror(errno) << '\n';
        close();
        return false;
    }

    timeval timeout {};
    timeout.tv_sec = 1;
    if (::setsockopt(socket_fd_, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout)) < 0) {
        error << "SO_RCVTIMEO failed: " << std::strerror(errno) << '\n';
        close();
        return false;
    }

    sockaddr_in bind_address {};
    bind_address.sin_family = AF_INET;
    bind_address.sin_addr.s_addr = htonl(INADDR_ANY);
    bind_address.sin_port = htons(config_.artnet_port);

    if (::bind(socket_fd_, reinterpret_cast<sockaddr*>(&bind_address), sizeof(bind_address)) < 0) {
        error << "Failed to bind UDP port " << config_.artnet_port
              << ": " << std::strerror(errno) << '\n';
        close();
        return false;
    }

    return true;
}

bool ArtNetNode::process_once(DmxOutput& output, std::ostream& log, std::ostream& error) {
    std::array<uint8_t, kMaxPacketSize> packet {};
    sockaddr_in source {};
    socklen_t source_length = sizeof(source);

    const ssize_t received = ::recvfrom(
        socket_fd_,
        packet.data(),
        packet.size(),
        0,
        reinterpret_cast<sockaddr*>(&source),
        &source_length);

    if (received < 0) {
        if (errno == EINTR || errno == EAGAIN || errno == EWOULDBLOCK) {
            return true;
        }

        error << "recvfrom failed: " << std::strerror(errno) << '\n';
        return false;
    }

    const std::size_t size = static_cast<std::size_t>(received);
    if (!is_artnet_packet(packet.data(), size)) {
        return true;
    }

    const uint16_t opcode = read_le16(packet.data() + 8);
    if (opcode == kOpPoll) {
        send_poll_reply(source);
        if (config_.log_polls) {
            log << "ArtPoll from " << endpoint_to_string(source) << " -> ArtPollReply\n";
        }
        return true;
    }

    if (opcode == kOpArtDmx) {
        return handle_artdmx(packet.data(), size, source, output, log);
    }

    return true;
}

void ArtNetNode::close() {
    if (socket_fd_ >= 0) {
        ::close(socket_fd_);
        socket_fd_ = -1;
    }
}

bool ArtNetNode::handle_artdmx(
    const uint8_t* packet,
    std::size_t size,
    const sockaddr_in& source,
    DmxOutput& output,
    std::ostream& log) {
    if (size < kArtDmxHeaderSize) {
        if (config_.debug_artdmx) {
            log << "ArtDMX malformed from " << endpoint_to_string(source)
                << " size=" << size << '\n';
        }
        return true;
    }

    const uint16_t universe = read_le16(packet + 14);
    const uint16_t declared_length = read_be16(packet + 16);
    const std::size_t available = size - kArtDmxHeaderSize;
    const std::size_t dmx_length = std::min<std::size_t>(
        std::min<std::size_t>(declared_length, available),
        kMaxDmxChannels);

    const bool universe_matches = universe == config_.artnet_universe;
    const bool accepted = config_.accept_any_universe || universe_matches;
    if (config_.debug_artdmx) {
        log << "ArtDMX packet from " << endpoint_to_string(source)
            << " universe=" << universe
            << " expected=" << config_.artnet_universe
            << " declared=" << declared_length
            << " available=" << available
            << " used=" << dmx_length
            << (accepted ? " accepted" : " ignored")
            << '\n';
    }

    if (!accepted) {
        if (config_.log_dmx_changes &&
            (!has_ignored_universe_ || last_ignored_universe_ != universe)) {
            log << "ArtDMX ignored from " << endpoint_to_string(source)
                << " universe=" << universe
                << " expected=" << config_.artnet_universe
                << " (use --universe " << universe
                << " or --any-universe to accept it)\n";
            has_ignored_universe_ = true;
            last_ignored_universe_ = universe;
        }
        return true;
    }

    const DmxUpdate update = frame_.update(packet + kArtDmxHeaderSize, dmx_length);
    if (update.changed) {
        output.submit(frame_);
    }

    if (update.changed || config_.log_all_dmx) {
        if (config_.log_dmx_changes) {
            log_dmx_update(log, endpoint_to_string(source), universe, frame_, update);
        }
    }

    return true;
}

void ArtNetNode::send_poll_reply(const sockaddr_in& destination) {
    std::array<uint8_t, 239> reply {};
    constexpr char kArtNetId[] = "Art-Net";

    std::memcpy(reply.data(), kArtNetId, sizeof(kArtNetId));
    write_le16(reply.data() + 8, kOpPollReply);

    const in_addr own_address = reply_address_for(destination);
    std::memcpy(reply.data() + 10, &own_address, sizeof(own_address));
    write_le16(reply.data() + 14, config_.artnet_port);

    write_be16(reply.data() + 16, 1);       // Firmware version info.
    reply[18] = static_cast<uint8_t>((config_.artnet_universe >> 8) & 0x7f);
    reply[19] = static_cast<uint8_t>((config_.artnet_universe >> 4) & 0x0f);
    write_be16(reply.data() + 20, 0x7fff);  // Unknown OEM, generic node.

    reply[23] = 0xd2; // Indicators normal, port address programming supported.
    copy_fixed(reply.data() + 26, 18, config_.short_name);
    copy_fixed(reply.data() + 44, 64, config_.long_name);
    copy_fixed(reply.data() + 108, 64, "#0001 Art-Net to DMX online");

    write_be16(reply.data() + 172, 1); // One port.
    reply[174] = 0x80;                 // Port 1 can output DMX512.
    reply[182] = 0x80;                 // Output data is being transmitted.
    reply[190] = static_cast<uint8_t>(config_.artnet_universe & 0x0f);
    reply[200] = 0x00;                 // StNode.
    std::memcpy(reply.data() + 207, &own_address, sizeof(own_address));
    reply[211] = 1;                    // Bind index.
    reply[212] = 0x08;                 // Supports 15-bit port address.

    ::sendto(socket_fd_,
             reply.data(),
             reply.size(),
             0,
             reinterpret_cast<const sockaddr*>(&destination),
             sizeof(destination));
}

in_addr ArtNetNode::reply_address_for(const sockaddr_in& peer) const {
    in_addr fallback {};

    const int fd = ::socket(AF_INET, SOCK_DGRAM, 0);
    if (fd < 0) {
        return fallback;
    }

    sockaddr_in connected_peer = peer;
    connected_peer.sin_port = htons(config_.artnet_port);
    if (::connect(fd, reinterpret_cast<sockaddr*>(&connected_peer), sizeof(connected_peer)) < 0) {
        ::close(fd);
        return fallback;
    }

    sockaddr_in local {};
    socklen_t local_length = sizeof(local);
    if (::getsockname(fd, reinterpret_cast<sockaddr*>(&local), &local_length) < 0) {
        ::close(fd);
        return fallback;
    }

    ::close(fd);
    return local.sin_addr;
}

} // namespace raspi_dmx
