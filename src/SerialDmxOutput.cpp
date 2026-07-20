#include "raspi_dmx/SerialDmxOutput.hpp"

#include <algorithm>
#include <array>
#include <cerrno>
#include <chrono>
#include <cstring>
#include <fcntl.h>
#include <iostream>
#include <sys/ioctl.h>
#include <thread>
#include <utility>
#include <unistd.h>

#if __has_include(<asm/termbits.h>)
#include <asm/ioctls.h>
#include <asm/termbits.h>
#else
#include <asm-generic/ioctls.h>
#include <asm-generic/termbits.h>
#endif

namespace raspi_dmx {
namespace {

constexpr auto kBreakDuration = std::chrono::microseconds(120);
constexpr auto kMarkAfterBreak = std::chrono::microseconds(16);
constexpr unsigned kDmxBaudRate = 250000;

} // namespace

SerialDmxOutput::SerialDmxOutput(std::string device, unsigned refresh_rate, int rse_gpio)
    : device_(std::move(device)),
      refresh_rate_(refresh_rate),
      rse_gpio_(rse_gpio) {
}

SerialDmxOutput::~SerialDmxOutput() {
    stop();
}

bool SerialDmxOutput::start(std::ostream& error) {
    fd_ = ::open(device_.c_str(), O_RDWR | O_NOCTTY | O_CLOEXEC);
    if (fd_ < 0) {
        error << "Failed to open DMX UART " << device_ << ": " << std::strerror(errno) << '\n';
        return false;
    }

    if (!configure_serial(error)) {
        stop();
        return false;
    }

    if (rse_gpio_ >= 0 && !rse_.open_output(rse_gpio_, error)) {
        stop();
        return false;
    }

    running_ = true;
    worker_ = std::thread(&SerialDmxOutput::run, this);
    return true;
}

void SerialDmxOutput::submit(const DmxFrame& frame) {
    std::lock_guard<std::mutex> lock(frame_mutex_);
    frame_ = frame;
}

void SerialDmxOutput::stop() {
    running_ = false;

    if (worker_.joinable()) {
        worker_.join();
    }

    if (fd_ >= 0) {
        ::ioctl(fd_, TCSBRK, 1);
    }

    std::cerr.clear();
    rse_.set(false, std::cerr);
    rse_.close();

    if (fd_ >= 0) {
        ::close(fd_);
        fd_ = -1;
    }
}

bool SerialDmxOutput::configure_serial(std::ostream& error) {
    termios2 options {};
    if (::ioctl(fd_, TCGETS2, &options) < 0) {
        error << "TCGETS2 failed for " << device_ << ": " << std::strerror(errno) << '\n';
        return false;
    }

    options.c_iflag = IGNPAR;
    options.c_oflag = 0;
    options.c_lflag = 0;
    options.c_cflag &= ~(CBAUD | CSIZE | PARENB | PARODD | CRTSCTS);
    options.c_cflag |= BOTHER | CS8 | CSTOPB | CLOCAL | CREAD;
    options.c_cc[VMIN] = 0;
    options.c_cc[VTIME] = 0;
    options.c_ispeed = kDmxBaudRate;
    options.c_ospeed = kDmxBaudRate;

    if (::ioctl(fd_, TCSETS2, &options) < 0) {
        error << "TCSETS2 failed for " << device_ << ": " << std::strerror(errno) << '\n';
        return false;
    }

    ::ioctl(fd_, TCFLSH, TCIOFLUSH);
    return true;
}

bool SerialDmxOutput::send_break(std::ostream& error) {
    if (::ioctl(fd_, TIOCSBRK, 0) < 0) {
        error << "TIOCSBRK failed for " << device_ << ": " << std::strerror(errno) << '\n';
        return false;
    }

    std::this_thread::sleep_for(kBreakDuration);

    if (::ioctl(fd_, TIOCCBRK, 0) < 0) {
        error << "TIOCCBRK failed for " << device_ << ": " << std::strerror(errno) << '\n';
        return false;
    }

    std::this_thread::sleep_for(kMarkAfterBreak);
    return true;
}

bool SerialDmxOutput::write_all(const uint8_t* data, std::size_t size, std::ostream& error) {
    std::size_t written_total = 0;
    while (written_total < size) {
        const ssize_t written = ::write(fd_, data + written_total, size - written_total);
        if (written < 0) {
            if (errno == EINTR) {
                continue;
            }

            error << "DMX write failed for " << device_ << ": " << std::strerror(errno) << '\n';
            return false;
        }

        written_total += static_cast<std::size_t>(written);
    }

    return true;
}

bool SerialDmxOutput::send_frame(const DmxFrame& frame, std::ostream& error) {
    std::array<uint8_t, kDmxPacketSize> packet {};
    packet[0] = kDmxStartCode;

    const auto& channels = frame.channels();
    std::copy(channels.begin(), channels.end(), packet.begin() + 1);

    if (rse_gpio_ >= 0 && !rse_.set(true, error)) {
        return false;
    }

    if (!send_break(error)) {
        if (rse_gpio_ >= 0) {
            rse_.set(false, error);
        }
        return false;
    }

    if (!write_all(packet.data(), packet.size(), error)) {
        if (rse_gpio_ >= 0) {
            rse_.set(false, error);
        }
        return false;
    }

    if (::ioctl(fd_, TCSBRK, 1) < 0) {
        error << "TCSBRK/drain failed for " << device_ << ": " << std::strerror(errno) << '\n';
        if (rse_gpio_ >= 0) {
            rse_.set(false, error);
        }
        return false;
    }

    if (rse_gpio_ >= 0 && !rse_.set(false, error)) {
        return false;
    }

    return true;
}

void SerialDmxOutput::run() {
    const auto frame_interval = std::chrono::microseconds(1000000 / refresh_rate_);
    auto next_frame = std::chrono::steady_clock::now();

    while (running_) {
        DmxFrame frame;
        {
            std::lock_guard<std::mutex> lock(frame_mutex_);
            frame = frame_;
        }

        if (!send_frame(frame, std::cerr)) {
            std::this_thread::sleep_for(std::chrono::milliseconds(250));
        }

        next_frame += frame_interval;
        const auto now = std::chrono::steady_clock::now();
        if (next_frame > now) {
            std::this_thread::sleep_until(next_frame);
        } else {
            next_frame = now;
        }
    }
}

} // namespace raspi_dmx
