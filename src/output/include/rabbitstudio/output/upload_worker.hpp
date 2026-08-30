#pragma once

#include <cstddef>
#include <cstdint>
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
