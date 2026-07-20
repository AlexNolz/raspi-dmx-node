#include "raspi_dmx/GpioLine.hpp"

#include <cerrno>
#include <chrono>
#include <cstring>
#include <fcntl.h>
#include <iostream>
#include <string>
#include <sys/stat.h>
#include <thread>
#include <unistd.h>

namespace raspi_dmx {
namespace {

bool exists(const std::string& path) {
    struct stat info {};
    return ::stat(path.c_str(), &info) == 0;
}

bool write_file(const std::string& path, const std::string& value, std::ostream& error) {
    const int fd = ::open(path.c_str(), O_WRONLY | O_CLOEXEC);
    if (fd < 0) {
        error << "Failed to open " << path << ": " << std::strerror(errno) << '\n';
        return false;
    }

    const ssize_t written = ::write(fd, value.c_str(), value.size());
    const int saved_errno = errno;
    ::close(fd);

    if (written != static_cast<ssize_t>(value.size())) {
        error << "Failed to write " << path << ": " << std::strerror(saved_errno) << '\n';
        return false;
    }

    return true;
}

} // namespace

GpioLine::~GpioLine() {
    close();
}

bool GpioLine::open_output(int gpio, std::ostream& error) {
    if (gpio < 0) {
        return true;
    }

    gpio_ = gpio;
    const std::string gpio_path = "/sys/class/gpio/gpio" + std::to_string(gpio_);
    value_path_ = gpio_path + "/value";

    if (!exists(gpio_path)) {
        if (!write_file("/sys/class/gpio/export", std::to_string(gpio_), error)) {
            return false;
        }

        for (int tries = 0; tries < 20 && !exists(gpio_path); ++tries) {
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
    }

    if (!write_file(gpio_path + "/direction", "out", error)) {
        return false;
    }

    value_fd_ = ::open(value_path_.c_str(), O_WRONLY | O_CLOEXEC);
    if (value_fd_ < 0) {
        error << "Failed to open " << value_path_ << ": " << std::strerror(errno) << '\n';
        return false;
    }

    return set(false, error);
}

bool GpioLine::set(bool high, std::ostream& error) {
    if (value_fd_ < 0) {
        return true;
    }

    const char value = high ? '1' : '0';
    if (::lseek(value_fd_, 0, SEEK_SET) < 0) {
        error << "Failed to seek " << value_path_ << ": " << std::strerror(errno) << '\n';
        return false;
    }

    if (::write(value_fd_, &value, 1) != 1) {
        error << "Failed to write " << value_path_ << ": " << std::strerror(errno) << '\n';
        return false;
    }

    return true;
}

void GpioLine::close() {
    if (value_fd_ >= 0) {
        ::close(value_fd_);
        value_fd_ = -1;
    }
}

} // namespace raspi_dmx
