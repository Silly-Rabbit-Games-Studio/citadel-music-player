#pragma once

#include <string>
#include <vector>

namespace rabbitstudio {

struct AcceptanceProfile {
    std::string name;
    unsigned width{1920};
    unsigned height{1080};
    unsigned frames_per_second{60};

    static AcceptanceProfile standard_1080p60() {
        return AcceptanceProfile{"standard-1080p60", 1920, 1080, 60};
    }
};

struct AcceptanceGate {
    std::string name;
    bool passed{false};
    std::string detail;
};

struct AcceptanceReport {
    std::vector<AcceptanceGate> gates;

    bool passed(const std::string& name) const noexcept;
    bool all_passed() const noexcept;
};

class ReleaseAcceptance {
public:
    static AcceptanceReport run(const AcceptanceProfile& profile);
};

}  // namespace rabbitstudio
