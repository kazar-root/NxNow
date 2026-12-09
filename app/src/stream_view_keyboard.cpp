// The purple keyboard (input/game_keyboard) during a stream, on every
// device: the controller's buttons and a finger's taps type, typed keys go
// through the usual keyboard path, and it is drawn over the game. Its size,
// opacity and place are settings, also changed in the game.

#include "StreamView.hpp"
#include "localized_keyboard_policy.hpp"
#include "localization.hpp"
#include "nanovg_canvas.hpp"
#include "stream_settings.hpp"

#if defined(NXNOW_MOBILE)
#include "controller_layout.hpp"
#include "platform/mobile_platform.hpp"
#endif

#include <algorithm>
#include <cmath>

namespace
{
// The last UTF-8 character of a text, removed.
void DropLastCharacter(std::string& text)
{
    std::size_t cut = text.size();
    while (cut > 0 && (static_cast<unsigned char>(text[cut - 1]) & 0xC0) == 0x80)
        --cut;
    if (cut > 0)
        --cut;
    std::fill(text.begin() + static_cast<std::ptrdiff_t>(cut), text.end(), '\0');
    text.resize(cut);
}

// The letters of the purple keyboard, as the game's keyboard layout types them.
const char* KeyboardLetters(nxnow::input::KeyboardLayout layout)
{
    using nxnow::input::KeyboardLayout;
    switch (layout)
    {
    case KeyboardLayout::French:
    case KeyboardLayout::FrenchCanadian:
        return "fr";
    case KeyboardLayout::German:
        return "de";
    case KeyboardLayout::Spanish:
    case KeyboardLayout::LatinSpanish:
        return "es";
    case KeyboardLayout::Italian:
        return "it";
    case KeyboardLayout::Portuguese:
        return "pt";
    case KeyboardLayout::Russian:
        return "ru";
    default:
        return "en";
    }
}
} // namespace

void StreamView::LoadGameKeyboardLook(const nxnow::StreamSettings& settings)
{
    game_keyboard_scale_ = static_cast<float>(settings.virtual_keyboard_size) / 100.0f;
    game_keyboard_opacity_ = static_cast<float>(settings.virtual_keyboard_opacity) / 100.0f;
    game_keyboard_.SetPlace({static_cast<float>(settings.virtual_keyboard_x) / 100.0f,
                             static_cast<float>(settings.virtual_keyboard_y) / 100.0f});
}

void StreamView::ShowGameKeyboard()
{
    nxnow::keyboard::KeyLabels labels;
    labels.space = nxnow::Tr("Space");
    labels.submit = nxnow::Tr("Send");
    // Only what the game's keyboard layout can type shows.
    const auto layout = keyboard_layout_;
    game_keyboard_.Show(KeyboardLetters(keyboard_layout_), std::move(labels),
                        [layout](const std::string& key) { return nxnow::input::IsLayoutTextSupported(key, layout); });
    keyboard_fingers_.clear();
    keyboard_touches_.clear();
}

nxnow::keyboard::KeyboardArea StreamView::GameKeyboardArea() const
{
#if defined(NXNOW_MOBILE)
    // A key is at most 76 points wide, as in LunaONE.
    const float max_unit = 76.0f * nxnow::mobile::ReadScreenInsets().units_per_point;
#else
    // The Switch's 1280 × 720: at most 64 wide, as large as the height allows.
    const float max_unit = 64.0f;
#endif
    return {keyboard_view_[2], keyboard_view_[3], max_unit, game_keyboard_scale_};
}

void StreamView::UpdateGameKeyboard(const brls::ControllerState& state, std::chrono::steady_clock::time_point now)
{
    if (!game_keyboard_.Open())
        return;
    using namespace nxnow::keyboard;
    Pad pad;
#if defined(NXNOW_MOBILE)
    // A, B, X and Y as the game gets them (Swap A/B and X/Y included).
    const std::uint16_t face = nxnow::MapFaceButtons(controller_layout_, state.buttons[brls::BUTTON_A],
        state.buttons[brls::BUTTON_B], state.buttons[brls::BUTTON_X], state.buttons[brls::BUTTON_Y]);
    if (face & nxnow::kXboxButtonA) pad.buttons |= kA;
    if (face & nxnow::kXboxButtonB) pad.buttons |= kB;
    if (face & nxnow::kXboxButtonX) pad.buttons |= kX;
    if (face & nxnow::kXboxButtonY) pad.buttons |= kY;
#else
    // The letters printed on the Switch's buttons, whatever the game's mapping.
    if (state.buttons[brls::BUTTON_A]) pad.buttons |= kA;
    if (state.buttons[brls::BUTTON_B]) pad.buttons |= kB;
    if (state.buttons[brls::BUTTON_X]) pad.buttons |= kX;
    if (state.buttons[brls::BUTTON_Y]) pad.buttons |= kY;
#endif
    if (state.buttons[brls::BUTTON_UP]) pad.buttons |= kUp;
    if (state.buttons[brls::BUTTON_DOWN]) pad.buttons |= kDown;
    if (state.buttons[brls::BUTTON_LEFT]) pad.buttons |= kLeft;
    if (state.buttons[brls::BUTTON_RIGHT]) pad.buttons |= kRight;
    if (state.buttons[brls::BUTTON_START]) pad.buttons |= kMenu;
    if (state.buttons[brls::BUTTON_BACK]) pad.buttons |= kView;
    if (state.buttons[brls::BUTTON_LB]) pad.buttons |= kLB;
    if (state.buttons[brls::BUTTON_RB]) pad.buttons |= kRB;
    if (state.buttons[brls::BUTTON_LT]) pad.buttons |= kLT;
    if (state.buttons[brls::BUTTON_RT]) pad.buttons |= kRT;
    if (state.buttons[brls::BUTTON_LSB]) pad.buttons |= kL3;
    for (const auto button : {brls::BUTTON_RSB, brls::BUTTON_GUIDE})
        if (state.buttons[button])
            pad.buttons |= kOther;
    // Borealis's sticks grow downwards, as the keyboard's.
    pad.left_x = state.axes[brls::LEFT_X];
    pad.left_y = state.axes[brls::LEFT_Y];
    std::vector<TypedKey> typed;
    const auto action = game_keyboard_.Update(pad, now, typed);
    ApplyGameKeyboard(action, typed);
}

#if !defined(NXNOW_MOBILE)
void StreamView::UpdateGameKeyboardTouches(std::chrono::steady_clock::time_point now)
{
    // The touchscreen in handheld mode, read every frame: a finger that lands
    // on the keyboard is the keyboard's until it lifts.
    std::vector<brls::RawTouchState> touches;
    brls::Application::getPlatform()->getInputManager()->updateTouchStates(&touches);
    std::set<int> down;
    for (const auto& touch : touches)
    {
        if (!touch.pressed)
            continue;
        down.insert(touch.fingerId);
        const float x = touch.position.x - keyboard_view_[0], y = touch.position.y - keyboard_view_[1];
        const auto id = static_cast<std::uint64_t>(touch.fingerId);
        if (keyboard_fingers_.count(touch.fingerId) != 0)
        {
            keyboard_touches_[touch.fingerId] = {x, y};
            game_keyboard_.TouchMove(id, x, y, GameKeyboardArea());
            continue;
        }
        if (keyboard_touches_.count(touch.fingerId) != 0)
            continue; // Landed beside the keyboard: not its touch.
        keyboard_touches_[touch.fingerId] = {x, y};
        std::vector<nxnow::keyboard::TypedKey> typed;
        bool inside = false;
        const auto action = game_keyboard_.TouchDown(id, x, y, GameKeyboardArea(), now, typed, inside);
        if (!inside)
            continue;
        keyboard_fingers_.insert(touch.fingerId);
        ApplyGameKeyboard(action, typed);
        if (!keyboard_visible_)
            return;
    }
    // Lifted where they were last.
    for (auto it = keyboard_touches_.begin(); it != keyboard_touches_.end();)
    {
        if (down.count(it->first) != 0)
        {
            ++it;
            continue;
        }
        if (keyboard_fingers_.erase(it->first) != 0)
        {
            std::vector<nxnow::keyboard::TypedKey> none;
            ApplyGameKeyboard(game_keyboard_.TouchUp(static_cast<std::uint64_t>(it->first), it->second[0],
                                                     it->second[1], GameKeyboardArea()),
                              none);
        }
        it = keyboard_touches_.erase(it);
    }
    game_keyboard_.Hold(now);
}
#endif

void StreamView::ApplyGameKeyboard(nxnow::keyboard::KeyboardAction action,
                                   std::vector<nxnow::keyboard::TypedKey>& typed)
{
    for (auto& key : typed)
    {
        if (!keyboard_visible_)
            break;
        if (key.backspace && keyboard_text_.empty())
        {
            // Nothing typed since it opened: erase what the game's field holds.
            SendKeyboardCharacter('\b');
        }
        else
        {
            // The shared edit path types the difference with what was sent.
            std::string updated = keyboard_text_;
            if (key.backspace)
                DropLastCharacter(updated);
            else
                updated += key.text;
            HandleKeyboardText(updated.c_str());
            std::fill(updated.begin(), updated.end(), '\0');
        }
        std::fill(key.text.begin(), key.text.end(), '\0');
    }
    typed.clear();
    using nxnow::keyboard::KeyboardAction;
    if (action == KeyboardAction::Moved)
    {
        game_keyboard_look_changed_ = true;
    }
    else if (action == KeyboardAction::Submit)
    {
        HideInlineKeyboard(true);
    }
    else if (action == KeyboardAction::Close)
    {
        HideInlineKeyboard(false);
    }
    else if (action != KeyboardAction::None)
    {
        // Steps of 10 %, as the settings' choices: opacity 20 to 100 %, size 40 to 100 %.
        const bool size = action == KeyboardAction::Smaller || action == KeyboardAction::Larger;
        const bool more = action == KeyboardAction::Larger || action == KeyboardAction::LessTransparent;
        float& value = size ? game_keyboard_scale_ : game_keyboard_opacity_;
        const int percent = static_cast<int>(std::lround(value * 10)) * 10 + (more ? 10 : -10);
        value = static_cast<float>(std::clamp(percent, size ? 40 : 20, 100)) / 100.0f;
        game_keyboard_look_changed_ = true;
        game_keyboard_size_shown_ = size;
        game_keyboard_look_shown_until_ = std::chrono::steady_clock::now() + std::chrono::milliseconds(1500);
    }
}

void StreamView::SaveGameKeyboardLook()
{
    if (!game_keyboard_look_changed_)
        return;
    game_keyboard_look_changed_ = false;
    auto settings = nxnow::LoadStreamSettings();
    settings.virtual_keyboard_size = static_cast<int>(std::lround(game_keyboard_scale_ * 100));
    settings.virtual_keyboard_opacity = static_cast<int>(std::lround(game_keyboard_opacity_ * 100));
    settings.virtual_keyboard_x = static_cast<int>(std::lround(game_keyboard_.Place().x * 100));
    settings.virtual_keyboard_y = static_cast<int>(std::lround(game_keyboard_.Place().y * 100));
    if (!nxnow::SaveStreamSettings(settings))
        brls::Application::notify(nxnow::Tr("Unable to save the keyboard settings"));
}

void StreamView::DrawGameKeyboard(NVGcontext* vg)
{
    if (!keyboard_visible_ || !game_keyboard_.Open())
        return;
    auto view = game_keyboard_.View();
    view.text = keyboard_text_;
    if (view.moving)
        view.hint = nxnow::Tr("Drag to move the keyboard");
    else if (view.holding > 0)
        view.hint = nxnow::Tr("Keep holding to move the keyboard");
    else if (std::chrono::steady_clock::now() < game_keyboard_look_shown_until_)
        view.hint = game_keyboard_size_shown_
            ? nxnow::Tr("Keyboard size") + "  " + std::to_string(std::lround(game_keyboard_scale_ * 100)) + " %"
            : nxnow::Tr("Keyboard opacity") + "  " + std::to_string(std::lround(game_keyboard_opacity_ * 100)) + " %";
    else
#if defined(NXNOW_MOBILE)
        view.hint = "A  " + nxnow::Tr("Type") + "    B  " + nxnow::Tr("Delete") + "    X  " + nxnow::Tr("Space") +
                    "    Y  " + nxnow::Tr("Shift") + "    L3  @#&\nMenu  " + nxnow::Tr("Send") + "    View  " +
                    nxnow::Tr("Close") + "    LB / RB  " + nxnow::Tr("Opacity") + "    LT / RT  " + nxnow::Tr("Size");
#else
        view.hint = "A  " + nxnow::Tr("Type") + "    B  " + nxnow::Tr("Delete") + "    X  " + nxnow::Tr("Space") +
                    "    Y  " + nxnow::Tr("Shift") + "    L3  @#&\n+  " + nxnow::Tr("Send") + "    -  " +
                    nxnow::Tr("Close") + "    L / R  " + nxnow::Tr("Opacity") + "    ZL / ZR  " + nxnow::Tr("Size");
#endif
    nxnow::ui::NanoVgCanvas canvas(vg, keyboard_view_[0], keyboard_view_[1]);
    nvgSave(vg);
    const auto area = GameKeyboardArea();
    nxnow::keyboard::PaintGameKeyboard(canvas, view, area.width, area.height, area.max_unit, area.scale,
                                       game_keyboard_opacity_);
    nvgRestore(vg);
    std::fill(view.text.begin(), view.text.end(), '\0');
}
