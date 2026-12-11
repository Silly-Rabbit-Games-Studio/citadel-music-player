#include <gtest/gtest.h>

#include <algorithm>

#include "rabbitstudio/audio/audio_graph.hpp"
#include "rabbitstudio/audio/device_discovery.hpp"
#include "rabbitstudio/audio/wasapi_capture.hpp"
#include "rabbitstudio/audio/live_audio_mixer.hpp"

namespace rabbitstudio {

TEST(LiveAudioMixerTest, MixesMonoMicrophoneIntoStereoDesktopAndClamps) {
    LiveAudioMixer mixer(48000, 2);
    AudioCaptureChunk desktop{48000, 2, 100, {0.25F, 0.25F, 0.75F, 0.75F}};
    AudioCaptureChunk microphone{48000, 1, 100, {0.5F, 0.5F}};

    ASSERT_TRUE(mixer.push_desktop(desktop).has_value());
    ASSERT_TRUE(mixer.push_microphone(microphone).has_value());
    const auto mixed = mixer.take_available();

    ASSERT_TRUE(mixed.has_value());
    ASSERT_EQ(mixed->samples.size(), 4u);
    EXPECT_FLOAT_EQ(mixed->samples[0], 0.75F);
    EXPECT_FLOAT_EQ(mixed->samples[1], 0.75F);
    EXPECT_FLOAT_EQ(mixed->samples[2], 1.0F);
    EXPECT_FLOAT_EQ(mixed->samples[3], 1.0F);
    EXPECT_EQ(mixed->timestamp_ns, 100u);
}

TEST(LiveAudioMixerTest, ResamplesMicrophoneToDesktopRate) {
    LiveAudioMixer mixer(48000, 2);
    AudioCaptureChunk desktop{48000, 2, 200, std::vector<float>(8, 0.0F)};
    AudioCaptureChunk microphone{24000, 1, 200, {0.2F, 0.4F}};

    ASSERT_TRUE(mixer.push_microphone(microphone).has_value());
    ASSERT_TRUE(mixer.push_desktop(desktop).has_value());
    const auto mixed = mixer.take_available();

    ASSERT_TRUE(mixed.has_value());
    ASSERT_EQ(mixed->samples.size(), 8u);
    EXPECT_NEAR(mixed->samples[0], 0.2F, 0.001F);
    EXPECT_NEAR(mixed->samples[6], 0.4F, 0.001F);
}

TEST(LiveAudioMixerTest, AppliesIndependentGainAndMuteSettings) {
    LiveAudioMixer mixer(48000, 2);
    ASSERT_TRUE(mixer.set_desktop_mix(0.5F, false).has_value());
    ASSERT_TRUE(mixer.set_microphone_mix(2.0F, true).has_value());
    AudioCaptureChunk desktop{48000, 2, 300, {0.4F, 0.4F}};
    AudioCaptureChunk microphone{48000, 1, 300, {0.3F}};
    ASSERT_TRUE(mixer.push_desktop(desktop).has_value());
    ASSERT_TRUE(mixer.push_microphone(microphone).has_value());

    const auto mixed = mixer.take_available();

    ASSERT_TRUE(mixed.has_value());
    ASSERT_EQ(mixed->samples.size(), 2u);
    EXPECT_FLOAT_EQ(mixed->samples[0], 0.2F);
    EXPECT_FLOAT_EQ(mixed->samples[1], 0.2F);
}
namespace {

AudioConfig test_config() {
    return AudioConfig{48000, 2, 4};
}

AudioGraph fixture_graph_with_constant_sources() {
    const auto config = test_config();
    AudioGraph graph(config);
    EXPECT_TRUE(graph.add_source(AudioSourceId{1}, config).has_value());
    EXPECT_TRUE(graph.add_source(AudioSourceId{2}, config).has_value());
    EXPECT_TRUE(graph.set_source_constant(AudioSourceId{1}, 0.25F).has_value());
    EXPECT_TRUE(graph.set_source_constant(AudioSourceId{2}, 0.5F).has_value());
    return graph;
}

}  // namespace

TEST(AudioGraphTest, MutedSourceDoesNotReachMasterBus) {
    auto graph = fixture_graph_with_constant_sources();
    const auto config = test_config();
    ASSERT_TRUE(graph.set_mute(AudioSourceId{2}, true).has_value());

    AudioBlock output(config);
    ASSERT_TRUE(graph.render_block(AudioTimestamp{0}, output).has_value());

    EXPECT_NEAR(output.rms(), 0.25, 0.0001);
}

TEST(AudioGraphTest, GainIsAppliedBeforeMasterClipping) {
    auto graph = fixture_graph_with_constant_sources();
    const auto config = test_config();
    ASSERT_TRUE(graph.set_gain(AudioSourceId{2}, 0.5F).has_value());

    AudioBlock output(config);
    ASSERT_TRUE(graph.render_block(AudioTimestamp{0}, output).has_value());

    EXPECT_NEAR(output.rms(), 0.5, 0.0001);
}

TEST(AudioGraphTest, MasterBusClipsInsteadOfWrapping) {
    auto graph = fixture_graph_with_constant_sources();
    const auto config = test_config();
    ASSERT_TRUE(graph.set_source_constant(AudioSourceId{1}, 0.8F).has_value());
    ASSERT_TRUE(graph.set_source_constant(AudioSourceId{2}, 0.8F).has_value());

    AudioBlock output(config);
    ASSERT_TRUE(graph.render_block(AudioTimestamp{0}, output).has_value());

    EXPECT_FLOAT_EQ(output.sample(0, 0), 1.0F);
    EXPECT_FLOAT_EQ(output.sample(0, 1), 1.0F);
}

TEST(AudioGraphTest, RenderingReusesCallerOwnedBlockStorage) {
    auto graph = fixture_graph_with_constant_sources();
    const auto config = test_config();
    AudioBlock output(config);
    const auto* storage_before = output.data();

    ASSERT_TRUE(graph.render_block(AudioTimestamp{0}, output).has_value());

    EXPECT_EQ(output.data(), storage_before);
}

TEST(DeviceDiscoveryTest, HostChoosesItsNativeCaptureBackendsAutomatically) {
    const auto profile = detect_host_media_profile();
#if defined(_WIN32)
    EXPECT_EQ(profile.platform, HostPlatform::Windows);
    EXPECT_EQ(profile.screen_backend, "Windows Graphics Capture");
    EXPECT_EQ(profile.audio_backend, "WASAPI");
#elif defined(__APPLE__)
    EXPECT_EQ(profile.platform, HostPlatform::MacOS);
    EXPECT_EQ(profile.screen_backend, "ScreenCaptureKit");
    EXPECT_EQ(profile.audio_backend, "Core Audio");
#else
    EXPECT_EQ(profile.platform, HostPlatform::Linux);
    EXPECT_EQ(profile.screen_backend, "PipeWire");
    EXPECT_EQ(profile.audio_backend, "PipeWire");
#endif
}

TEST(DeviceDiscoveryTest, NativeAudioDevicesHaveStableLabels) {
    const auto devices = discover_native_audio_devices();

    ASSERT_TRUE(devices.has_value());
    for (const auto& device : devices.value()) {
        EXPECT_FALSE(device.id.empty());
        EXPECT_FALSE(device.name.empty());
    }
}

TEST(AudioActivityTest, DetectsSilenceAndAudibleSamples) {
    const std::array<float, 4> silence{0.0F, 0.0F, 0.0F, 0.0F};
    const std::array<float, 4> audible{0.0F, -0.5F, 0.25F, 0.0F};

    EXPECT_TRUE(measure_audio_activity(silence).silent);
    const auto activity = measure_audio_activity(audible);
    EXPECT_FALSE(activity.silent);
    EXPECT_FLOAT_EQ(activity.peak, 0.5F);
    EXPECT_GT(activity.rms, 0.0F);
}

TEST(WasapiCaptureTest, OpensTheDefaultDesktopAudioEndpoint) {
#if !defined(_WIN32)
    GTEST_SKIP() << "WASAPI is Windows-only";
#else
    const auto devices = discover_native_audio_devices();
    ASSERT_TRUE(devices.has_value());
    if (std::none_of(devices.value().begin(), devices.value().end(), [](const auto& device) {
            return device.kind == AudioDeviceKind::Output && device.is_default;
        })) {
        // Opening must still fail cleanly, not crash, when there is nothing to open.
        WindowsWasapiCapture capture;
        EXPECT_FALSE(capture.open_default(AudioDeviceKind::Output).has_value());
        EXPECT_FALSE(capture.active());
        GTEST_SKIP() << "No active default output device";
    }
    WindowsWasapiCapture capture;
    const auto opened = capture.open_default(AudioDeviceKind::Output);
    ASSERT_TRUE(opened.has_value()) << opened.error().message;
    EXPECT_TRUE(capture.active());
    const auto chunk = capture.read_available();
    ASSERT_TRUE(chunk.has_value()) << chunk.error().message;
    EXPECT_GT(chunk.value().sample_rate, 0u);
    EXPECT_GT(chunk.value().channels, 0u);
    EXPECT_TRUE(capture.close().has_value());
    EXPECT_FALSE(capture.active());
#endif
}

TEST(WasapiCaptureTest, OpensDiscoveredDefaultOutputByStableId) {
#if !defined(_WIN32)
    GTEST_SKIP() << "WASAPI is Windows-only";
#else
    const auto devices = discover_native_audio_devices();
    ASSERT_TRUE(devices.has_value());
    const auto selected = std::find_if(devices.value().begin(), devices.value().end(), [](const auto& device) {
        return device.kind == AudioDeviceKind::Output && device.is_default;
    });
    if (selected == devices.value().end()) GTEST_SKIP() << "No active default output device";
    WindowsWasapiCapture capture;
    ASSERT_TRUE(capture.open_device(AudioDeviceKind::Output, selected->id).has_value());
    EXPECT_TRUE(capture.active());
    EXPECT_TRUE(capture.close().has_value());
#endif
}

}  // namespace rabbitstudio
