#include <algorithm>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "rabbitstudio/platforms/medal_bridge.hpp"
#include "rabbitstudio/platforms/provider_registry.hpp"

namespace rabbitstudio {
namespace {

class RecordingTransport final : public MedalLocalApiTransport {
public:
    Result<void> post(std::string_view url,
                      const std::vector<HttpHeader>& headers,
                      std::string_view body) override {
        url_ = std::string(url);
        headers_ = headers;
        body_ = std::string(body);
        return {};
    }

    std::string url_;
    std::vector<HttpHeader> headers_;
    std::string body_;
};

std::filesystem::path test_directory() {
    const auto path = std::filesystem::temp_directory_path() / "rabbitstudio-medal-bridge-test";
    std::error_code error;
    std::filesystem::remove_all(path, error);
    std::filesystem::create_directories(path, error);
    return path;
}

}  // namespace

TEST(ProviderRegistryTest, MedalIsAReviewOnlyBridgeUntilOfficialAccountApiExists) {
    const auto registry = ProviderRegistry::load_test_registry();
    const auto match = std::find_if(registry.providers().begin(), registry.providers().end(), [](const auto& provider) {
        return provider.id == "medal";
    });

    ASSERT_NE(match, registry.providers().end());
    EXPECT_EQ(match->display_name, "Medal");
    EXPECT_EQ(match->status, ProviderStatus::Unverified);
    EXPECT_EQ(match->auth_mode, ProviderAuthMode::ManualReview);
    EXPECT_TRUE(std::find(match->capabilities.begin(), match->capabilities.end(), "recording-import") !=
                match->capabilities.end());
    EXPECT_TRUE(std::find(match->capabilities.begin(), match->capabilities.end(), "local-clip-trigger") !=
                match->capabilities.end());
    EXPECT_FALSE(registry.find("medal").has_value());
}

TEST(MedalBridgeTest, UsesTheOfficialMedalSiteForExternalSignIn) {
    EXPECT_EQ(MedalBridge::sign_in_url(), "https://medal.tv");
}

TEST(MedalBridgeTest, BuildsOfficialLocalClipRequestWithoutStoringCredentials) {
    MedalClipRequest request;
    request.public_key = "public-test-key";
    request.event_id = "7";
    request.event_name = "Rabbit highlight";
    request.duration_seconds = 30;
    request.capture_delay_ms = 1500;

    const auto result = MedalBridge::build_clip_request(request);

    ASSERT_TRUE(result.has_value());
    EXPECT_EQ(result.value().url, "http://127.0.0.1:12665/api/v1/event/invoke");
    ASSERT_EQ(result.value().headers.size(), 2u);
    EXPECT_EQ(result.value().headers[0].name, "Content-Type");
    EXPECT_EQ(result.value().headers[0].value, "application/json; charset=utf-8");
    EXPECT_EQ(result.value().headers[1].name, "publicKey");
    EXPECT_EQ(result.value().headers[1].value, "public-test-key");
    EXPECT_EQ(result.value().body,
              R"({"eventId":"7","eventName":"Rabbit highlight","triggerActions":["SaveClip"],"clipOptions":{"duration":30,"captureDelayMs":1500}})");
    EXPECT_EQ(result.value().body.find("public-test-key"), std::string::npos);
}

TEST(MedalBridgeTest, RejectsInvalidLocalClipRequest) {
    MedalClipRequest request;
    request.event_id = "1";
    request.event_name = "Highlight";
    request.duration_seconds = 0;

    const auto result = MedalBridge::build_clip_request(request);

    ASSERT_FALSE(result.has_value());
    EXPECT_EQ(result.error().code, ErrorCode::InvalidArgument);
}

TEST(MedalBridgeTest, SendsClipRequestThroughInjectedTransport) {
    MedalClipRequest request;
    request.public_key = "public-test-key";
    request.event_id = "1";
    request.event_name = "Highlight";
    request.duration_seconds = 15;

    RecordingTransport transport;
    const auto result = MedalBridge::trigger_clip(request, transport);

    ASSERT_TRUE(result.has_value());
    EXPECT_EQ(transport.url_, "http://127.0.0.1:12665/api/v1/event/invoke");
    EXPECT_EQ(transport.body_.find("Highlight") != std::string::npos, true);
    EXPECT_EQ(transport.body_.find("public-test-key"), std::string::npos);
}

TEST(MedalBridgeTest, ExportsACompletedRecordingWithAnAtomicRename) {
    const auto root = test_directory();
    const auto source = root / "session.mkv";
    const auto destination = root / "medal-import";
    {
        std::ofstream stream(source, std::ios::binary);
        stream << "playable recording fixture";
    }

    const auto result = MedalBridge::export_recording(source, destination, "My / First: Clip");

    ASSERT_TRUE(result.has_value());
    EXPECT_TRUE(std::filesystem::exists(result.value()));
    EXPECT_EQ(result.value().extension(), ".mkv");
    EXPECT_EQ(result.value().filename().string(), "My-First-Clip.mkv");
    EXPECT_FALSE(std::filesystem::exists(result.value().string() + ".part"));
    std::ifstream copied(result.value(), std::ios::binary);
    EXPECT_EQ(std::string(std::istreambuf_iterator<char>(copied), std::istreambuf_iterator<char>()),
              "playable recording fixture");
}

TEST(MedalBridgeTest, RejectsUnsupportedExportFormat) {
    const auto root = test_directory();
    const auto source = root / "session.txt";
    {
        std::ofstream stream(source, std::ios::binary);
        stream << "not a video";
    }

    const auto result = MedalBridge::export_recording(source, root / "medal-import", "Text");

    ASSERT_FALSE(result.has_value());
    EXPECT_EQ(result.error().code, ErrorCode::InvalidArgument);
}

TEST(MedalBridgeTest, AcceptsCommonVideoClipFormats) {
    const auto root = test_directory();
    for (const auto extension : {".mov", ".webm"}) {
        const auto source = root / (std::string("session") + extension);
        {
            std::ofstream stream(source, std::ios::binary);
            stream << "video clip fixture";
        }

        const auto result = MedalBridge::export_recording(source, root / "medal-import", "Imported Clip");

        ASSERT_TRUE(result.has_value());
        EXPECT_EQ(result.value().extension().string(), extension);
    }
}

}  // namespace rabbitstudio
