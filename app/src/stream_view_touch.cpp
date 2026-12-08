// iPhone, iPad and Android: the on-screen controller (input/touch_gamepad)
// and the system keyboard during a stream.
#if defined(NXNOW_MOBILE)

#include "StreamView.hpp"
#include "input/touch_pad_paint.hpp"
#include "localization.hpp"
#include "platform/mobile_platform.hpp"
#include "stream_settings.hpp"
#include "ui_theme.hpp"

#include <borealis/platforms/sdl/sdl_platform.hpp>
#include <SDL3/SDL.h>

#include <algorithm>
#include <cmath>

namespace
{
using nxnow::touch::GamepadState;

// Borealis passes the SDL events it does not handle itself (touches, typed
// text) to a protected member of its platform, reached through a subclass.
struct SdlPlatformEvents : brls::SDLPlatform
{
    static brls::Event<SDL_Event*>* Of(brls::Platform* platform)
    {
        return &(static_cast<brls::SDLPlatform*>(platform)->*(&SdlPlatformEvents::otherEvent));
    }
};

// View and Menu held this long on screen add LT and RT: the exit chord
// (− + ZL + ZR on a controller), which takes four fingers otherwise.
constexpr auto kTouchExitHold = std::chrono::milliseconds(1500);

class NanoVgCanvas final : public nxnow::touch::TouchCanvas
{
  public:
    NanoVgCanvas(NVGcontext* vg, float x, float y) : vg_(vg), x_(x), y_(y) {}

    void Circle(float x, float y, float radius, std::uint32_t fill, std::uint32_t stroke, float line) override
    {
        nvgBeginPath(vg_);
        nvgCircle(vg_, x_ + x, y_ + y, radius);
        Finish(fill, stroke, line);
    }

    void RoundRect(float left, float top, float width, float height, float radius, std::uint32_t fill,
                   std::uint32_t stroke, float line) override
    {
        nvgBeginPath(vg_);
        nvgRoundedRect(vg_, x_ + left, y_ + top, width, height,
                       std::clamp(radius, 0.0f, std::min(width, height) / 2));
        Finish(fill, stroke, line);
    }

    void Polygon(const std::vector<float>& points, std::uint32_t fill, std::uint32_t stroke, float line) override
    {
        if (points.size() < 6)
            return;
        nvgBeginPath(vg_);
        nvgMoveTo(vg_, x_ + points[0], y_ + points[1]);
        for (std::size_t i = 2; i + 1 < points.size(); i += 2)
            nvgLineTo(vg_, x_ + points[i], y_ + points[i + 1]);
        nvgClosePath(vg_);
        Finish(fill, stroke, line);
    }

    void Line(float x1, float y1, float x2, float y2, std::uint32_t color, float line) override
    {
        if (!(color >> 24) || line <= 0)
            return;
        nvgBeginPath(vg_);
        nvgMoveTo(vg_, x_ + x1, y_ + y1);
        nvgLineTo(vg_, x_ + x2, y_ + y2);
        nvgLineCap(vg_, NVG_ROUND);
        nvgStrokeColor(vg_, Color(color));
        nvgStrokeWidth(vg_, line);
        nvgStroke(vg_);
    }

    float TextWidth(const std::string& text, float size) override
    {
        nvgFontFaceId(vg_, nxnow::ui::Font(nxnow::ui::FontRole::Medium));
        nvgFontSize(vg_, size);
        return nvgTextBounds(vg_, 0, 0, text.c_str(), nullptr, nullptr);
    }

    void Text(const std::string& text, float x, float y, float size, std::uint32_t color) override
    {
        if (!(color >> 24))
            return;
        nvgFontFaceId(vg_, nxnow::ui::Font(nxnow::ui::FontRole::Medium));
        nvgFontSize(vg_, size);
        nvgTextAlign(vg_, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
        nvgFillColor(vg_, Color(color));
        nvgText(vg_, x_ + x, y_ + y, text.c_str(), nullptr);
    }

  private:
    static NVGcolor Color(std::uint32_t argb)
    {
        return nvgRGBA(static_cast<unsigned char>(argb >> 16), static_cast<unsigned char>(argb >> 8),
                       static_cast<unsigned char>(argb), static_cast<unsigned char>(argb >> 24));
    }

    void Finish(std::uint32_t fill, std::uint32_t stroke, float line)
    {
        if (fill >> 24)
        {
            nvgFillColor(vg_, Color(fill));
            nvgFill(vg_);
        }
        if ((stroke >> 24) && line > 0)
        {
            nvgStrokeColor(vg_, Color(stroke));
            nvgStrokeWidth(vg_, line);
            nvgStroke(vg_);
        }
    }

    NVGcontext* vg_;
    float x_, y_;
};

float Axis(std::int16_t value)
{
    return std::clamp(static_cast<float>(value) / 32767.0f, -1.0f, 1.0f);
}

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
} // namespace

void StreamView::StartTouchControls(const nxnow::StreamSettings& settings)
{
    touch_started_at_ = std::chrono::steady_clock::now();
    // A TV has no touchscreen: the Bluetooth controller plays.
    touch_controls_enabled_ = settings.touch_controls && !nxnow::mobile::IsTelevision();
    virtual_keyboard_enabled_ = settings.virtual_keyboard;
    touch_pad_.SetSize(settings.touch_size);
    touch_pad_.SetOpacity(settings.touch_opacity);
    touch_pad_.SetKeyboardButton(settings.virtual_keyboard && settings.keyboard_button);
    touch_pad_.SetButtonOpacities(settings.touch_toggle_opacity, settings.keyboard_button_opacity);
    touch_pad_.LoadLayout(settings.touch_layout);

    auto* platform = brls::Application::getPlatform();
    mobile_event_subscription_ = SdlPlatformEvents::Of(platform)->subscribe(
        [this](SDL_Event* event) { HandleMobileEvent(event); });
    mobile_key_subscription_ = platform->getInputManager()->getKeyboardKeyStateChanged()->subscribe(
        [this](brls::KeyState key) { HandleMobileKey(key); });
    mobile_events_subscribed_ = true;

    // Without a controller in hand, the game starts in « Mouse »: sign-in
    // pages (EA, Battle.net) and launchers need a pointer first. The
    // Controller, Touch and ABC buttons switch as usual.
    if (touch_controls_enabled_ &&
        platform->getInputManager()->getControllersConnectedCount() == 0)
    {
        SetTouchMouseMode(true);
        touch_mouse_by_default_ = launcher_mouse_.mouse_mode();
    }
}

void StreamView::StopTouchControls()
{
    if (mobile_events_subscribed_)
    {
        auto* platform = brls::Application::getPlatform();
        SdlPlatformEvents::Of(platform)->unsubscribe(mobile_event_subscription_);
        platform->getInputManager()->getKeyboardKeyStateChanged()->unsubscribe(mobile_key_subscription_);
        mobile_events_subscribed_ = false;
    }
    if (keyboard_visible_)
        nxnow::mobile::StopTextInput();
    touch_pad_.Cancel();
    touch_pad_fingers_.clear();
}

void StreamView::HandleMobileEvent(SDL_Event* event)
{
    if (!event)
        return;
    switch (event->type)
    {
    case SDL_EVENT_FINGER_DOWN:
    case SDL_EVENT_FINGER_MOTION:
    case SDL_EVENT_FINGER_UP:
    case SDL_EVENT_FINGER_CANCELED:
    {
        // The same identifier Borealis gives the finger in its touch states.
        const int finger = static_cast<int>(event->tfinger.fingerID);
        float x = 0, y = 0;
        nxnow::mobile::FingerToInterface(event->tfinger.x, event->tfinger.y, x, y);
        x -= touch_origin_x_;
        y -= touch_origin_y_;
        const double now = std::chrono::duration<double>(std::chrono::steady_clock::now() - touch_started_at_).count();
        if (event->type == SDL_EVENT_FINGER_DOWN)
        {
            if (touch_pad_drawn_ && input_focused_ && touch_pad_.Begin(static_cast<std::uint64_t>(finger), x, y, now))
                touch_pad_fingers_.insert(finger);
        }
        else if (TouchOwnsFinger(finger))
        {
            if (event->type == SDL_EVENT_FINGER_MOTION)
            {
                touch_pad_.Move(static_cast<std::uint64_t>(finger), x, y);
            }
            else
            {
                touch_pad_fingers_.erase(finger);
                if (event->type == SDL_EVENT_FINGER_UP)
                    HandleTouchEvent(touch_pad_.End(static_cast<std::uint64_t>(finger), now));
                else
                    touch_pad_.Drop(static_cast<std::uint64_t>(finger));
            }
        }
        break;
    }
    case SDL_EVENT_TEXT_INPUT:
        // Typed text adds to what the keyboard has sent since it opened, so
        // that the shared edit path types only the difference.
        if (keyboard_visible_ && event->text.text && *event->text.text)
        {
            std::string updated = keyboard_text_ + event->text.text;
            HandleKeyboardText(updated.c_str());
            std::fill(updated.begin(), updated.end(), '\0');
        }
        break;
    default:
        break;
    }
}

void StreamView::HandleMobileKey(const brls::KeyState& key)
{
    if (!keyboard_visible_ || !key.pressed)
        return;
    switch (key.key)
    {
    case brls::BRLS_KBD_KEY_BACKSPACE:
        if (keyboard_text_.empty())
        {
            // Nothing typed since it opened: erase what the game's field holds.
            SendKeyboardCharacter('\b');
        }
        else
        {
            std::string shorter = keyboard_text_;
            DropLastCharacter(shorter);
            HandleKeyboardText(shorter.c_str());
            std::fill(shorter.begin(), shorter.end(), '\0');
        }
        break;
    case brls::BRLS_KBD_KEY_ENTER:
    case brls::BRLS_KBD_KEY_KP_ENTER:
        HideInlineKeyboard(true);
        break;
    case brls::BRLS_KBD_KEY_ESCAPE:
        HideInlineKeyboard(false);
        break;
    default:
        break;
    }
}

void StreamView::HandleTouchEvent(nxnow::touch::TouchEvent event)
{
    switch (event)
    {
    case nxnow::touch::TouchEvent::Toggled:
        // For this game only.
        touch_pad_wanted_ = touch_pad_.Visible();
        break;
    case nxnow::touch::TouchEvent::Keyboard:
        if (keyboard_visible_)
            HideInlineKeyboard(false);
        else
            touch_keyboard_requested_ = true;
        break;
    case nxnow::touch::TouchEvent::Mouse:
        // « Mouse »: the left stick moves the pointer, RT and LT click, and
        // a finger on the game clicks where it lands. Again: the controller.
        touch_mouse_by_default_ = false;
        if (!touch_pad_.Visible())
        {
            touch_pad_wanted_ = true;
            touch_pad_.SetVisible(true);
        }
        SetTouchMouseMode(!launcher_mouse_.mouse_mode());
        break;
    case nxnow::touch::TouchEvent::TouchScreen:
        // « Touch » hid or showed the controller: hidden, the whole screen
        // is the game's touchscreen (a finger clicks where it lands).
        touch_pad_wanted_ = touch_pad_.Visible();
        touch_mouse_by_default_ = false;
        SetTouchMouseMode(false);
        launcher_hint_.ModeChanged(std::chrono::steady_clock::now());
        break;
    case nxnow::touch::TouchEvent::EditFinished:
    {
        // Done: its size, opacities and places become the settings', and it
        // shows again unless a controller is in hand.
        auto settings = nxnow::LoadStreamSettings();
        settings.touch_size = touch_pad_.Size();
        settings.touch_opacity = touch_pad_.Opacity();
        settings.touch_toggle_opacity = touch_pad_.ToggleOpacity();
        settings.keyboard_button_opacity = touch_pad_.KeyboardOpacity();
        settings.touch_layout = touch_pad_.SaveLayout();
        if (!nxnow::SaveStreamSettings(settings))
            brls::Application::notify(nxnow::Tr("Unable to save the on-screen controller"));
        touch_pad_wanted_ = true;
        touch_pad_.SetVisible(!touch_controller_in_hand_);
        break;
    }
    default:
        break;
    }
}

void StreamView::SetTouchMouseMode(bool mouse)
{
    if (!launcher_mouse_.available() || mouse == launcher_mouse_.mouse_mode())
        return;
    // As L3 + R3 does on a controller: nothing stays pressed in the game.
    if (mouse)
        launcher_mouse_.UseMouse();
    else
        launcher_mouse_.UseGamepad();
    ReleaseRemoteMouseButton();
    launcher_hint_.ModeChanged(std::chrono::steady_clock::now());
    if (session_)
        session_->record_ui_event(mouse ? "touch mouse enabled" : "touch gamepad enabled");
}

void StreamView::LayoutTouchControls(float x, float y, float width, float height)
{
    touch_origin_x_ = x;
    touch_origin_y_ = y;
    const auto insets = nxnow::mobile::ReadScreenInsets();
    // An iPad's points are larger than an iPhone's: a smaller limit keeps the
    // controls thumb-sized instead of covering the game.
    const float max_unit = (insets.tablet ? 3.3f : 4.2f) * insets.units_per_point;
    const std::array<float, 7> layout {width, height, insets.left, insets.top, insets.right, insets.bottom, max_unit};
    if (layout == touch_layout_)
        return;
    touch_layout_ = layout;
    touch_pad_.Layout(width, height, insets.left, insets.top, insets.right, insets.bottom, max_unit);
}

void StreamView::UpdateTouchControls(std::chrono::steady_clock::time_point now)
{
    touch_pad_.Hold(std::chrono::duration<double>(now - touch_started_at_).count());
    // L3 + R3 switch too: « Mouse » lights up whichever way it was chosen.
    touch_pad_.SetMouseActive(launcher_mouse_.mouse_mode());

    // A controller in hand hides the on-screen one, which comes back when it goes.
    const bool in_hand = brls::Application::getPlatform()->getInputManager()->getControllersConnectedCount() > 0;
    if (in_hand != touch_controller_in_hand_)
    {
        touch_controller_in_hand_ = in_hand;
        if (!touch_pad_.Editing())
            touch_pad_.SetVisible(touch_pad_wanted_ && !in_hand);
        // A controller connected after NxNow chose « Mouse » plays as a
        // controller; L3 + R3 still gives the pointer.
        if (in_hand && touch_mouse_by_default_)
        {
            touch_mouse_by_default_ = false;
            SetTouchMouseMode(false);
        }
    }
    // L3 + R3 is a choice too.
    if (touch_mouse_by_default_ && !launcher_mouse_.mouse_mode())
        touch_mouse_by_default_ = false;

    const auto buttons = touch_pad_.State().buttons;
    if ((buttons & nxnow::touch::kBack) && (buttons & nxnow::touch::kStart))
    {
        if (touch_view_menu_since_.time_since_epoch().count() == 0)
            touch_view_menu_since_ = now;
    }
    else
    {
        touch_view_menu_since_ = {};
    }
}

brls::ControllerState StreamView::TouchControllerState() const
{
    brls::ControllerState state {};
    const GamepadState pad = touch_pad_.State();
    const auto held = [&pad](std::uint16_t bit) { return (pad.buttons & bit) != 0; };
    state.buttons[brls::BUTTON_UP] = held(nxnow::touch::kDpadUp);
    state.buttons[brls::BUTTON_DOWN] = held(nxnow::touch::kDpadDown);
    state.buttons[brls::BUTTON_LEFT] = held(nxnow::touch::kDpadLeft);
    state.buttons[brls::BUTTON_RIGHT] = held(nxnow::touch::kDpadRight);
    state.buttons[brls::BUTTON_START] = held(nxnow::touch::kStart);
    state.buttons[brls::BUTTON_BACK] = held(nxnow::touch::kBack);
    state.buttons[brls::BUTTON_LSB] = held(nxnow::touch::kLeftThumb);
    state.buttons[brls::BUTTON_RSB] = held(nxnow::touch::kRightThumb);
    state.buttons[brls::BUTTON_LB] = held(nxnow::touch::kLeftShoulder);
    state.buttons[brls::BUTTON_RB] = held(nxnow::touch::kRightShoulder);
    state.buttons[brls::BUTTON_LT] = pad.left_trigger > 0x20;
    state.buttons[brls::BUTTON_RT] = pad.right_trigger > 0x20;
    // The buttons on screen carry Xbox's letters and places: undo the face
    // button mapping SendControllerInputs applies to a controller in hand.
    const bool xbox = controller_layout_ == "Xbox";
    state.buttons[xbox ? brls::BUTTON_B : brls::BUTTON_A] = held(nxnow::touch::kA);
    state.buttons[xbox ? brls::BUTTON_A : brls::BUTTON_B] = held(nxnow::touch::kB);
    state.buttons[xbox ? brls::BUTTON_Y : brls::BUTTON_X] = held(nxnow::touch::kX);
    state.buttons[xbox ? brls::BUTTON_X : brls::BUTTON_Y] = held(nxnow::touch::kY);
    if (touch_view_menu_since_.time_since_epoch().count() != 0 &&
        std::chrono::steady_clock::now() - touch_view_menu_since_ >= kTouchExitHold)
    {
        state.buttons[brls::BUTTON_LT] = true;
        state.buttons[brls::BUTTON_RT] = true;
    }
    // Borealis's sticks grow downwards; XInput's upwards.
    state.axes[brls::LEFT_X] = Axis(pad.left_x);
    state.axes[brls::LEFT_Y] = -Axis(pad.left_y);
    state.axes[brls::RIGHT_X] = Axis(pad.right_x);
    state.axes[brls::RIGHT_Y] = -Axis(pad.right_y);
    return state;
}

void StreamView::ReplayShortcutTaps(bool chord, bool held_back, bool game_gets_buttons,
                                    std::chrono::steady_clock::time_point now)
{
    for (std::size_t controller = 0; controller < controller_states_.size(); ++controller)
    {
        auto& delivery = controller_delivery_[controller];
        const bool connected = controller_connected_[controller] && !delivery.pending_disconnect;
        const auto& buttons = controller_states_[controller].buttons;
        const auto taps = shortcut_tap_replay_[controller].Update(
            connected && buttons[brls::BUTTON_BACK], connected && buttons[brls::BUTTON_START], chord, held_back);
        if (!connected || !game_gets_buttons)
            continue;
        // In mouse mode a View tap is Escape (MouseEscapeKey), not View.
        const bool view = taps.view && !launcher_mouse_.mouse_mode();
        if (view)
            delivery.back_pulse.Queue(now);
        if (taps.menu)
            delivery.start_pulse.Queue(now);
        if (view || taps.menu)
        {
            delivery.initialized = false;
            delivery.last_report = {};
            if (session_)
                session_->record_ui_event(std::string("shortcut tap replayed button=") + (view ? "view" : "menu"));
        }
    }
}

void StreamView::MergeControllerState(brls::ControllerState& into, const brls::ControllerState& other)
{
    for (int button = 0; button < brls::_BUTTON_MAX; ++button)
        into.buttons[button] = into.buttons[button] || other.buttons[button];
    // Each stick follows the source pushing it further.
    const auto merge = [&](brls::ControllerAxis x, brls::ControllerAxis y) {
        if (std::hypot(other.axes[x], other.axes[y]) > std::hypot(into.axes[x], into.axes[y]))
        {
            into.axes[x] = other.axes[x];
            into.axes[y] = other.axes[y];
        }
    };
    merge(brls::LEFT_X, brls::LEFT_Y);
    merge(brls::RIGHT_X, brls::RIGHT_Y);
}

void StreamView::DrawTouchControls(NVGcontext* vg)
{
    NanoVgCanvas canvas(vg, touch_origin_x_, touch_origin_y_);
    nvgSave(vg);
    nxnow::touch::PaintTouchPad(canvas, touch_pad_.Shapes(), touch_pad_.Unit(),
                                static_cast<float>(touch_pad_.Opacity()) / 100, touch_pad_.Visible(),
                                touch_pad_.Editing());
    nvgRestore(vg);
}

void StreamView::ReadMobileKeyboard()
{
    // SDL's scancodes are the USB HID usages the Switch's keyboard reports.
    int count = 0;
    const bool* keys = SDL_GetKeyboardState(&count);
    physical_keys_.reset();
    if (!keys)
        return;
    for (int usage = 4; usage < std::min(count, 256); ++usage)
        if (keys[usage])
            physical_keys_.set(static_cast<std::size_t>(usage));
}

#endif
