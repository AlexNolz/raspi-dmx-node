#pragma once

#include "raspi_dmx/DmxFrame.hpp"

#include <iosfwd>

namespace raspi_dmx {

class DmxOutput {
public:
    virtual ~DmxOutput() = default;

    virtual const char* name() const = 0;
    virtual bool start(std::ostream& error) = 0;
    virtual void submit(const DmxFrame& frame) = 0;
    virtual void stop() = 0;
};

class NullDmxOutput final : public DmxOutput {
public:
    const char* name() const override {
        return "log-only";
    }

    bool start(std::ostream&) override {
        return true;
    }

    void submit(const DmxFrame&) override {
    }

    void stop() override {
    }
};

} // namespace raspi_dmx
