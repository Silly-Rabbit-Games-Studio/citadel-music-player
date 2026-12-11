#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <numbers>
#include <vector>

#include "rabbitstudio/music/spectrum.hpp"

using rabbitstudio::music::spectrum_bands;

namespace {
std::vector<float> tone(float hz, int rate, std::size_t frames, int channels, float volume = 1.0f) {
    std::vector<float> samples(frames * static_cast<std::size_t>(channels));
    for (std::size_t i = 0; i < frames; ++i) {
        const float value = volume * std::sin(2.0f * std::numbers::pi_v<float> * hz * static_cast<float>(i) / static_cast<float>(rate));
        for (int c = 0; c < channels; ++c) samples[i * static_cast<std::size_t>(channels) + static_cast<std::size_t>(c)] = value;
    }
    return samples;
}
}  // namespace

TEST(Spectrum, SilenceGivesFlatBars) {
    std::vector<float> silence(4096, 0.0f);
    const auto bars = spectrum_bands(silence.data(), 2048, 2, 48000, 20);
    ASSERT_EQ(bars.size(), 20u);
    for (float bar : bars) EXPECT_FLOAT_EQ(bar, 0.0f);
}

TEST(Spectrum, ALowToneLightsLowBarsAndAHighToneHighBars) {
    const auto low = tone(100.0f, 48000, 2048, 2);
    const auto high = tone(8000.0f, 48000, 2048, 2);
    const auto low_bars = spectrum_bands(low.data(), 2048, 2, 48000, 20);
    const auto high_bars = spectrum_bands(high.data(), 2048, 2, 48000, 20);
    const auto low_peak = std::max_element(low_bars.begin(), low_bars.end()) - low_bars.begin();
    const auto high_peak = std::max_element(high_bars.begin(), high_bars.end()) - high_bars.begin();
    EXPECT_LT(low_peak, 6);
    EXPECT_GT(high_peak, 13);
    EXPECT_GT(low_bars[static_cast<std::size_t>(low_peak)], 0.8f);
}

TEST(Spectrum, QuieterMusicGivesShorterBars) {
    const auto loud = tone(1000.0f, 44100, 2048, 1, 1.0f);
    const auto quiet = tone(1000.0f, 44100, 2048, 1, 0.05f);
    const auto a = spectrum_bands(loud.data(), 2048, 1, 44100, 16);
    const auto b = spectrum_bands(quiet.data(), 2048, 1, 44100, 16);
    EXPECT_GT(*std::max_element(a.begin(), a.end()), *std::max_element(b.begin(), b.end()));
}

TEST(Spectrum, RejectsBadInput) {
    EXPECT_TRUE(spectrum_bands(nullptr, 2048, 2, 48000, 8) == std::vector<float>(8, 0.0f));
    std::vector<float> few(10, 0.5f);
    EXPECT_TRUE(spectrum_bands(few.data(), 10, 1, 48000, 8) == std::vector<float>(8, 0.0f));
    EXPECT_TRUE(spectrum_bands(few.data(), 10, 1, 48000, 0).empty());
}
