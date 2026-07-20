#pragma once

#include "raspi_dmx/DmxOutput.hpp"
#include "raspi_dmx/GpioLine.hpp"

#include <atomic>
#include <mutex>
#include <string>
#include <thread>

namespace raspi_dmx {

class SerialDmxOutput final : public DmxOutput {
public:
    SerialDmxOutput(std::string device, unsigned refresh_rate, int rse_gpio);
    SerialDmxOutput(const SerialDmxOutput&) = delete;
    SerialDmxOutput& operator=(const SerialDmxOutput&) = delete;
    ~SerialDmxOutput() override;

    const char* name() const override {
        return "serial DMX";
    }

    bool start(std::ostream& error) override;
    void submit(const DmxFrame& frame) override;
    void stop() override;

private:
    bool configure_serial(std::ostream& error);
    bool send_frame(const DmxFrame& frame, std::ostream& error);
    bool send_break(std::ostream& error);
    bool write_all(const uint8_t* data, std::size_t size, std::ostream& error);
    void run();

    std::string device_;
    unsigned refresh_rate_ = kDefaultDmxRefreshRate;
    int rse_gpio_ = -1;

    int fd_ = -1;
    GpioLine rse_;

    std::atomic<bool> running_ {false};
    std::thread worker_;
    std::mutex frame_mutex_;
    DmxFrame frame_;
};

} // namespace raspi_dmx
