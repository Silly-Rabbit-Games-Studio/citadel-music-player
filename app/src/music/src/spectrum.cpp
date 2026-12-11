#include "rabbitstudio/music/spectrum.hpp"

#include <algorithm>
#include <cmath>
#include <complex>
#include <numbers>

namespace rabbitstudio::music {
namespace {

void fft(std::vector<std::complex<float>>& data) {
    const std::size_t n = data.size();
    for (std::size_t i = 1, j = 0; i < n; ++i) {
        std::size_t bit = n >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j) std::swap(data[i], data[j]);
    }
    for (std::size_t length = 2; length <= n; length <<= 1) {
        const float angle = -2.0f * std::numbers::pi_v<float> / static_cast<float>(length);
        const std::complex<float> step(std::cos(angle), std::sin(angle));
        for (std::size_t start = 0; start < n; start += length) {
            std::complex<float> w(1.0f, 0.0f);
            for (std::size_t k = 0; k < length / 2; ++k) {
                const auto even = data[start + k];
                const auto odd = data[start + k + length / 2] * w;
                data[start + k] = even + odd;
                data[start + k + length / 2] = even - odd;
                w *= step;
            }
        }
    }
}

}  // namespace

std::vector<float> spectrum_bands(const float* samples, std::size_t frames, int channels, int sample_rate,
                                  int bands) {
    std::vector<float> levels(static_cast<std::size_t>(std::max(bands, 0)), 0.0f);
    if (samples == nullptr || channels <= 0 || sample_rate <= 0 || bands <= 0 || frames < 64) return levels;

    std::size_t size = 64;
    while (size * 2 <= frames && size < 2048) size *= 2;
    const std::size_t offset = frames - size;  // newest audio

    std::vector<std::complex<float>> data(size);
    for (std::size_t i = 0; i < size; ++i) {
        float mono = 0.0f;
        for (int c = 0; c < channels; ++c) mono += samples[(offset + i) * static_cast<std::size_t>(channels) + static_cast<std::size_t>(c)];
        mono /= static_cast<float>(channels);
        // Hann window keeps a pure tone in one or two bars.
        const float window =
            0.5f - 0.5f * std::cos(2.0f * std::numbers::pi_v<float> * static_cast<float>(i) / static_cast<float>(size - 1));
        data[i] = {mono * window, 0.0f};
    }
    fft(data);

    const float nyquist = static_cast<float>(sample_rate) / 2.0f;
    const float low = 40.0f;
    const float high = std::max(low * 2.0f, std::min(nyquist, 16000.0f));
    const float bin_hz = static_cast<float>(sample_rate) / static_cast<float>(size);
    for (int band = 0; band < bands; ++band) {
        const float from = low * std::pow(high / low, static_cast<float>(band) / static_cast<float>(bands));
        const float to = low * std::pow(high / low, static_cast<float>(band + 1) / static_cast<float>(bands));
        auto first = static_cast<std::size_t>(from / bin_hz);
        auto last = static_cast<std::size_t>(to / bin_hz);
        first = std::clamp<std::size_t>(first, 1, size / 2 - 1);
        last = std::clamp<std::size_t>(std::max(last, first), first, size / 2 - 1);
        float peak = 0.0f;
        for (std::size_t bin = first; bin <= last; ++bin) peak = std::max(peak, std::abs(data[bin]));
        // Scale so a full-volume tone reaches the top, then use decibels like a real analyser.
        const float amplitude = peak / (static_cast<float>(size) / 4.0f);
        const float db = 20.0f * std::log10(std::max(amplitude, 1e-6f));
        levels[static_cast<std::size_t>(band)] = std::clamp((db + 60.0f) / 60.0f, 0.0f, 1.0f);
    }
    return levels;
}

}  // namespace rabbitstudio::music
