#pragma once

#include <cstddef>

#include "rabbitstudio/output/encoder.hpp"

namespace rabbitstudio {

class OutputEngine {
public:
    Result<void> start_recording(const EncoderConfig& config);
    Result<void> start_stream(const EncoderConfig& config);
    Result<void> stop_recording();
    Result<void> stop_stream();
    std::size_t encoder_instance_count() const noexcept;

private:
    struct OutputSlot {
        bool active{false};
        EncoderConfig config{};
    };

    Result<void> start_slot(std::size_t index, const EncoderConfig& config);

    OutputSlot recording_{};
    OutputSlot stream_{};
};

}  // namespace rabbitstudio
