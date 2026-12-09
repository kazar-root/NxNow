// SPDX-License-Identifier: GPL-3.0-only
// From LunaONE (app/src/ui/virtual_keyboard.cpp and game_keyboard.cpp), by
// KazaR-RooT, under its GPL-3.0-only licence. Every version of NxNow includes
// it, and they are distributed under GPL-3.0 (see NOTICE.md).

#include "input/game_keyboard.hpp"

#include <cmath>
#include <initializer_list>
#include <sstream>
#include <utility>

namespace nxnow::keyboard
{
namespace
{
using namespace std::chrono_literals;
using Layout = std::vector<std::vector<std::string>>;

Layout Split(std::initializer_list<const char*> rows)
{
    Layout layout;
    for (const char* row : rows)
    {
        std::istringstream keys(row);
        std::vector<std::string> line;
        for (std::string key; keys >> key;)
            line.push_back(key);
        layout.push_back(std::move(line));
    }
    return layout;
}

struct Letters
{
    Layout lower, upper;
};

// The letter rows of each keyboard, lower case then upper case.
Letters LettersFor(const std::string& letters)
{
    if (letters == "fr")
        return {Split({"a z e r t y u i o p", "q s d f g h j k l m", "w x c v b n é è à ç"}),
                Split({"A Z E R T Y U I O P", "Q S D F G H J K L M", "W X C V B N É È À Ç"})};
    if (letters == "de")
        return {Split({"q w e r t z u i o p ü", "a s d f g h j k l ö ä", "y x c v b n m ß - ."}),
                Split({"Q W E R T Z U I O P Ü", "A S D F G H J K L Ö Ä", "Y X C V B N M ß : !"})};
    if (letters == "es")
        return {Split({"q w e r t y u i o p", "a s d f g h j k l ñ", "z x c v b n m á é í ó ú"}),
                Split({"Q W E R T Y U I O P", "A S D F G H J K L Ñ", "Z X C V B N M Á É Í Ó Ú"})};
    if (letters == "it")
        return {Split({"q w e r t y u i o p", "a s d f g h j k l", "z x c v b n m à è é ì ò ù"}),
                Split({"Q W E R T Y U I O P", "A S D F G H J K L", "Z X C V B N M À È É Ì Ò Ù"})};
    if (letters == "pt")
        return {Split({"q w e r t y u i o p", "a s d f g h j k l ç", "z x c v b n m ã õ á é í ó"}),
                Split({"Q W E R T Y U I O P", "A S D F G H J K L Ç", "Z X C V B N M Ã Õ Á É Í Ó"})};
    if (letters == "ru")
        return {Split({"й ц у к е н г ш щ з х ъ", "ф ы в а п р о л д ж э", "я ч с м и т ь б ю ё"}),
                Split({"Й Ц У К Е Н Г Ш Щ З Х Ъ", "Ф Ы В А П Р О Л Д Ж Э", "Я Ч С М И Т Ь Б Ю Ё"})};
    return {Split({"q w e r t y u i o p", "a s d f g h j k l '", "z x c v b n m - . :"}),
            Split({"Q W E R T Y U I O P", "A S D F G H J K L \"", "Z X C V B N M & ! ?"})};
}

// Two pages of symbols and accents, the second one under shift. What the
// game's layout cannot type is left out (FR AZERTY types all but a few).
Layout SymbolRows(bool second)
{
    if (second)
        return Split({"€ £ ° § µ ² ^ ` ~ |", "ù â ê î ô û ë ï ü ÿ", "ä ö ñ á í ó ú ò ì õ"});
    return Split({"@ # $ % & * - + = /", "( ) [ ] { } < > _ \\", ", . ; : ! ? ' \" ~ |"});
}

// A stick pushed past half way counts as the D-pad.
constexpr float kStickDirection = 0.5f;
constexpr std::uint32_t kDirections = kUp | kDown | kLeft | kRight;

std::uint32_t Buttons(const Pad& pad)
{
    std::uint32_t bits = pad.buttons;
    if (pad.left_y < -kStickDirection)
        bits |= kUp;
    if (pad.left_y > kStickDirection)
        bits |= kDown;
    if (pad.left_x < -kStickDirection)
        bits |= kLeft;
    if (pad.left_x > kStickDirection)
        bits |= kRight;
    return bits;
}

bool Continuation(char byte)
{
    return (static_cast<unsigned char>(byte) & 0xc0) == 0x80;
}
} // namespace

std::vector<std::string> SplitCharacters(const std::string& text)
{
    std::vector<std::string> characters;
    for (const char byte : text)
    {
        if (Continuation(byte) && !characters.empty())
            characters.back() += byte;
        else
            characters.emplace_back(1, byte);
    }
    return characters;
}

VirtualKeyboard::VirtualKeyboard(const std::string& letters, KeyLabels labels, TypeableCheck typeable)
    : labels_(std::move(labels)), typeable_(std::move(typeable))
{
    auto rows = LettersFor(letters);
    lower_ = std::move(rows.lower);
    upper_ = std::move(rows.upper);
    has_latin_ = letters == "ru";
    if (has_latin_)
    {
        auto latin = LettersFor("en");
        latin_lower_ = std::move(latin.lower);
        latin_upper_ = std::move(latin.upper);
    }
    Build();
}

std::vector<std::vector<std::string>> VirtualKeyboard::Typeable(const std::vector<std::vector<std::string>>& rows) const
{
    if (!typeable_)
        return rows;
    std::vector<std::vector<std::string>> kept;
    for (const auto& row : rows)
    {
        std::vector<std::string> line;
        for (const auto& key : row)
            if (typeable_(key))
                line.push_back(key);
        if (!line.empty())
            kept.push_back(std::move(line));
    }
    // A layout that types none of them (IME languages): show them anyway.
    return kept.empty() ? rows : kept;
}

void VirtualKeyboard::Build()
{
    rows_.clear();
    std::vector<std::vector<std::string>> characters;
    // Digits on top; under shift, the letters' page has punctuation there.
    if (!symbols_ && shifted_)
        characters = Split({"& ' - : . ! ? + ( )"});
    else
        characters = Split({"1 2 3 4 5 6 7 8 9 0"});
    const auto& letters = symbols_ ? SymbolRows(shifted_)
                                   : latin_ ? (shifted_ ? latin_upper_ : latin_lower_) : (shifted_ ? upper_ : lower_);
    characters.insert(characters.end(), letters.begin(), letters.end());
    for (const auto& line : Typeable(characters))
    {
        std::vector<VirtualKey> keys;
        for (const auto& key : line)
            keys.push_back({key});
        rows_.push_back(std::move(keys));
    }
    std::vector<VirtualKey> actions {{"Shift", KeyKind::Shift, 2}};
    actions.push_back({symbols_ ? (latin_ || !has_latin_ ? "ABC" : "АБВ") : "@#&", KeyKind::Symbols, 2});
    if (has_latin_ && !symbols_)
        actions.push_back({latin_ ? "АБВ" : "ABC", KeyKind::Layout, 2});
    actions.push_back({labels_.space, KeyKind::Space, has_latin_ && !symbols_ ? 3 : 4});
    actions.push_back({"Backspace", KeyKind::Backspace, 2});
    actions.push_back({labels_.submit, KeyKind::Submit, 2});
    rows_.push_back(std::move(actions));
    row_ = std::min(row_, rows_.size() - 1);
    column_ = std::min(column_, rows_[row_].size() - 1);
}

// Horizontal centre of a key, with every row centred on the widest one.
double VirtualKeyboard::Centre(std::size_t row, std::size_t column) const
{
    const auto width = [&](std::size_t index) {
        int total = 0;
        for (const auto& key : rows_[index])
            total += key.span;
        return total;
    };
    int widest = 0;
    for (std::size_t i = 0; i < rows_.size(); ++i)
        widest = std::max(widest, width(i));
    double position = (widest - width(row)) / 2.0;
    for (std::size_t i = 0; i < column; ++i)
        position += rows_[row][i].span;
    return position + rows_[row][column].span / 2.0;
}

void VirtualKeyboard::Move(int dx, int dy)
{
    if (dx != 0)
    {
        const auto count = static_cast<long>(rows_[row_].size());
        column_ = static_cast<std::size_t>(((static_cast<long>(column_) + dx) % count + count) % count);
    }
    if (dy != 0)
    {
        const auto target = static_cast<long>(row_) + dy;
        if (target < 0 || target >= static_cast<long>(rows_.size()))
            return;
        const double centre = Centre(row_, column_);
        row_ = static_cast<std::size_t>(target);
        std::size_t best = 0;
        for (std::size_t i = 1; i < rows_[row_].size(); ++i)
            if (std::abs(Centre(row_, i) - centre) < std::abs(Centre(row_, best) - centre))
                best = i;
        column_ = best;
    }
}

void VirtualKeyboard::Focus(std::size_t row, std::size_t column)
{
    if (row < rows_.size() && column < rows_[row].size())
    {
        row_ = row;
        column_ = column;
    }
}

void VirtualKeyboard::ToggleShift()
{
    shifted_ = !shifted_;
    Build();
}

void VirtualKeyboard::ToggleLayout()
{
    latin_ = !latin_;
    Build();
}

void VirtualKeyboard::ToggleSymbols()
{
    symbols_ = !symbols_;
    shifted_ = false;
    Build();
}

void VirtualKeyboard::LetterTyped()
{
    // The digits row keeps its symbols until shift is pressed again; the
    // symbols keep their page.
    if (shifted_ && row_ > 0 && !symbols_)
    {
        shifted_ = false;
        Build();
    }
}

namespace
{
// The space kept between the keyboard and the edges of the view.
float Edge(float unit, float height)
{
    return std::min(unit * 0.4f, height * 0.02f);
}

// The place of a keyboard laid out as `layout` with its corner at (left, top).
KeyboardPlace PlaceAt(const GameKeyboardLayout& layout, float width, float height, float left, float top)
{
    const float edge = Edge(layout.unit, height);
    const float room_x = width - layout.width - 2 * edge, room_y = height - layout.height - 2 * edge;
    KeyboardPlace place;
    place.x = room_x > 0 ? std::clamp((left - edge) / room_x, 0.0f, 1.0f) : 0.5f;
    place.y = room_y > 0 ? std::clamp((top - edge) / room_y, 0.0f, 1.0f) : 1.0f;
    return place;
}
} // namespace

GameKeyboardLayout LayoutGameKeyboard(const std::vector<std::vector<VirtualKey>>& rows, float width, float height,
                                      float max_unit, float scale, KeyboardPlace place)
{
    GameKeyboardLayout layout;
    if (rows.empty() || width <= 0 || height <= 0)
        return layout;
    int widest = 0;
    for (const auto& row : rows)
    {
        int units = 0;
        for (const auto& key : row)
            units += key.span;
        widest = std::max(widest, units);
    }
    // In key units: a margin, the typed text, the rows of keys, the hint (two lines).
    const float key_height = 0.86f, gap = 0.12f, field = 0.8f, hint = 0.85f, margin = 0.3f;
    const float units_high = margin + field + gap * 2 + rows.size() * (key_height + gap) + hint + margin;
    const float units_wide = widest + 2 * margin;
    // At most 62 % of the height, so the game still shows above it.
    const float unit = std::min({width * 0.96f / units_wide, height * 0.62f / units_high, max_unit}) *
                       std::clamp(scale, 0.4f, 1.0f);
    layout.unit = unit;
    layout.width = units_wide * unit;
    layout.height = units_high * unit;
    // Anywhere on the screen, whole: at the bottom, centred, until moved.
    const float edge = Edge(unit, height);
    const float room_x = width - layout.width - 2 * edge, room_y = height - layout.height - 2 * edge;
    layout.left = room_x > 0 ? edge + room_x * std::clamp(place.x, 0.0f, 1.0f) : (width - layout.width) / 2;
    layout.top = room_y > 0 ? edge + room_y * std::clamp(place.y, 0.0f, 1.0f) : height - layout.height - edge;
    layout.field_top = layout.top + margin * unit;
    layout.field_height = field * unit;
    // − , the size icon and + ; the line of text ; − , the opacity icon and +.
    const float button = 0.9f * unit, icon = 0.7f * unit, space = gap * unit;
    layout.size_less = {layout.left + margin * unit, layout.field_top, button, layout.field_height};
    layout.size_icon_x = layout.size_less.x + button + space + icon / 2;
    layout.size_more = {layout.size_less.x + button + 2 * space + icon, layout.field_top, button, layout.field_height};
    layout.fade_more = {layout.left + layout.width - margin * unit - button, layout.field_top, button,
                        layout.field_height};
    layout.fade_icon_x = layout.fade_more.x - space - icon / 2;
    layout.fade_less = {layout.fade_more.x - 2 * space - icon - button, layout.field_top, button, layout.field_height};
    layout.field_left = layout.size_more.x + button + space;
    layout.field_width = layout.fade_less.x - space - layout.field_left;
    float y = layout.field_top + (field + gap * 2) * unit;
    for (std::size_t r = 0; r < rows.size(); ++r)
    {
        int units = 0;
        for (const auto& key : rows[r])
            units += key.span;
        float x = layout.left + (layout.width - units * unit) / 2;
        for (std::size_t c = 0; c < rows[r].size(); ++c)
        {
            const float span = static_cast<float>(rows[r][c].span);
            layout.keys.push_back({x + gap * unit / 2, y, span * unit - gap * unit, key_height * unit, r, c});
            x += span * unit;
        }
        y += (key_height + gap) * unit;
    }
    layout.hint_y = y + hint * unit / 2;
    return layout;
}

void GameKeyboard::Show(const std::string& letters, KeyLabels labels, TypeableCheck typeable)
{
    keys_ = std::make_unique<VirtualKeyboard>(letters, std::move(labels), std::move(typeable));
    // The buttons that opened it wait to be let go.
    latched_ = true;
    repeat_bit_ = 0;
    trigger_armed_ = 0;
    touches_.clear();
    holding_ = 0;
}

// The focused key: characters, space and delete go to the game; shift and
// the alphabet change the keyboard; OK sends the text.
KeyboardAction GameKeyboard::Press(std::vector<TypedKey>& typed)
{
    const VirtualKey key = keys_->Focused();
    switch (key.kind)
    {
    case KeyKind::Character:
        typed.push_back({false, key.label});
        keys_->LetterTyped();
        return KeyboardAction::None;
    case KeyKind::Space:
        typed.push_back({false, " "});
        return KeyboardAction::None;
    case KeyKind::Backspace:
        typed.push_back({true, {}});
        return KeyboardAction::None;
    case KeyKind::Submit:
        return KeyboardAction::Submit;
    case KeyKind::Shift:
        keys_->ToggleShift();
        return KeyboardAction::None;
    case KeyKind::Layout:
        keys_->ToggleLayout();
        return KeyboardAction::None;
    case KeyKind::Symbols:
        keys_->ToggleSymbols();
        return KeyboardAction::None;
    }
    return KeyboardAction::None;
}

KeyboardAction GameKeyboard::Update(const Pad& pad, Clock::time_point now, std::vector<TypedKey>& typed)
{
    if (!keys_)
        return KeyboardAction::None;
    const std::uint32_t buttons = Buttons(pad);
    if (latched_)
    {
        previous_ = buttons;
        if (buttons != 0)
            return KeyboardAction::None;
        latched_ = false;
    }
    const std::uint32_t pressed = buttons & ~previous_;
    const std::uint32_t released = previous_ & ~buttons;
    previous_ = buttons;

    // LT and RT resize when let go, if pressed alone and nothing joined
    // them: RT + R3, which closes the keyboard, leaves its size alone.
    constexpr std::uint32_t kTriggers = kLT | kRT;
    if (pressed & ~kTriggers)
        trigger_armed_ = 0;
    if (pressed & kTriggers)
        trigger_armed_ = (buttons == (pressed & kTriggers) && (pressed & kTriggers) != kTriggers) ? pressed : 0;
    if (released & trigger_armed_)
    {
        const bool smaller = (released & trigger_armed_) == kLT;
        trigger_armed_ = 0;
        return smaller ? KeyboardAction::Smaller : KeyboardAction::Larger;
    }

    const std::pair<std::uint32_t, std::pair<int, int>> moves[] = {
        {kUp, {0, -1}}, {kDown, {0, 1}}, {kLeft, {-1, 0}}, {kRight, {1, 0}}};
    for (const auto& [bit, step] : moves)
    {
        if (pressed & bit)
        {
            repeat_bit_ = bit;
            repeat_at_ = now + 420ms;
        }
        else if ((buttons & bit) && repeat_bit_ == bit && now >= repeat_at_)
        {
            repeat_at_ = now + 110ms;
        }
        else
        {
            continue;
        }
        keys_->Move(step.first, step.second);
    }
    if (!(buttons & kDirections))
        repeat_bit_ = 0;

    if (pressed & kA)
        return Press(typed);
    if (pressed & kB)
    {
        typed.push_back({true, {}});
        return KeyboardAction::None;
    }
    if (pressed & kX)
    {
        typed.push_back({false, " "});
        return KeyboardAction::None;
    }
    if (pressed & kY)
    {
        keys_->ToggleShift();
        return KeyboardAction::None;
    }
    if (pressed & kL3)
    {
        keys_->ToggleSymbols();
        return KeyboardAction::None;
    }
    if (pressed & kLB)
        return KeyboardAction::MoreTransparent;
    if (pressed & kRB)
        return KeyboardAction::LessTransparent;
    if (pressed & kMenu)
        return KeyboardAction::Submit;
    if (pressed & kView)
        return KeyboardAction::Close;
    return KeyboardAction::None;
}

GameKeyboardLayout GameKeyboard::Layout(const KeyboardArea& area) const
{
    return LayoutGameKeyboard(keys_->Rows(), area.width, area.height, area.max_unit, area.scale, place_);
}

KeyboardAction GameKeyboard::TouchDown(std::uint64_t finger, float x, float y, const KeyboardArea& area,
                                       Clock::time_point now, std::vector<TypedKey>& typed, bool& inside)
{
    inside = false;
    if (!keys_)
        return KeyboardAction::None;
    const auto layout = Layout(area);
    if (x < layout.left || x > layout.left + layout.width || y < layout.top || y > layout.top + layout.height)
        return KeyboardAction::None;
    inside = true;
    TouchCancel(finger);
    if (layout.size_less.Contains(x, y))
        return KeyboardAction::Smaller;
    if (layout.size_more.Contains(x, y))
        return KeyboardAction::Larger;
    if (layout.fade_less.Contains(x, y))
        return KeyboardAction::MoreTransparent;
    if (layout.fade_more.Contains(x, y))
        return KeyboardAction::LessTransparent;
    // The keys share the gaps between them: a finger there types the nearest.
    const float half_gap = layout.unit * 0.06f;
    const GameKeyboardLayout::Key* nearest = nullptr;
    float nearest_distance = 0;
    for (const auto& key : layout.keys)
    {
        if (x < key.x - half_gap || x > key.x + key.width + half_gap || y < key.y - half_gap ||
            y > key.y + key.height + half_gap)
            continue;
        const float distance = std::hypot(x - (key.x + key.width / 2), y - (key.y + key.height / 2));
        if (!nearest || distance < nearest_distance)
        {
            nearest = &key;
            nearest_distance = distance;
        }
    }
    if (nearest)
    {
        keys_->Focus(nearest->row, nearest->column);
        return Press(typed);
    }
    // Elsewhere: held still, it picks the keyboard up.
    Touch touch;
    touch.finger = finger;
    touch.x = x;
    touch.y = y;
    touch.left = layout.left;
    touch.top = layout.top;
    // Half a full-size key, whatever the keyboard's size.
    touch.slop = 0.5f * layout.unit / std::clamp(area.scale, 0.4f, 1.0f);
    touch.down_at = now;
    touches_.push_back(touch);
    return KeyboardAction::None;
}

void GameKeyboard::TouchMove(std::uint64_t finger, float x, float y, const KeyboardArea& area)
{
    for (auto& touch : touches_)
    {
        if (touch.finger != finger)
            continue;
        if (touch.moving && keys_)
            place_ = PlaceAt(Layout(area), area.width, area.height, touch.left + x - touch.x, touch.top + y - touch.y);
        else if (std::hypot(x - touch.x, y - touch.y) > touch.slop)
            touch.slid = true;
        return;
    }
}

KeyboardAction GameKeyboard::TouchUp(std::uint64_t finger, float x, float y, const KeyboardArea& area)
{
    TouchMove(finger, x, y, area);
    const auto it = std::find_if(touches_.begin(), touches_.end(),
                                 [finger](const Touch& touch) { return touch.finger == finger; });
    if (it == touches_.end())
        return KeyboardAction::None;
    const bool moved = it->moving;
    touches_.erase(it);
    if (touches_.empty())
        holding_ = 0;
    return moved && keys_ ? KeyboardAction::Moved : KeyboardAction::None;
}

void GameKeyboard::TouchCancel(std::uint64_t finger)
{
    touches_.erase(std::remove_if(touches_.begin(), touches_.end(),
                                  [finger](const Touch& touch) { return touch.finger == finger; }),
                   touches_.end());
    if (touches_.empty())
        holding_ = 0;
}

void GameKeyboard::Hold(Clock::time_point now)
{
    holding_ = 0;
    if (Moving())
        return;
    for (auto& touch : touches_)
    {
        if (touch.slid || now - touch.down_at < kHoldShown)
            continue;
        if (now - touch.down_at < kHoldToMove)
        {
            const std::chrono::duration<float> held = now - touch.down_at - kHoldShown, needed = kHoldToMove - kHoldShown;
            holding_ = std::max(holding_, std::clamp(held / needed, 0.01f, 1.0f));
            continue;
        }
        touch.moving = true;
        // One finger moves it.
        for (auto& other : touches_)
            if (&other != &touch)
                other.slid = true;
        holding_ = 0;
        return;
    }
}

bool GameKeyboard::Moving() const
{
    return std::any_of(touches_.begin(), touches_.end(), [](const Touch& touch) { return touch.moving; });
}

void GameKeyboard::SetPlace(KeyboardPlace place)
{
    place_.x = std::isfinite(place.x) ? std::clamp(place.x, 0.0f, 1.0f) : 0.5f;
    place_.y = std::isfinite(place.y) ? std::clamp(place.y, 0.0f, 1.0f) : 1.0f;
}

GameKeyboardView GameKeyboard::View() const
{
    GameKeyboardView view;
    if (!keys_)
        return view;
    view.rows = keys_->Rows();
    view.row = keys_->Row();
    view.column = keys_->Column();
    view.shifted = keys_->Shifted();
    view.place = place_;
    view.holding = holding_;
    view.moving = Moving();
    return view;
}
} // namespace nxnow::keyboard
