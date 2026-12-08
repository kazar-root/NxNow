#pragma once

#include <utility>

namespace nxnow::input
{

// View + Menu together toggle the stream stats, so a lone View or Menu is
// kept from the game for its first 120 ms, in case the other half follows.
// A finger tapping the on-screen button lifts sooner than that: the game
// never saw the press (Diablo's map stayed shut). This remembers a press the
// chord held back for its whole length and hands it back as a tap when it
// ends. A press that outlives the wait reaches the game as it is, and the
// chord itself is no tap.
class ShortcutTapReplay
{
  public:
    struct Taps
    {
        bool view = false;
        bool menu = false;
    };

    // view, menu: the buttons now on one controller. chord: View and Menu
    // are both down (on any controller). held_back: the chord keeps them
    // from the game this frame, and nothing else does.
    Taps Update(bool view, bool menu, bool chord, bool held_back)
    {
        return {Step(view_, view, chord, held_back), Step(menu_, menu, chord, held_back)};
    }

    void Reset()
    {
        view_ = {};
        menu_ = {};
    }

  private:
    struct Button
    {
        bool was_down = false;
        bool held_back = false;
    };

    static bool Step(Button& button, bool down, bool chord, bool held_back)
    {
        bool tap = false;
        if (down && chord)
            button.held_back = false;
        else if (down && !button.was_down)
            button.held_back = held_back;
        else if (down && !held_back)
            button.held_back = false;
        else if (!down && button.was_down)
            tap = std::exchange(button.held_back, false);
        button.was_down = down;
        return tap;
    }

    Button view_;
    Button menu_;
};

} // namespace nxnow::input
