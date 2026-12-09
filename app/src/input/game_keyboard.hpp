// SPDX-License-Identifier: GPL-3.0-only
// From LunaONE (app/src/ui/virtual_keyboard.* and game_keyboard.*), by
// KazaR-RooT, under its GPL-3.0-only licence. Every version of NxNow includes
// it, and they are distributed under GPL-3.0 (see NOTICE.md).
// The purple on-screen keyboard during a game. A controller (the one in hand
// or the one on screen) or a finger types; each key goes to the game as a
// key of a real keyboard, through the stream view's usual keyboard path.
#pragma once

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace nxnow::keyboard
{
enum class KeyKind { Character, Shift, Layout, Symbols, Space, Backspace, Submit };

struct VirtualKey
{
    std::string label;
    KeyKind kind = KeyKind::Character;
    // Width in key units: letters are 1, the space bar is wider.
    int span = 1;
};

// The words on the keys, in the interface language.
struct KeyLabels
{
    std::string space = "Space";
    std::string submit = "Send";
};

// Whether the game's keyboard layout can type a character; the others are
// left out of the keyboard. Empty: every key shows.
using TypeableCheck = std::function<bool(const std::string&)>;

// The letter rows of a keyboard: "fr" AZERTY, "de" QWERTZ, "es", "it", "pt",
// "ru" ЙЦУКЕН with a Latin layout one key away, QWERTY otherwise.
// Digits on top, the letters, then shift, @#& (two pages of symbols and
// accents, shift turning the page), space, delete and OK.
class VirtualKeyboard
{
  public:
    VirtualKeyboard(const std::string& letters, KeyLabels labels, TypeableCheck typeable = {});

    const std::vector<std::vector<VirtualKey>>& Rows() const { return rows_; }
    std::size_t Row() const { return row_; }
    std::size_t Column() const { return column_; }
    bool Shifted() const { return shifted_; }
    bool Symbols() const { return symbols_; }
    const VirtualKey& Focused() const { return rows_[row_][column_]; }

    // Moves the focus; left and right wrap within a row, up and down keep
    // the horizontal position as closely as the key widths allow.
    void Move(int dx, int dy);
    void Focus(std::size_t row, std::size_t column);
    void ToggleShift();
    void ToggleLayout();
    void ToggleSymbols();
    // After a capital: a capital starts a word, the letters go back to lower case.
    void LetterTyped();

  private:
    void Build();
    double Centre(std::size_t row, std::size_t column) const;
    // The rows of characters, without what the game's layout cannot type.
    std::vector<std::vector<std::string>> Typeable(const std::vector<std::vector<std::string>>& rows) const;

    KeyLabels labels_;
    TypeableCheck typeable_;
    std::vector<std::vector<std::string>> lower_, upper_, latin_lower_, latin_upper_;
    std::vector<std::vector<VirtualKey>> rows_;
    std::size_t row_ = 1, column_ = 0;
    bool shifted_ = false;
    bool latin_ = false;
    bool has_latin_ = false;
    bool symbols_ = false;
};

// The buttons the keyboard reads, as the game receives them (Xbox names).
enum PadButton : std::uint32_t
{
    kUp = 1u << 0,
    kDown = 1u << 1,
    kLeft = 1u << 2,
    kRight = 1u << 3,
    kA = 1u << 4,
    kB = 1u << 5,
    kX = 1u << 6,
    kY = 1u << 7,
    kMenu = 1u << 8,
    kView = 1u << 9,
    // Any other button or trigger: only waited for after opening.
    kOther = 1u << 10,
    // The keyboard's opacity, less and more.
    kLB = 1u << 11,
    kRB = 1u << 12,
    // Its size, smaller and larger, when let go alone (RT + R3 closes it).
    kLT = 1u << 13,
    kRT = 1u << 14,
    // The symbols and accents, and back to the letters.
    kL3 = 1u << 15,
};

struct Pad
{
    std::uint32_t buttons = 0;
    // The left stick, -1 to 1, y growing downwards.
    float left_x = 0, left_y = 0;
};

// A key for the game's text: characters, or Backspace.
struct TypedKey
{
    bool backspace = false;
    std::string text;
};

// What the keyboard asks of the stream view besides typing. Its size, its
// opacity and its place are the stream view's: settings, also changed in the
// game (Moved: a finger put it somewhere else).
enum class KeyboardAction { None, Submit, Close, MoreTransparent, LessTransparent, Smaller, Larger, Moved };

// Where the keyboard sits in the room around it: x from the left edge (0) to
// the right one (1), y from the top (0) to the bottom (1). It starts at the
// bottom, centred, and always stays whole on the screen.
struct KeyboardPlace
{
    float x = 0.5f, y = 1.0f;
};

// The view the keyboard is drawn in, width × height. A key is at most
// `max_unit` wide; `scale` (the Keyboard size setting, 0.4 to 1) shrinks the
// whole keyboard.
struct KeyboardArea
{
    float width = 0, height = 0, max_unit = 0, scale = 1.0f;
};

// Where the keyboard and its keys are in a view of width × height, for
// drawing and touches (see KeyboardArea and KeyboardPlace).
struct GameKeyboardLayout
{
    struct Key
    {
        float x = 0, y = 0, width = 0, height = 0;
        std::size_t row = 0, column = 0;
    };
    struct Box
    {
        float x = 0, y = 0, width = 0, height = 0;
        bool Contains(float px, float py) const { return px >= x && px <= x + width && py >= y && py <= y + height; }
    };
    float left = 0, top = 0, width = 0, height = 0, unit = 0;
    // The line showing what was typed, and the hint below the keys.
    float field_left = 0, field_width = 0, field_top = 0, field_height = 0, hint_y = 0;
    // Beside that line: − and + for the size on the left, for the opacity on
    // the right, each with its icon between them.
    Box size_less, size_more, fade_less, fade_more;
    float size_icon_x = 0, fade_icon_x = 0;
    std::vector<Key> keys;
};

GameKeyboardLayout LayoutGameKeyboard(const std::vector<std::vector<VirtualKey>>& rows, float width, float height,
                                      float max_unit, float scale = 1.0f, KeyboardPlace place = {});

// What the stream view draws.
struct GameKeyboardView
{
    std::vector<std::vector<VirtualKey>> rows;
    std::size_t row = 0, column = 0;
    bool shifted = false;
    // What the game received since the keyboard opened.
    std::string text;
    // The buttons that type, delete, close…
    std::string hint;
    KeyboardPlace place;
    // A finger held on it: how close to picking it up (0 to 1), then it
    // follows the finger and its frame lights up.
    float holding = 0;
    bool moving = false;
};

class GameKeyboard
{
  public:
    using Clock = std::chrono::steady_clock;

    void Show(const std::string& letters, KeyLabels labels, TypeableCheck typeable = {});
    void Close()
    {
        keys_.reset();
        touches_.clear();
        holding_ = 0;
    }
    bool Open() const { return keys_ != nullptr; }

    // A controller report. A types the focused key, B deletes, X adds a
    // space, Y switches the capitals, L3 the symbols, Menu sends the text,
    // View closes, LB and RB make it more or less transparent, LT and RT
    // smaller or larger. After opening, nothing happens until every button
    // is let go.
    KeyboardAction Update(const Pad& pad, Clock::time_point now, std::vector<TypedKey>& typed);
    // A finger landed at (x, y); `inside` tells whether on the keyboard
    // (otherwise it is the game's). A key types at once, the nearest one
    // when the finger lands between two. Anywhere else on the keyboard (the
    // line of text, its edges), a finger held still makes a bar fill along
    // the top from 0.6 s; at 3 s (Hold) it picks the keyboard up, which then
    // follows it until it lifts (TouchUp: Moved).
    KeyboardAction TouchDown(std::uint64_t finger, float x, float y, const KeyboardArea& area, Clock::time_point now,
                             std::vector<TypedKey>& typed, bool& inside);
    void TouchMove(std::uint64_t finger, float x, float y, const KeyboardArea& area);
    KeyboardAction TouchUp(std::uint64_t finger, float x, float y, const KeyboardArea& area);
    void TouchCancel(std::uint64_t finger);
    // Every frame: a finger held long enough picks the keyboard up.
    void Hold(Clock::time_point now);
    static constexpr std::chrono::milliseconds kHoldShown {600}, kHoldToMove {3000};
    bool Moving() const;

    KeyboardPlace Place() const { return place_; }
    void SetPlace(KeyboardPlace place);
    GameKeyboardView View() const;

  private:
    // A finger on the keyboard but on no key: it may pick the keyboard up.
    struct Touch
    {
        std::uint64_t finger = 0;
        // Where it landed, the keyboard's corner then, and how far it may
        // slide and still pick the keyboard up.
        float x = 0, y = 0, left = 0, top = 0, slop = 0;
        Clock::time_point down_at {};
        bool slid = false, moving = false;
    };

    KeyboardAction Press(std::vector<TypedKey>& typed);
    GameKeyboardLayout Layout(const KeyboardArea& area) const;

    std::unique_ptr<VirtualKeyboard> keys_;
    std::uint32_t previous_ = 0;
    bool latched_ = false;
    // LT or RT pressed alone: it resizes when let go, unless a chord follows.
    std::uint32_t trigger_armed_ = 0;
    std::uint32_t repeat_bit_ = 0;
    Clock::time_point repeat_at_ {};
    std::vector<Touch> touches_;
    float holding_ = 0;
    KeyboardPlace place_;
};

// The characters of a UTF-8 text, one by one.
std::vector<std::string> SplitCharacters(const std::string& text);

namespace keyboard_paint
{
// Colours are 0xAARRGGBB, as LunaONE's keyboard.
inline std::uint32_t Fade(std::uint32_t color, float opacity)
{
    const float alpha = static_cast<float>(color >> 24) * std::clamp(opacity, 0.0f, 1.0f);
    return (static_cast<std::uint32_t>(alpha + 0.5f) << 24) | (color & 0xffffffu);
}

constexpr std::uint32_t kPanel = 0xeb120e1fu, kPanelEdge = 0x40ffffffu, kKey = 0xff2a2340u, kKeyEdge = 0x26ffffffu,
                        kFocus = 0xff7c4dffu, kShift = 0xff4a3a80u, kField = 0xff0b0916u, kText = 0xffffffffu,
                        kSecondary = 0xb3ffffffu;

// The end of `text` that fits in `width`, after an ellipsis.
template <class Canvas> std::string Tail(Canvas& canvas, const std::string& text, float size, float width)
{
    if (canvas.TextWidth(text, size) <= width)
        return text;
    const auto characters = SplitCharacters(text);
    std::string shown;
    for (auto it = characters.rbegin(); it != characters.rend(); ++it)
    {
        if (canvas.TextWidth("…" + *it + shown, size) > width)
            break;
        shown = *it + shown;
    }
    return "…" + shown;
}

template <class Canvas> void Label(Canvas& canvas, const std::string& text, float x, float y, float size, float width,
                                   std::uint32_t color)
{
    if (text.empty())
        return;
    const float needed = canvas.TextWidth(text, size);
    canvas.Text(text, x, y, needed > width && needed > 0 ? std::max(6.0f, size * width / needed) : size, color);
}

// The arrow of the shift key, centred on (x, y), `s` high.
template <class Canvas> void ShiftIcon(Canvas& canvas, float x, float y, float s, bool filled, std::uint32_t color)
{
    const float w = s * 0.42f, stem = s * 0.2f;
    const std::vector<float> arrow {x, y - s / 2,          x + w,    y,          x + stem, y,
                                    x + stem, y + s / 2,   x - stem, y + s / 2,  x - stem, y,
                                    x - w,    y};
    canvas.Polygon(arrow, filled ? color : 0, color, std::max(1.0f, s * 0.09f));
}

// The size icon: a frame with a small square in its corner, centred on (x, y).
template <class Canvas> void SizeIcon(Canvas& canvas, float x, float y, float r, std::uint32_t color)
{
    const float line = std::max(1.0f, r * 0.18f);
    canvas.RoundRect(x - r, y - r, 2 * r, 2 * r, r * 0.2f, 0, color, line);
    canvas.RoundRect(x - r, y + r * 0.1f, r * 0.9f, r * 0.9f, r * 0.15f, color, 0, 0);
}

// The opacity icon: a circle, its left half filled, centred on (x, y), radius r.
template <class Canvas> void FadeIcon(Canvas& canvas, float x, float y, float r, std::uint32_t color)
{
    const float line = std::max(1.0f, r * 0.18f);
    canvas.RoundRect(x - r, y - r, 2 * r, 2 * r, r, 0, color, line);
    std::vector<float> half;
    for (int step = 0; step <= 12; ++step)
    {
        const float angle = 1.5707964f + 3.1415927f * static_cast<float>(step) / 12.0f;
        half.push_back(x + r * std::cos(angle));
        half.push_back(y - r * std::sin(angle));
    }
    canvas.Polygon(half, color, 0, 0);
}

// The delete key's left-pointing tag with a cross, centred on (x, y), `s` high.
template <class Canvas> void BackspaceIcon(Canvas& canvas, float x, float y, float s, std::uint32_t color)
{
    const float h = s * 0.4f, left = x - s * 0.75f, right = x + s * 0.6f, tip = x - s * 0.3f;
    const float line = std::max(1.0f, s * 0.09f);
    canvas.Polygon({left, y, tip, y - h, right, y - h, right, y + h, tip, y + h}, 0, color, line);
    const float c = x + s * 0.15f, d = s * 0.18f;
    canvas.Line(c - d, y - d, c + d, y + d, color, line);
    canvas.Line(c - d, y + d, c + d, y - d, color, line);
}
} // namespace keyboard_paint

// Draws the keyboard in a view of width × height, at its place, `scale` its
// size and `opacity` how solid it is (0.2 to 1): the panel and the keys fade
// fully, the focused key and the letters less, so that they stay readable.
// Canvas has
// RoundRect(left, top, width, height, radius, fill, stroke, line),
// Polygon(points, fill, stroke, line), Line(x1, y1, x2, y2, colour, line),
// Text(text, centre x, centre y, size, colour) and TextWidth(text, size).
template <class Canvas>
void PaintGameKeyboard(Canvas& canvas, const GameKeyboardView& view, float width, float height, float max_unit,
                       float scale = 1.0f, float opacity = 1.0f)
{
    using namespace keyboard_paint;
    const auto layout = LayoutGameKeyboard(view.rows, width, height, max_unit, scale, view.place);
    if (layout.keys.empty())
        return;
    opacity = std::clamp(opacity, 0.2f, 1.0f);
    const float focus = 0.45f + 0.55f * opacity, letters = 0.6f + 0.4f * opacity;
    const std::uint32_t text = Fade(kText, letters);
    const float u = layout.unit;
    // Held by a finger, it has a purple frame; until then, a purple bar
    // fills along its top.
    canvas.RoundRect(layout.left, layout.top, layout.width, layout.height, u * 0.3f, Fade(kPanel, opacity),
                     view.moving ? kFocus : Fade(kPanelEdge, opacity),
                     view.moving ? std::max(2.0f, u * 0.06f) : std::max(1.0f, u * 0.02f));
    if (!view.moving && view.holding > 0)
    {
        const float bar = std::max(3.0f, u * 0.08f), inset = u * 0.3f;
        canvas.RoundRect(layout.left + inset, layout.top + bar * 0.75f,
                         (layout.width - 2 * inset) * std::min(view.holding, 1.0f), bar, bar / 2, kFocus, 0, 0);
    }
    // What the game received, its end if it is long.
    const float field_left = layout.field_left, field_width = layout.field_width;
    canvas.RoundRect(field_left, layout.field_top, field_width, layout.field_height, u * 0.18f,
                     Fade(kField, opacity), Fade(kKeyEdge, opacity), std::max(1.0f, u * 0.02f));
    const float text_size = u * 0.36f;
    canvas.Text(Tail(canvas, view.text + "|", text_size, field_width - u * 0.4f), field_left + field_width / 2,
                layout.field_top + layout.field_height / 2, text_size, text);
    for (const auto& key : layout.keys)
    {
        const auto& item = view.rows[key.row][key.column];
        const bool focused = key.row == view.row && key.column == view.column;
        const bool active = item.kind == KeyKind::Shift && view.shifted;
        const std::uint32_t fill =
            focused ? Fade(kFocus, focus) : Fade(active ? kShift : kKey, opacity);
        canvas.RoundRect(key.x, key.y, key.width, key.height, u * 0.14f, fill,
                         focused ? Fade(kText, focus) : Fade(kKeyEdge, opacity),
                         focused ? std::max(1.5f, u * 0.04f) : std::max(1.0f, u * 0.02f));
        const float cx = key.x + key.width / 2, cy = key.y + key.height / 2;
        if (item.kind == KeyKind::Shift)
            ShiftIcon(canvas, cx, cy, u * 0.42f, view.shifted, text);
        else if (item.kind == KeyKind::Backspace)
            BackspaceIcon(canvas, cx, cy, u * 0.42f, text);
        else
            Label(canvas, item.label, cx, cy, item.span > 1 ? u * 0.3f : u * 0.4f, key.width - u * 0.16f, text);
    }
    // − and + for the size and for the opacity, their icons between them.
    for (const auto* box : {&layout.size_less, &layout.size_more, &layout.fade_less, &layout.fade_more})
    {
        canvas.RoundRect(box->x, box->y, box->width, box->height, u * 0.14f, Fade(kKey, opacity),
                         Fade(kKeyEdge, opacity), std::max(1.0f, u * 0.02f));
        const float cx = box->x + box->width / 2, cy = box->y + box->height / 2, d = u * 0.16f;
        const float line = std::max(1.5f, u * 0.05f);
        canvas.Line(cx - d, cy, cx + d, cy, text, line);
        if (box == &layout.fade_more || box == &layout.size_more)
            canvas.Line(cx, cy - d, cx, cy + d, text, line);
    }
    SizeIcon(canvas, layout.size_icon_x, layout.field_top + layout.field_height / 2, u * 0.2f, text);
    FadeIcon(canvas, layout.fade_icon_x, layout.field_top + layout.field_height / 2, u * 0.2f, text);
    // The hint, on two lines when it has two.
    const auto hint = Fade(kSecondary, letters);
    const auto newline = view.hint.find('\n');
    if (newline == std::string::npos)
    {
        Label(canvas, view.hint, layout.left + layout.width / 2, layout.hint_y, u * 0.24f, layout.width - u * 0.4f,
              hint);
    }
    else
    {
        Label(canvas, view.hint.substr(0, newline), layout.left + layout.width / 2, layout.hint_y - u * 0.17f,
              u * 0.24f, layout.width - u * 0.4f, hint);
        Label(canvas, view.hint.substr(newline + 1), layout.left + layout.width / 2, layout.hint_y + u * 0.17f,
              u * 0.24f, layout.width - u * 0.4f, hint);
    }
}
} // namespace nxnow::keyboard
