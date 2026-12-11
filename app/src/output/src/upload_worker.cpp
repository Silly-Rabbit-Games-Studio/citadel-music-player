#include "rabbitstudio/output/upload_worker.hpp"

namespace rabbitstudio {

RecordingDeliveryPlan plan_recording_delivery(std::chrono::seconds recording_duration,
                                               std::chrono::seconds youtube_part_duration) noexcept {
    constexpr auto medal_clip_limit = std::chrono::minutes{10};
    if (recording_duration <= medal_clip_limit) {
        return {};
    }

    const auto safe_part_duration =
        youtube_part_duration > std::chrono::seconds::zero() ? youtube_part_duration : std::chrono::hours{3};
    const auto duration_seconds = static_cast<std::uint64_t>(recording_duration.count());
    const auto part_seconds = static_cast<std::uint64_t>(safe_part_duration.count());
    const auto part_count = static_cast<std::size_t>((duration_seconds + part_seconds - 1) / part_seconds);
    return {RecordingDestination::YouTube, part_count, part_count > 1};
}

UploadWorker::UploadWorker(std::size_t capacity) : jobs_(capacity) {}

Result<void> UploadWorker::enqueue(const UploadJob& job) {
    if (job.id == 0 || job.provider.empty() || job.media_path.empty()) {
        return Error{ErrorCode::InvalidArgument, "Upload job id, provider, and media path are required"};
    }
    for (const auto& state : jobs_) {
        if (state.active && state.job.id == job.id) {
            return Error{ErrorCode::InvalidArgument, "Upload job id is already queued"};
        }
    }
    for (auto& state : jobs_) {
        if (!state.active) {
            state.active = true;
            state.job = job;
            state.status = UploadStatus::Queued;
            return {};
        }
    }
    return Error{ErrorCode::Internal, "Upload queue capacity is exhausted"};
}

Result<void> UploadWorker::cancel(UploadJobId id) {
    for (auto& state : jobs_) {
        if (state.active && state.job.id == id) {
            state.status = UploadStatus::Cancelled;
            return {};
        }
    }
    return Error{ErrorCode::NotFound, "Upload job was not found"};
}

UploadStatus UploadWorker::status(UploadJobId id) const noexcept {
    for (const auto& state : jobs_) {
        if (state.active && state.job.id == id) {
            return state.status;
        }
    }
    return UploadStatus::Unknown;
}

}  // namespace rabbitstudio
