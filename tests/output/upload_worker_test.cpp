#include <filesystem>
#include <fstream>

#include <gtest/gtest.h>

#include "rabbitstudio/output/upload_worker.hpp"

namespace rabbitstudio {

TEST(UploadWorkerTest, EnqueueAndCancelAreBoundedAndObservable) {
    UploadWorker worker(4);
    const auto path = std::filesystem::temp_directory_path() / "rabbitstudio-upload-test.bin";
    std::ofstream(path, std::ios::binary) << "test";
    const UploadJob job{1, "youtube", path, "Test upload"};

    ASSERT_TRUE(worker.enqueue(job).has_value());
    EXPECT_EQ(worker.status(job.id), UploadStatus::Queued);
    ASSERT_TRUE(worker.cancel(job.id).has_value());
    EXPECT_EQ(worker.status(job.id), UploadStatus::Cancelled);
    std::filesystem::remove(path);
}

TEST(UploadWorkerTest, RejectsJobsAfterCapacityIsReached) {
    UploadWorker worker(1);
    const auto path = std::filesystem::temp_directory_path() / "rabbitstudio-upload-capacity-test.bin";
    std::ofstream(path, std::ios::binary) << "test";

    ASSERT_TRUE(worker.enqueue(UploadJob{10, "twitch", path, "One"}).has_value());
    const auto result = worker.enqueue(UploadJob{11, "twitch", path, "Two"});

    ASSERT_FALSE(result.has_value());
    EXPECT_EQ(result.error().code, ErrorCode::Internal);
    std::filesystem::remove(path);
}

}  // namespace rabbitstudio
