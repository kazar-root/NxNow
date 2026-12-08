#include "input/shortcut_tap_replay_policy.hpp"
#include "stream_overlay_policy.hpp"

#include <cassert>
#include <cstdint>

namespace
{

using nxnow::input::ShortcutTapReplay;
using nxnow::input::StreamShortcutChord;

struct Frame
{
    bool view_tap = false;
    bool menu_tap = false;
    bool toggle_stats = false;
};

// One frame of StreamView: the stats chord, then the replay.
struct Stream
{
    StreamShortcutChord chord;
    ShortcutTapReplay replay;
    std::int64_t now = 1000;

    Frame Step(bool view, bool menu, bool other_owner = false)
    {
        const auto shortcut = chord.Update(view, menu, false, false, true, now);
        const auto taps = replay.Update(view, menu, view && menu, shortcut.capture && !other_owner);
        now += 16;
        return {taps.view, taps.menu, shortcut.toggle_stats};
    }
};

// A finger tap of 60 ms: held back the whole time, replayed on release.
void QuickTapIsReplayed()
{
    Stream stream;
    for (int frame = 0; frame < 4; ++frame)
        assert(!stream.Step(true, false).view_tap);
    const auto release = stream.Step(false, false);
    assert(release.view_tap && !release.menu_tap && !release.toggle_stats);
    assert(!stream.Step(false, false).view_tap);

    for (int frame = 0; frame < 3; ++frame)
        assert(!stream.Step(false, true).menu_tap);
    const auto menu = stream.Step(false, false);
    assert(menu.menu_tap && !menu.view_tap);
}

// Held past the 120 ms wait, View reaches the game as it is: no tap after.
void LongPressIsNotReplayed()
{
    Stream stream;
    for (int frame = 0; frame < 20; ++frame)
        assert(!stream.Step(true, false).view_tap);
    assert(!stream.Step(false, false).view_tap);
}

// View + Menu toggle the stats and are no tap, whichever lifts first.
void ChordIsNotReplayed()
{
    Stream stream;
    assert(!stream.Step(true, false).view_tap);
    assert(!stream.Step(true, true).view_tap);
    const auto menu_up = stream.Step(true, false);
    assert(!menu_up.view_tap && !menu_up.menu_tap);
    const auto both_up = stream.Step(false, false);
    assert(!both_up.view_tap && !both_up.menu_tap && both_up.toggle_stats);
}

// A press taken by something else (the keyboard, the Battle.net intro) is
// not handed to the game afterwards.
void OtherOwnerIsRespected()
{
    Stream stream;
    for (int frame = 0; frame < 3; ++frame)
        stream.Step(true, false, true);
    assert(!stream.Step(false, false).view_tap);

    // Held back by the chord at first, then something else takes it.
    stream.Step(false, true);
    stream.Step(false, true, true);
    assert(!stream.Step(false, false).menu_tap);
}

} // namespace

int main()
{
    QuickTapIsReplayed();
    LongPressIsNotReplayed();
    ChordIsNotReplayed();
    OtherOwnerIsRespected();
}
