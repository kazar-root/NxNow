#include "stream/audio/MicrophoneDownmix.hpp"

#include <cassert>
#include <cstdint>
#include <vector>

int main()
{
    using nxnow::audio::AppendMonoFrames;

    // Same signal on both channels: kept as is.
    const int16_t both[] = {1000, 1000, -2000, -2000};
    std::vector<int16_t> out;
    AppendMonoFrames(both, 2, 2, out);
    assert((out == std::vector<int16_t> {1000, -2000}));

    // A headset microphone on the left channel only: not halved.
    const int16_t left_only[] = {8000, 0, -8000, 1, 4000, 0};
    out.clear();
    AppendMonoFrames(left_only, 3, 2, out);
    assert((out == std::vector<int16_t> {8000, -8000, 4000}));

    const int16_t right_only[] = {0, 3000, 0, -3000};
    out.clear();
    AppendMonoFrames(right_only, 2, 2, out);
    assert((out == std::vector<int16_t> {3000, -3000}));

    // Two different signals: averaged, without overflow at full scale.
    const int16_t mixed[] = {32767, 32767, -32768, -32768, 1000, 3000};
    out.clear();
    AppendMonoFrames(mixed, 3, 2, out);
    assert((out == std::vector<int16_t> {32767, -32768, 2000}));

    // Mono input is copied; frames are appended after earlier ones.
    const int16_t mono[] = {5, -5};
    AppendMonoFrames(mono, 2, 1, out);
    assert(out.size() == 5 && out[3] == 5 && out[4] == -5);

    // Silence stays silence.
    const int16_t silence[] = {0, 0, 0, 0};
    out.clear();
    AppendMonoFrames(silence, 2, 2, out);
    assert((out == std::vector<int16_t> {0, 0}));

    AppendMonoFrames(nullptr, 4, 2, out);
    AppendMonoFrames(silence, 0, 2, out);
    assert(out.size() == 2);
    return 0;
}
