#pragma once

#include <iosfwd>
#include <string>

namespace raspi_dmx {

class GpioLine {
public:
    GpioLine() = default;
    GpioLine(const GpioLine&) = delete;
    GpioLine& operator=(const GpioLine&) = delete;
    ~GpioLine();

    bool open_output(int gpio, std::ostream& error);
    bool set(bool high, std::ostream& error);
    void close();

private:
    int value_fd_ = -1;
    int gpio_ = -1;
    std::string value_path_;
};

} // namespace raspi_dmx
