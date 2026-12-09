// Shapes and text drawn with NanoVG, for the stream view's own drawings: the
// purple keyboard (input/game_keyboard) everywhere, the on-screen controller
// on iPhone, iPad and Android. Colours are 0xAARRGGBB; a part whose alpha is
// 0 is left out. Coordinates are relative to (x, y), the view's corner.
#pragma once

#include "ui_theme.hpp"

#include <borealis.hpp>

#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

namespace nxnow::ui
{
class NanoVgCanvas
{
  public:
    NanoVgCanvas(NVGcontext* vg, float x, float y) : vg_(vg), x_(x), y_(y) {}

    void Circle(float x, float y, float radius, std::uint32_t fill, std::uint32_t stroke, float line)
    {
        nvgBeginPath(vg_);
        nvgCircle(vg_, x_ + x, y_ + y, radius);
        Finish(fill, stroke, line);
    }

    void RoundRect(float left, float top, float width, float height, float radius, std::uint32_t fill,
                   std::uint32_t stroke, float line)
    {
        nvgBeginPath(vg_);
        nvgRoundedRect(vg_, x_ + left, y_ + top, width, height,
                       std::clamp(radius, 0.0f, std::min(width, height) / 2));
        Finish(fill, stroke, line);
    }

    // Corners as x, y pairs.
    void Polygon(const std::vector<float>& points, std::uint32_t fill, std::uint32_t stroke, float line)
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

    void Line(float x1, float y1, float x2, float y2, std::uint32_t color, float line)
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

    float TextWidth(const std::string& text, float size)
    {
        nvgFontFaceId(vg_, Font(FontRole::Medium));
        nvgFontSize(vg_, size);
        return nvgTextBounds(vg_, 0, 0, text.c_str(), nullptr, nullptr);
    }

    // Centred on (x, y).
    void Text(const std::string& text, float x, float y, float size, std::uint32_t color)
    {
        if (!(color >> 24))
            return;
        nvgFontFaceId(vg_, Font(FontRole::Medium));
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
} // namespace nxnow::ui
