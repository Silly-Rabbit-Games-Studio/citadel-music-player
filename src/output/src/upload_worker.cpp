#include "rabbitstudio/output/upload_worker.hpp"

namespace rabbitstudio {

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
