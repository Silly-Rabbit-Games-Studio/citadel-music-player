#pragma once

#include <cstddef>
#include <cstdint>
#include <chrono>
#include <filesystem>
#include <string>
#include <vector>

#include "rabbitstudio/core/result.hpp"

namespace rabbitstudio {

using UploadJobId = std::uint64_t;

struct UploadJob {
    UploadJobId id{0};
    std::string provider;
    std::filesystem::path media_path;
    std::string title;
};

enum class UploadStatus { Unknown, Queued, Uploading, Completed, Failed, Cancelled };

enum class RecordingDestination { Medal, YouTube };

struct RecordingDeliveryPlan {
    RecordingDestination destination{RecordingDestination::Medal};
    std::size_t part_count{1};
    bool split_required{false};
};

RecordingDeliveryPlan plan_recording_delivery(
    std::chrono::seconds recording_duration,
    std::chrono::seconds youtube_part_duration = std::chrono::hours{3}) noexcept;

class UploadWorker {
public:
    explicit UploadWorker(std::size_t capacity);

    Result<void> enqueue(const UploadJob& job);
    Result<void> cancel(UploadJobId id);
    UploadStatus status(UploadJobId id) const noexcept;

private:
    struct JobState {
        bool active{false};
        UploadJob job{};
        UploadStatus status{UploadStatus::Unknown};
    };

    std::vector<JobState> jobs_;
};

}  // namespace rabbitstudio
