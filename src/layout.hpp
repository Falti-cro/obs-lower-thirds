#pragma once

#include <algorithm>
#include <array>
#include <cstdint>

namespace lowerthirds {

// OBS properties store colors as little-endian RGBA bytes in a uint32_t:
// 0xAABBGGRR. These helpers keep presets and runtime decoding consistent.
constexpr uint32_t rgba(uint8_t r, uint8_t g, uint8_t b, uint8_t a = 255)
{
    return uint32_t(r) | (uint32_t(g) << 8) | (uint32_t(b) << 16) |
           (uint32_t(a) << 24);
}
constexpr uint8_t red(uint32_t c) { return uint8_t(c); }
constexpr uint8_t green(uint32_t c) { return uint8_t(c >> 8); }
constexpr uint8_t blue(uint32_t c) { return uint8_t(c >> 16); }
constexpr uint8_t alpha(uint32_t c) { return uint8_t(c >> 24); }

enum class Shape { bar, stacked, floating, sidebar, logo_card, split, capsule };
enum class AccentEdge { left, right, top, bottom, none };
struct Preset {
    const char *name;
    Shape shape;
    AccentEdge edge;
    uint32_t background, accent, headline, subtitle;
    int opacity, padding, radius, accent_thickness, headline_size, subtitle_size;
};

inline constexpr std::array<Preset, 16> presets{{
    {"Newsroom", Shape::bar, AccentEdge::left, rgba(27,38,52,217), rgba(49,168,224), rgba(255,255,255), rgba(224,231,238), 94, 24, 8, 7, 42, 25},
    {"Minimal", Shape::floating, AccentEdge::bottom, rgba(0,0,0,0), rgba(83,199,181), rgba(255,255,255), rgba(225,240,239), 100, 18, 0, 2, 38, 22},
    {"Corporate", Shape::stacked, AccentEdge::bottom, rgba(23,38,56,232), rgba(45,125,210), rgba(255,255,255), rgba(219,231,246), 94, 26, 4, 9, 40, 23},
    {"Cinema", Shape::bar, AccentEdge::top, rgba(11,14,20,232), rgba(201,166,107), rgba(247,241,232), rgba(215,203,185), 95, 30, 0, 3, 44, 24},
    {"Esports", Shape::sidebar, AccentEdge::right, rgba(20,17,34,237), rgba(255,59,129), rgba(255,255,255), rgba(235,219,229), 96, 20, 0, 12, 40, 22},
    {"Glass", Shape::floating, AccentEdge::left, rgba(28,43,58,169), rgba(114,215,232), rgba(244,251,255), rgba(209,230,239), 100, 24, 20, 4, 40, 23},
    {"Neon", Shape::capsule, AccentEdge::bottom, rgba(13,16,32,229), rgba(0,245,212), rgba(255,255,255), rgba(206,255,247), 96, 28, 32, 3, 40, 22},
    {"Luxury", Shape::logo_card, AccentEdge::left, rgba(23,23,25,232), rgba(199,167,108), rgba(246,240,229), rgba(220,210,191), 96, 22, 4, 5, 38, 22},
    {"Ticker", Shape::bar, AccentEdge::bottom, rgba(0,0,0,242), rgba(255,196,0), rgba(255,255,255), rgba(239,231,204), 98, 12, 0, 8, 32, 19},
    {"Editorial", Shape::split, AccentEdge::left, rgba(245,241,233,240), rgba(179,67,46), rgba(31,37,43), rgba(74,78,82), 98, 28, 0, 14, 42, 23},
    {"Broadcast", Shape::stacked, AccentEdge::top, rgba(16,47,70,234), rgba(242,183,5), rgba(255,255,255), rgba(226,233,238), 96, 20, 6, 5, 36, 21},
    {"Clean Slate", Shape::floating, AccentEdge::right, rgba(244,246,248,235), rgba(56,94,114), rgba(22,33,42), rgba(72,84,93), 98, 30, 14, 4, 44, 24},
    {"Studio", Shape::logo_card, AccentEdge::bottom, rgba(32,44,56,232), rgba(88,179,104), rgba(249,252,255), rgba(219,233,222), 96, 26, 10, 4, 42, 24},
    {"Compact", Shape::capsule, AccentEdge::left, rgba(27,32,40,232), rgba(105,167,255), rgba(255,255,255), rgba(216,229,247), 96, 14, 28, 4, 30, 18},
    {"Stacked Color", Shape::stacked, AccentEdge::bottom, rgba(26,29,41,236), rgba(181,23,158), rgba(255,255,255), rgba(240,214,237), 96, 30, 2, 12, 46, 26},
    {"Sidebar Light", Shape::sidebar, AccentEdge::left, rgba(244,246,248,238), rgba(0,127,134), rgba(23,39,44), rgba(68,84,88), 96, 22, 12, 10, 38, 22},
}};

struct Box {
    int width, height, logo_x, logo_size, text_x, text_y, text_width;
};

inline Box layout(int canvas_width, bool fixed, int fixed_width, int padding,
                  int headline_line_height, int subtitle_line_height,
                  bool subtitle, Shape shape, AccentEdge edge, int logo_size,
                  int headline_width, int subtitle_width, int accent_thickness)
{
    const int side_accent = edge == AccentEdge::left || edge == AccentEdge::right
                                ? accent_thickness : 0;
    const int card_slot = shape == Shape::logo_card
                              ? std::max(48, logo_size + (logo_size ? padding / 2 : 0))
                              : 0;
    const int logo_slot = shape == Shape::logo_card ? card_slot
                                                     : (logo_size ? logo_size + padding / 2 : 0);
    const int text_width = std::max(0, std::max(headline_width, subtitle ? subtitle_width : 0));
    const int auto_width = padding * 2 + side_accent + logo_slot + text_width;
    const int max_width = std::max(1, canvas_width);
    const int width = fixed ? std::clamp(fixed_width, std::min(240, max_width), max_width)
                            : std::clamp(auto_width, std::min(180, max_width), max_width);
    const int text_x = padding + (edge == AccentEdge::left ? accent_thickness : 0) + logo_slot;
    const int available = std::max(1, width - text_x - padding -
                                         (edge == AccentEdge::right ? accent_thickness : 0));
    const int line_height = std::max(1, headline_line_height) +
                            (subtitle ? std::max(1, subtitle_line_height) + 4 : 0);
    const int height = std::max(64, padding * 2 + std::max(line_height, logo_size));
    const int logo_x = padding + (edge == AccentEdge::left ? accent_thickness : 0);
    return {width, height, logo_x, logo_size, text_x,
            std::max(padding, (height - line_height) / 2), available};
}

struct Transition {
    float opacity = 1.f;
    float start = 1.f;
    float elapsed = 0.f;
    bool target_visible = true;

    void trigger(bool show) { start = opacity; elapsed = 0.f; target_visible = show; }
    float tick(float dt, float duration_seconds)
    {
        elapsed += std::max(0.f, dt);
        const float t = duration_seconds <= 0.f ? 1.f
                                                : std::clamp(elapsed / duration_seconds, 0.f, 1.f);
        const float target = target_visible ? 1.f : 0.f;
        opacity = start + (target - start) * t;
        return opacity;
    }
    bool complete() const { return target_visible ? opacity >= 1.f : opacity <= 0.f; }
};

// Staged Reveal is driven by the same reversible 0..1 transition as Fade/Slide.
// Each visual stage uses smoothstep so an interrupted transition can be reversed
// from its current progress without restarting or changing the reported bounds.
struct StageMasks {
    float panel_right;
    float content_right;
    float divider_x;
    float divider_alpha;
    float content_shift;
};

inline float smooth_range(float value, float start, float end)
{
    if (end <= start) return value >= end ? 1.f : 0.f;
    const float t = std::clamp((value - start) / (end - start), 0.f, 1.f);
    return t * t * (3.f - 2.f * t);
}

inline StageMasks staged_masks(float progress, float width, float divider_anchor)
{
    const float p = std::clamp(progress, 0.f, 1.f);
    const float w = std::max(1.f, width);
    const float panel = smooth_range(p, 0.f, .72f);
    const float content = smooth_range(p, .36f, .86f);
    // After content has cleared, the divider keeps travelling to the right as
    // the panel contracts. At full reveal it rests at the preset's divider.
    const float sweep = 1.f - smooth_range(p, .08f, .72f);
    const float divider_x = divider_anchor + (w - divider_anchor) * sweep;
    const float divider_alpha = smooth_range(p, 0.f, .12f);
    return {panel, content, std::clamp(divider_x / w, 0.f, 1.f), divider_alpha,
            (1.f - content) * 24.f};
}

enum class StageLayer { panel, logo, text, divider };
inline constexpr std::array<StageLayer, 4> staged_layer_order{
    StageLayer::panel, StageLayer::divider, StageLayer::logo, StageLayer::text};

inline float opacity_from_percent(int percent)
{
    return std::clamp(percent, 0, 100) / 100.f;
}

} // namespace lowerthirds
