// SPDX-License-Identifier: GPL-3.0-only
// From LunaONE (app/desktop/touch_pad.hpp), by KazaR-RooT, under its
// GPL-3.0-only licence. Only the iPhone, iPad and Android versions of NxNow
// include it, and they are distributed under GPL-3.0 (see NOTICE.md).
// Draws the on-screen controller of input/touch_gamepad.hpp through a small
// canvas; the stream view provides one on NanoVG.
#pragma once

#include "input/touch_gamepad.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

namespace nxnow::touch
{
// What a player draws with. Colours are 0xAARRGGBB; a part whose alpha is 0
// is left out.
class TouchCanvas
{
  public:
    virtual ~TouchCanvas() = default;
    virtual void Circle(float x, float y, float radius, std::uint32_t fill, std::uint32_t stroke, float line) = 0;
    virtual void RoundRect(float left, float top, float width, float height, float radius, std::uint32_t fill,
                           std::uint32_t stroke, float line) = 0;
    // Corners as x, y pairs.
    virtual void Polygon(const std::vector<float>& points, std::uint32_t fill, std::uint32_t stroke, float line) = 0;
    virtual void Line(float x1, float y1, float x2, float y2, std::uint32_t color, float line) = 0;
    // Bold text, `size` pixels high.
    virtual float TextWidth(const std::string& text, float size) = 0;
    // Centred on (x, y).
    virtual void Text(const std::string& text, float x, float y, float size, std::uint32_t color) = 0;
};

namespace touch_detail
{
inline std::uint32_t Alpha(float alpha)
{
    return static_cast<std::uint32_t>(std::lround(std::clamp(alpha, 0.0f, 1.0f) * 255)) << 24;
}
inline std::uint32_t White(float alpha) { return Alpha(alpha) | 0xffffffu; }
inline std::uint32_t Black(float alpha) { return Alpha(alpha); }
// The editor: the part being moved, its Done button, and its own buttons.
constexpr std::uint32_t kSelection = 0xff4cc2ffu, kPrimary = 0xf26b4df2u, kToolFill = 0xb8000000u;

// A label in a font proportional to its button, smaller if it would not fit.
inline float FitSize(TouchCanvas& canvas, const std::string& text, float size, float width)
{
    const float needed = canvas.TextWidth(text, size);
    return needed > width && needed > 0 ? std::max(6.0f, size * width / needed) : size;
}

inline void Label(TouchCanvas& canvas, const std::string& text, float x, float y, float size, float width,
                  std::uint32_t color)
{
    if (!text.empty())
        canvas.Text(text, x, y, FitSize(canvas, text, size, width), color);
}
} // namespace touch_detail

// Draws the controller as the iPhone and Android do: dark translucent
// controls with white edges, the D-pad's held arms lit, the stick knobs where
// the thumbs push them, and in the editor its text and buttons.
inline void PaintTouchPad(TouchCanvas& canvas, const std::vector<TouchShape>& shapes, float unit,
                          float opacity, [[maybe_unused]] bool visible, bool editing)
{
    using namespace touch_detail;
    using Kind = TouchShape::Kind;
    using Role = TouchShape::Role;
    const float line = std::max(1.0f, unit * 0.45f);
    // The editor shows the opacity being chosen, but never so faint that the
    // controls cannot be found to move them.
    const float controls = editing ? std::max(opacity, 0.2f) : opacity;
    for (const auto& s : shapes)
    {
        // A part hidden in game shows faintly in the editor.
        const float masked = s.masked ? (s.selected ? 0.55f : 0.3f) : 1.0f;
        // Show/hide and « ABC » have their own opacity, down to 0 %; the
        // editor's own buttons are always fully visible.
        const float alpha = s.role != Role::Control ? 1.0f
                            : s.opacity >= 0        ? static_cast<float>(s.opacity) / 100 * masked
                                                    : controls * masked;
        const bool lit = s.pressed && s.kind != Kind::DPad && s.kind != Kind::Stick;
        const std::uint32_t base = s.role == Role::Primary ? kPrimary : s.role == Role::Tool ? kToolFill : Black(0.55f * alpha);
        const std::uint32_t fill = lit ? White(0.55f * alpha) : base;
        const std::uint32_t edge = s.selected ? kSelection : White(0.85f * alpha);
        const float edge_width = s.selected ? line * 2 : line;
        const std::uint32_t ink = White(alpha);
        switch (s.kind)
        {
        case Kind::Text:
        {
            // The editor's help and values, on a dark band that keeps them legible.
            if (s.label.empty())
                break;
            const float size = FitSize(canvas, s.label, s.h, s.w);
            const float measured = std::min(s.w, canvas.TextWidth(s.label, size));
            const float pad = size * 0.7f, height = size * 1.6f;
            canvas.RoundRect(s.x - measured / 2 - pad, s.y - height / 2, measured + 2 * pad, height, height / 2,
                             kToolFill, 0, 0);
            canvas.Text(s.label, s.x, s.y, size, White(1));
            break;
        }
        case Kind::Pill:
            canvas.RoundRect(s.x - s.w / 2, s.y - s.h / 2, s.w, s.h, s.h / 2, fill, edge, edge_width);
            Label(canvas, s.label, s.x, s.y, s.h * 0.46f, s.w * 0.86f, ink);
            break;
        case Kind::DPad:
        {
            const float a = s.w, b = s.h / 2, x = s.x, y = s.y;
            const std::vector<float> cross {x - b, y - a, x + b, y - a, x + b, y - b, x + a, y - b, x + a, y + b,
                                            x + b, y + b, x + b, y + a, x - b, y + a, x - b, y + b, x - a, y + b,
                                            x - a, y - b, x - b, y - b};
            canvas.Polygon(cross, fill, 0, 0);
            // Arms held light up.
            const std::uint32_t held = White(0.55f * alpha);
            if (s.dpad & kDpadUp) canvas.RoundRect(x - b + line, y - a + line, 2 * (b - line), a - b - line, 0, held, 0, 0);
            if (s.dpad & kDpadDown) canvas.RoundRect(x - b + line, y + b, 2 * (b - line), a - b - line, 0, held, 0, 0);
            if (s.dpad & kDpadLeft) canvas.RoundRect(x - a + line, y - b + line, a - b - line, 2 * (b - line), 0, held, 0, 0);
            if (s.dpad & kDpadRight) canvas.RoundRect(x + b, y - b + line, a - b - line, 2 * (b - line), 0, held, 0, 0);
            canvas.Polygon(cross, 0, edge, edge_width);
            // An arrow on each arm.
            const float reach = (a + b) / 2, size = b * 0.42f;
            const float directions[4][2] = {{0, -1}, {0, 1}, {-1, 0}, {1, 0}};
            for (const auto& direction : directions)
            {
                const float dx = direction[0], dy = direction[1], px = -dy, py = dx;
                const float tip_x = x + dx * reach, tip_y = y + dy * reach;
                canvas.Polygon({tip_x + dx * size, tip_y + dy * size,
                                tip_x - dx * size * 0.7f + px * size * 0.85f, tip_y - dy * size * 0.7f + py * size * 0.85f,
                                tip_x - dx * size * 0.7f - px * size * 0.85f, tip_y - dy * size * 0.7f - py * size * 0.85f},
                               ink, 0, 0);
            }
            break;
        }
        case Kind::Stick:
            canvas.Circle(s.x, s.y, s.w, fill, edge, edge_width);
            canvas.Circle(s.knob_x, s.knob_y, s.h, White((s.pressed ? 0.95f : 0.8f) * alpha), 0, 0);
            break;
        default:
        {
            canvas.Circle(s.x, s.y, s.w, fill, edge, edge_width);
            if (s.kind == Kind::Toggle)
            {
                // A small controller: body, cross on the left, two buttons on the right.
                const float w = s.w * 1.15f, h = s.w * 0.66f;
                canvas.RoundRect(s.x - w / 2, s.y - h / 2, w, h, h / 2, 0, ink, line);
                canvas.Line(s.x - w * 0.32f, s.y, s.x - w * 0.1f, s.y, ink, line);
                canvas.Line(s.x - w * 0.21f, s.y - h * 0.2f, s.x - w * 0.21f, s.y + h * 0.2f, ink, line);
                canvas.Circle(s.x + w * 0.14f, s.y + h * 0.08f, line * 0.7f, ink, 0, 0);
                canvas.Circle(s.x + w * 0.27f, s.y - h * 0.08f, line * 0.7f, ink, 0, 0);
            }
            else if (s.role == Role::Control && s.label == "<")
            {
                // Xbox's View button: two overlapping squares.
                const float side = s.w * 0.5f, shift = s.w * 0.2f, corner = side * 0.2f;
                canvas.RoundRect(s.x - side / 2 - shift / 2, s.y - side / 2 - shift / 2, side, side, corner, 0, ink, line);
                canvas.RoundRect(s.x - side / 2 + shift / 2, s.y - side / 2 + shift / 2, side, side, corner, 0, ink, line);
            }
            else if (s.role == Role::Control && s.label == ">")
            {
                // Xbox's Menu button: three lines.
                const float width = s.w * 0.62f, gap = s.w * 0.22f;
                for (int i = -1; i <= 1; ++i)
                    canvas.Line(s.x - width / 2, s.y + i * gap, s.x + width / 2, s.y + i * gap, ink, line);
            }
            else
            {
                Label(canvas, s.label, s.x, s.y, s.w * 0.64f, s.w * 1.8f, ink);
            }
            break;
        }
        }
    }
}
} // namespace nxnow::touch
