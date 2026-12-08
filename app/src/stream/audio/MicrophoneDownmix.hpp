#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace nxnow::audio
{

// Appends one mono sample per input frame. A headset microphone often fills
// only one of the two input channels: averaging would then halve the voice,
// so a channel that is near silent next to the other one is ignored.
inline void AppendMonoFrames(const int16_t* interleaved, size_t frames, int channels,
                             std::vector<int16_t>& out)
{
    if (!interleaved || frames == 0 || channels <= 0)
        return;
    if (channels == 1) {
        out.insert(out.end(), interleaved, interleaved + frames);
        return;
    }

    uint64_t energy_left = 0;
    uint64_t energy_right = 0;
    for (size_t i = 0; i < frames; ++i) {
        const int64_t left = interleaved[i * channels];
        const int64_t right = interleaved[i * channels + 1];
        energy_left += static_cast<uint64_t>(left * left);
        energy_right += static_cast<uint64_t>(right * right);
    }
    // Ratio of 100 in energy, 20 dB.
    const bool left_only = energy_right * 100 < energy_left;
    const bool right_only = energy_left * 100 < energy_right;

    out.reserve(out.size() + frames);
    for (size_t i = 0; i < frames; ++i) {
        const int left = interleaved[i * channels];
        const int right = interleaved[i * channels + 1];
        int value = left_only ? left : right_only ? right : (left + right) / 2;
        value = std::clamp(value, -32768, 32767);
        out.push_back(static_cast<int16_t>(value));
    }
}

} // namespace nxnow::audio
