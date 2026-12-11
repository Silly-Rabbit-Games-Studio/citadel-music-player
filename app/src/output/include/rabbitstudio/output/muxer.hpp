#pragma once

#include <filesystem>
#include <fstream>

#include "rabbitstudio/output/encoder.hpp"

namespace rabbitstudio {

class MkvMuxer final : public PacketSink {
public:
    MkvMuxer() = default;
    ~MkvMuxer() override;

    MkvMuxer(const MkvMuxer&) = delete;
    MkvMuxer& operator=(const MkvMuxer&) = delete;

    Result<void> open(const std::filesystem::path& path);
    Result<void> push(const EncodedPacket& packet) override;
    Result<void> finish();

    static bool needs_recovery(const std::filesystem::path& path);

private:
    std::filesystem::path path_;
    std::ofstream stream_;
    bool finished_{false};
};

}  // namespace rabbitstudio
