#pragma once

#include <cstddef>
#include <vector>

namespace rabbitstudio::music {

// Turns a block of audio into bar heights (0..1) for the Winamp-style visualizer.
// samples: interleaved floats in [-1, 1]; channels are mixed to mono.
// Uses the last power-of-two block (up to 2048 frames) and log-spaced bands
// from ~40 Hz up to half the sample rate.
std::vector<float> spectrum_bands(const float* samples, std::size_t frames, int channels, int sample_rate,
                                  int bands);

}  // namespace rabbitstudio::music
