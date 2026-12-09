// SPDX-License-Identifier: GPL-3.0-only
// The purple keyboard (input/game_keyboard): controller, taps and drawing.
// Build with app/src/input/game_keyboard.cpp.
#include "input/game_keyboard.hpp"

#include <cassert>
#include <cmath>
#include <chrono>
#include <string>
#include <vector>

using namespace nxnow::keyboard;
using namespace std::chrono_literals;

namespace
{
struct Session
{
    GameKeyboard keyboard;
    GameKeyboard::Clock::time_point now {};
    std::vector<TypedKey> typed;

    KeyboardAction Press(std::uint32_t buttons)
    {
        auto action = keyboard.Update({buttons}, now += 16ms, typed);
        if (action == KeyboardAction::None)
            action = keyboard.Update({0}, now += 16ms, typed);
        return action;
    }

    std::string Text() const
    {
        std::string text;
        for (const auto& key : typed)
        {
            if (key.backspace)
                text += "<";
            else
                text += key.text;
        }
        return text;
    }
};

// A finger touching (x, y) and lifting at once.
KeyboardAction Tap(GameKeyboard& keyboard, float x, float y, float width, float height, float max_unit, float scale,
                   std::vector<TypedKey>& typed, bool& inside)
{
    const KeyboardArea area {width, height, max_unit, scale};
    const auto action = keyboard.TouchDown(7, x, y, area, {}, typed, inside);
    keyboard.TouchUp(7, x, y, area);
    return action;
}

struct FakeCanvas
{
    int rects = 0, texts = 0, polygons = 0, lines = 0;
    std::vector<std::string> labels;
    void RoundRect(float, float, float, float, float, std::uint32_t, std::uint32_t, float) { ++rects; }
    void Polygon(const std::vector<float>& points, std::uint32_t, std::uint32_t, float)
    {
        assert(points.size() >= 6 && points.size() % 2 == 0);
        ++polygons;
    }
    void Line(float, float, float, float, std::uint32_t, float) { ++lines; }
    float TextWidth(const std::string& text, float size) { return static_cast<float>(text.size()) * size * 0.5f; }
    void Text(const std::string& text, float, float, float, std::uint32_t)
    {
        ++texts;
        labels.push_back(text);
    }
};
} // namespace

int main()
{
    // AZERTY, focused on the first letter after opening.
    {
        Session s;
        s.keyboard.Show("fr", {"Espace", "Valider"});
        auto view = s.keyboard.View();
        assert(view.rows.size() == 5);
        assert(view.rows[0].size() == 10 && view.rows[0][0].label == "1");
        assert(view.rows[1][0].label == "a" && view.rows[1][1].label == "z");
        assert(view.rows[3][6].label == "é");
        assert(view.rows[4].back().kind == KeyKind::Submit && view.rows[4].back().label == "Valider");
        assert(view.row == 1 && view.column == 0);

        // The buttons that opened it wait to be let go.
        assert(s.keyboard.Update({kA | kOther}, s.now += 16ms, s.typed) == KeyboardAction::None);
        assert(s.typed.empty());
        // Still held: nothing; let go, then A types.
        assert(s.Press(kA) == KeyboardAction::None);
        assert(s.typed.empty());
        assert(s.Press(kA) == KeyboardAction::None);
        assert(s.Text() == "a");

        // Right, A: z. Y then a letter: one capital, then lower case again.
        s.Press(kRight);
        s.Press(kA);
        s.Press(kY);
        assert(s.keyboard.View().shifted);
        s.Press(kA);
        assert(!s.keyboard.View().shifted);
        s.Press(kA);
        assert(s.Text() == "azZz");

        // X adds a space, B deletes, Menu sends, View closes.
        s.Press(kX);
        s.Press(kB);
        assert(s.Text() == "azZz <");
        assert(s.Press(kMenu) == KeyboardAction::Submit);
        assert(s.Press(kView) == KeyboardAction::Close);
        assert(s.Press(kLB) == KeyboardAction::MoreTransparent);
        assert(s.Press(kRB) == KeyboardAction::LessTransparent);

        // Left wraps within the row; up and down keep the column.
        s.Press(kLeft);
        s.Press(kLeft);
        assert(s.keyboard.View().column == 9);
        s.Press(kUp);
        assert(s.keyboard.View().row == 0);
        s.Press(kUp);
        assert(s.keyboard.View().row == 0);
        for (int i = 0; i < 4; ++i)
            s.Press(kDown);
        assert(s.keyboard.View().row == 4);
        // The last key of the bottom row is OK.
        s.Press(kRight);
        s.Press(kRight);
        s.Press(kRight);
        s.Press(kRight);
        const auto bottom = s.keyboard.View();
        if (bottom.rows[4][bottom.column].kind == KeyKind::Submit)
            assert(s.Press(kA) == KeyboardAction::Submit);
    }

    // A held direction repeats after 420 ms, then every 110 ms; the stick counts.
    {
        Session s;
        s.keyboard.Show("en", {});
        s.Press(0);
        s.keyboard.Update({kRight}, s.now += 16ms, s.typed);
        assert(s.keyboard.View().column == 1);
        s.keyboard.Update({kRight}, s.now += 300ms, s.typed);
        assert(s.keyboard.View().column == 1);
        s.keyboard.Update({kRight}, s.now += 130ms, s.typed);
        assert(s.keyboard.View().column == 2);
        s.keyboard.Update({kRight}, s.now += 115ms, s.typed);
        assert(s.keyboard.View().column == 3);
        s.keyboard.Update({0}, s.now += 16ms, s.typed);
        Pad stick;
        stick.left_y = 0.9f;
        s.keyboard.Update(stick, s.now += 16ms, s.typed);
        assert(s.keyboard.View().row == 2);
    }

    // Russian keeps a Latin layout one key away.
    {
        Session s;
        s.keyboard.Show("ru", {});
        assert(s.keyboard.View().rows[1][0].label == "й");
        const auto actions = s.keyboard.View().rows[4];
        assert(actions[1].kind == KeyKind::Symbols && actions[2].kind == KeyKind::Layout);
    }

    // Taps: a key types, outside the keyboard is not its touch.
    {
        Session s;
        s.keyboard.Show("en", {});
        const float width = 1280, height = 720, unit = 80;
        const auto layout = LayoutGameKeyboard(s.keyboard.View().rows, width, height, unit);
        assert(layout.top > height * 0.3f && layout.top + layout.height <= height);
        assert(layout.left > 0 && layout.left + layout.width < width);
        bool inside = true;
        Tap(s.keyboard, 10, 10, width, height, unit, 1.0f, s.typed, inside);
        assert(!inside && s.typed.empty());
        for (const auto& key : layout.keys)
            if (key.row == 2 && key.column == 0)
            {
                Tap(s.keyboard, key.x + key.width / 2, key.y + key.height / 2, width, height, unit, 1.0f, s.typed, inside);
                break;
            }
        assert(inside && s.Text() == "a");
        for (const auto& key : layout.keys)
            if (s.keyboard.View().rows[key.row][key.column].kind == KeyKind::Submit)
                assert(Tap(s.keyboard, key.x + 2, key.y + 2, width, height, unit, 1.0f, s.typed, inside) ==
                       KeyboardAction::Submit);
    }

    // Drawn: panel, field, every key, shift and delete as shapes, the hint.
    {
        GameKeyboard keyboard;
        keyboard.Show("fr", {"Espace", "Valider"});
        auto view = keyboard.View();
        view.text = "bonjour";
        view.hint = "A  Saisir\nMenu  Valider";
        FakeCanvas canvas;
        PaintGameKeyboard(canvas, view, 1280, 720, 80);
        std::size_t keys = 0;
        for (const auto& row : view.rows)
            keys += row.size();
        assert(canvas.rects == static_cast<int>(keys) + 2 + 4 + 2 + 1);
        assert(canvas.polygons == 3 && canvas.lines == 2 + 6);
        bool field = false, hint = false;
        for (const auto& label : canvas.labels)
        {
            field = field || label == "bonjour|";
            hint = hint || label == "A  Saisir" || label == "Menu  Valider";
            assert(label != "Shift" && label != "Backspace");
        }
        assert(field && hint);
    }

    // Keyboard size: half as large, still at the bottom, centred; taps follow it.
    {
        GameKeyboard keyboard;
        keyboard.Show("en", {});
        const auto full = LayoutGameKeyboard(keyboard.View().rows, 1280, 720, 80);
        const auto half = LayoutGameKeyboard(keyboard.View().rows, 1280, 720, 80, 0.5f);
        assert(std::abs(half.unit - full.unit / 2) < 0.01f);
        assert(half.top > full.top && half.top + half.height <= 720);
        assert(std::abs((half.left + half.width / 2) - 640) < 0.5f);
        std::vector<TypedKey> typed;
        bool inside = true;
        Tap(keyboard, full.left + 2, full.top + 2, 1280, 720, 80, 0.5f, typed, inside);
        assert(!inside);
        // − and + beside the text make it more or less transparent.
        inside = false;
        const auto boxes = LayoutGameKeyboard(keyboard.View().rows, 1280, 720, 80);
        assert(boxes.fade_less.x > boxes.field_left + boxes.field_width);
        assert(boxes.fade_more.x > boxes.fade_less.x + boxes.fade_less.width);
        assert(boxes.fade_more.x + boxes.fade_more.width <= boxes.left + boxes.width);
        assert(Tap(keyboard, boxes.fade_less.x + 2, boxes.fade_less.y + 2, 1280, 720, 80, 1.0f, typed, inside) ==
               KeyboardAction::MoreTransparent);
        assert(inside);
        assert(Tap(keyboard, boxes.fade_more.x + 2, boxes.fade_more.y + 2, 1280, 720, 80, 1.0f, typed, inside) ==
               KeyboardAction::LessTransparent);
        assert(typed.empty());
        // Opacity: the panel fades fully, the letters stay readable.
        assert(keyboard_paint::Fade(0xff000000u, 0.2f) >> 24 == 51);
        assert(keyboard_paint::Fade(0x80123456u, 1.0f) == 0x80123456u);
    }

    // In-game size: LT and RT alone, when let go; RT + R3 (closing) leaves it.
    {
        Session s;
        s.keyboard.Show("en", {});
        s.Press(0);
        assert(s.keyboard.Update({kLT}, s.now += 16ms, s.typed) == KeyboardAction::None);
        assert(s.keyboard.Update({0}, s.now += 16ms, s.typed) == KeyboardAction::Smaller);
        assert(s.Press(kRT) == KeyboardAction::Larger);
        s.keyboard.Update({kRT}, s.now += 16ms, s.typed);
        s.keyboard.Update({kRT | kOther}, s.now += 16ms, s.typed);
        assert(s.keyboard.Update({0}, s.now += 16ms, s.typed) == KeyboardAction::None);
        // − and + on the left of the text.
        const auto layout = LayoutGameKeyboard(s.keyboard.View().rows, 1280, 720, 80);
        assert(layout.size_more.x + layout.size_more.width < layout.field_left);
        assert(layout.size_less.x >= layout.left);
        bool inside = false;
        assert(Tap(s.keyboard, layout.size_less.x + 2, layout.size_less.y + 2, 1280, 720, 80, 1.0f, s.typed, inside) ==
               KeyboardAction::Smaller);
        assert(Tap(s.keyboard, layout.size_more.x + 2, layout.size_more.y + 2, 1280, 720, 80, 1.0f, s.typed, inside) ==
               KeyboardAction::Larger);
    }

    // Symbols: @#& (or L3) shows two pages, shift turns them; only what the
    // layout types shows.
    {
        Session s;
        // As FR AZERTY in NxNow: all but ¨ ¤ ß ñ á í ó ú ã õ ì ò ÿ.
        const std::string missing = "ñ á í ó ú ã õ ì ò ÿ";
        s.keyboard.Show("fr", {"Espace", "Valider"}, [&missing](const std::string& key) {
            return missing.find(key) == std::string::npos;
        });
        s.Press(0);
        s.Press(kL3);
        auto view = s.keyboard.View();
        assert(view.rows[1][0].label == "@" && view.rows[0][0].label == "1");
        bool backslash = false, quote = false, comma = false;
        for (const auto& row : view.rows)
            for (const auto& key : row)
            {
                backslash = backslash || key.label == "\\";
                quote = quote || key.label == "\"";
                comma = comma || key.label == ",";
            }
        assert(backslash && quote && comma);
        assert(view.rows.back()[1].kind == KeyKind::Symbols && view.rows.back()[1].label == "ABC");
        // Typing a symbol keeps the page.
        s.keyboard.Update({kUp}, s.now += 16ms, s.typed);
        s.keyboard.Update({0}, s.now += 16ms, s.typed);
        s.Press(kDown);
        s.Press(kA);
        assert(s.Text() == "@" && s.keyboard.View().rows[1][0].label == "@");
        // Second page: € first, the untypeable accents gone (one row left of them).
        s.Press(kY);
        view = s.keyboard.View();
        assert(view.rows[1][0].label == "€");
        assert(view.rows[2][0].label == "ù");
        for (const auto& row : view.rows)
            for (const auto& key : row)
                assert(missing.find(key.label) == std::string::npos || key.label.size() < 2);
        // Back to the letters.
        s.Press(kL3);
        assert(s.keyboard.View().rows[1][0].label == "a");
        // No layout types anything: every key still shows.
        GameKeyboard none;
        none.Show("en", {}, [](const std::string&) { return false; });
        assert(none.View().rows.size() == 5);
    }

    // A key types as soon as a finger lands, the nearest one between two;
    // held 3 s elsewhere on the keyboard, a finger picks it up: it follows
    // the finger and stays whole on the screen.
    {
        Session s;
        s.keyboard.Show("fr", {"Espace", "Valider"});
        const KeyboardArea area {1280, 720, 80, 1.0f};
        const auto before = LayoutGameKeyboard(s.keyboard.View().rows, 1280, 720, 80);
        const auto& a = before.keys[10];
        const auto& z = before.keys[11];
        assert(s.keyboard.View().rows[a.row][a.column].label == "a");
        bool inside = false;
        assert(s.keyboard.TouchDown(1, a.x + a.width / 2, a.y + 2, area, s.now, s.typed, inside) ==
               KeyboardAction::None);
        assert(inside && s.Text() == "a");
        s.keyboard.Hold(s.now + 5s);
        assert(!s.keyboard.Moving() && s.keyboard.View().holding == 0);
        assert(s.keyboard.TouchUp(1, a.x, a.y, area) == KeyboardAction::None && s.Text() == "a");
        // Between a and z, nearer z.
        s.keyboard.TouchDown(1, z.x - 1, z.y + z.height / 2, area, s.now, s.typed, inside);
        s.keyboard.TouchUp(1, z.x - 1, z.y + z.height / 2, area);
        assert(s.Text() == "az");
        s.typed.clear();
        // On the line of text: held past 0.6 s, the bar fills; let go before 3 s, nothing.
        const float x = before.field_left + before.field_width / 2, y = before.field_top + before.field_height / 2;
        s.keyboard.TouchDown(1, x, y, area, s.now, s.typed, inside);
        assert(inside && s.typed.empty());
        s.keyboard.Hold(s.now + 300ms);
        assert(s.keyboard.View().holding == 0);
        s.keyboard.Hold(s.now + 1800ms);
        const float half = s.keyboard.View().holding;
        assert(half > 0.45f && half < 0.55f && !s.keyboard.Moving());
        assert(s.keyboard.TouchUp(1, x, y, area) == KeyboardAction::None && s.keyboard.View().holding == 0);
        // Slid away: nothing.
        s.keyboard.TouchDown(1, x, y, area, s.now, s.typed, inside);
        s.keyboard.TouchMove(1, x + 60, y, area);
        s.keyboard.Hold(s.now + 3500ms);
        assert(!s.keyboard.Moving() && s.keyboard.View().holding == 0);
        s.keyboard.TouchUp(1, x + 60, y, area);
        // Held 3 s on the hint, under the keys: up by 200, left by 100.
        const float hx = before.left + before.width / 2, hy = before.hint_y;
        s.keyboard.TouchDown(1, hx, hy, area, s.now, s.typed, inside);
        s.keyboard.TouchDown(2, x, y, area, s.now + 100ms, s.typed, inside);
        s.keyboard.Hold(s.now + 2900ms);
        assert(!s.keyboard.Moving());
        s.keyboard.Hold(s.now + 3s);
        assert(s.keyboard.Moving() && s.keyboard.View().moving && s.keyboard.View().holding == 0);
        s.keyboard.TouchMove(1, hx - 100, hy - 200, area);
        auto moved = LayoutGameKeyboard(s.keyboard.View().rows, 1280, 720, 80, 1.0f, s.keyboard.Place());
        assert(std::abs(moved.left - (before.left - 100)) < 0.5f && std::abs(moved.top - (before.top - 200)) < 0.5f);
        // Too far: stopped at the edge.
        s.keyboard.TouchMove(1, hx - 2000, hy - 2000, area);
        moved = LayoutGameKeyboard(s.keyboard.View().rows, 1280, 720, 80, 1.0f, s.keyboard.Place());
        assert(moved.left > 0 && moved.left < 20 && moved.top > 0 && moved.top < 20);
        assert(s.keyboard.Place().x == 0 && s.keyboard.Place().y == 0);
        assert(s.keyboard.TouchUp(1, hx - 2000, hy - 2000, area) == KeyboardAction::Moved);
        // One finger moves it: the other one does not take over.
        s.keyboard.Hold(s.now + 10s);
        assert(!s.keyboard.Moving() && s.keyboard.TouchUp(2, x, y, area) == KeyboardAction::None);
        assert(s.typed.empty());
        // The keys follow it; the place stays when it opens again.
        Tap(s.keyboard, moved.keys[0].x + 2, moved.keys[0].y + 2, 1280, 720, 80, 1.0f, s.typed, inside);
        assert(inside && s.Text() == "1");
        s.keyboard.Close();
        s.keyboard.Show("fr", {"Espace", "Valider"});
        assert(s.keyboard.Place().x == 0 && !s.keyboard.View().moving);
        // Drawn with a purple frame while held.
        s.keyboard.TouchDown(1, moved.left + 2, moved.top + 2, area, s.now, s.typed, inside);
        s.keyboard.Hold(s.now + 3s);
        auto view = s.keyboard.View();
        struct Frame : FakeCanvas
        {
            std::uint32_t first_stroke = 0;
            void RoundRect(float, float, float, float, float, std::uint32_t, std::uint32_t stroke, float)
            {
                if (rects++ == 0)
                    first_stroke = stroke;
            }
        } canvas;
        PaintGameKeyboard(canvas, view, 1280, 720, 80);
        assert(canvas.first_stroke == keyboard_paint::kFocus);
        s.keyboard.TouchCancel(1);
        assert(!s.keyboard.Moving());
        // A saved place outside 0–1 comes back on the screen.
        s.keyboard.SetPlace({3.0f, -1.0f});
        assert(s.keyboard.Place().x == 1 && s.keyboard.Place().y == 0);
    }

    assert((SplitCharacters("aé€") == std::vector<std::string> {"a", "é", "€"}));
    return 0;
}
