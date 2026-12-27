#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <string>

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
    uint32_t background, accent, headline, subtitle, logo_background;
    int opacity, padding, radius, accent_thickness, accent_gap;
    int headline_size, subtitle_size, own_logo_width;
};

struct DesignValues {
    uint32_t background, accent, headline, subtitle, logo_background;
    int opacity, padding, radius, accent_thickness, accent_gap;
    int headline_size, subtitle_size, own_logo_width;
};

constexpr DesignValues preset_values(const Preset &p)
{
    return {p.background, p.accent, p.headline, p.subtitle, p.logo_background,
            p.opacity, p.padding, p.radius, p.accent_thickness, p.accent_gap,
            p.headline_size, p.subtitle_size, p.own_logo_width};
}

inline constexpr std::array<Preset, 16> presets{{
    {"Newsroom", Shape::bar, AccentEdge::none, rgba(27,38,52,217), rgba(49,168,224), rgba(255,255,255), rgba(224,231,238), rgba(20,29,40,220), 94, 24, 8, 7, 12, 42, 25, 96},
    {"Minimal", Shape::floating, AccentEdge::none, rgba(0,0,0,0), rgba(83,199,181), rgba(255,255,255), rgba(225,240,239), rgba(0,0,0,0), 100, 18, 0, 2, 10, 38, 22, 88},
    {"Corporate", Shape::stacked, AccentEdge::none, rgba(23,38,56,232), rgba(45,125,210), rgba(255,255,255), rgba(219,231,246), rgba(16,28,44,240), 94, 26, 4, 9, 14, 40, 23, 96},
    {"Cinema", Shape::bar, AccentEdge::none, rgba(11,14,20,232), rgba(201,166,107), rgba(247,241,232), rgba(215,203,185), rgba(8,10,14,245), 95, 30, 0, 3, 16, 44, 24, 108},
    {"Esports", Shape::sidebar, AccentEdge::none, rgba(20,17,34,237), rgba(255,59,129), rgba(255,255,255), rgba(235,219,229), rgba(32,13,30,245), 96, 20, 0, 12, 12, 40, 22, 92},
    {"Glass", Shape::floating, AccentEdge::none, rgba(28,43,58,169), rgba(114,215,232), rgba(244,251,255), rgba(209,230,239), rgba(40,59,76,160), 88, 24, 20, 4, 13, 40, 23, 96},
    {"Neon", Shape::capsule, AccentEdge::none, rgba(13,16,32,229), rgba(0,245,212), rgba(255,255,255), rgba(206,255,247), rgba(8,25,30,230), 96, 28, 32, 3, 14, 40, 22, 96},
    {"Luxury", Shape::logo_card, AccentEdge::none, rgba(23,23,25,232), rgba(199,167,108), rgba(246,240,229), rgba(220,210,191), rgba(43,37,28,238), 96, 22, 4, 5, 12, 38, 22, 94},
    {"Ticker", Shape::bar, AccentEdge::none, rgba(0,0,0,242), rgba(255,196,0), rgba(255,255,255), rgba(239,231,204), rgba(24,21,10,246), 98, 12, 0, 8, 8, 32, 19, 76},
    {"Editorial", Shape::split, AccentEdge::none, rgba(245,241,233,240), rgba(179,67,46), rgba(31,37,43), rgba(74,78,82), rgba(223,215,202,245), 98, 28, 0, 14, 14, 42, 23, 96},
    {"Broadcast", Shape::stacked, AccentEdge::none, rgba(16,47,70,234), rgba(242,183,5), rgba(255,255,255), rgba(226,233,238), rgba(11,32,48,245), 96, 20, 6, 5, 12, 36, 21, 92},
    {"Clean Slate", Shape::floating, AccentEdge::none, rgba(244,246,248,235), rgba(56,94,114), rgba(22,33,42), rgba(72,84,93), rgba(224,231,235,245), 98, 30, 14, 4, 16, 44, 24, 108},
    {"Studio", Shape::logo_card, AccentEdge::none, rgba(32,44,56,232), rgba(88,179,104), rgba(249,252,255), rgba(219,233,222), rgba(22,37,30,244), 96, 26, 10, 4, 14, 42, 24, 96},
    {"Compact", Shape::capsule, AccentEdge::none, rgba(27,32,40,232), rgba(105,167,255), rgba(255,255,255), rgba(216,229,247), rgba(17,25,39,245), 96, 14, 28, 4, 8, 30, 18, 76},
    {"Stacked Color", Shape::stacked, AccentEdge::none, rgba(26,29,41,236), rgba(181,23,158), rgba(255,255,255), rgba(240,214,237), rgba(37,18,37,245), 96, 30, 2, 12, 16, 46, 26, 108},
    {"Sidebar Light", Shape::sidebar, AccentEdge::none, rgba(244,246,248,238), rgba(0,127,134), rgba(23,39,44), rgba(68,84,88), rgba(224,231,235,245), 96, 22, 12, 10, 12, 38, 22, 92},
}};

// Only a real preset change applies design values; property re-opening does not.
constexpr bool preset_selection_changed(int previously_applied, int selected)
{
    return previously_applied != selected;
}

struct Box {
    int width, height, panel_x, panel_width, logo_x, logo_size, accent_x, text_x, text_y, text_width;
    int customer_width;
};

inline int bounded_padding(int canvas_width, int canvas_height, int padding,
                           int accent_thickness, int accent_gap, bool subtitle)
{
    const int vertical_need = subtitle ? 32 : 12;
    const int vertical = std::max(0, (canvas_height - vertical_need) / 2);
    const int horizontal = std::max(0, (canvas_width - 80 - accent_thickness - accent_gap) / 2);
    return std::clamp(padding, 0, std::min(vertical, horizontal));
}

struct CropBox { uint32_t x, y, width, height; };
inline CropBox crop_box(uint32_t width, uint32_t height, int horizontal_percent,
                        int vertical_percent)
{
    if (!width || !height) return {0, 0, 0, 0};
    const uint32_t x = std::min((width - 1) / 2,
        width * (uint32_t)std::clamp(horizontal_percent, 0, 45) / 100);
    const uint32_t y = std::min((height - 1) / 2,
        height * (uint32_t)std::clamp(vertical_percent, 0, 45) / 100);
    return {x, y, width - 2 * x, height - 2 * y};
}

struct FitRect { float x, y, width, height; };
inline FitRect fit_rect(float source_width, float source_height, float max_width,
                        float max_height, float slot_x, float slot_y)
{
    if (source_width <= 0.f || source_height <= 0.f || max_width <= 0.f || max_height <= 0.f)
        return {slot_x, slot_y, 0.f, 0.f};
    const float scale = std::min(max_width / source_width, max_height / source_height);
    const float width = source_width * scale;
    const float height = source_height * scale;
    return {slot_x + (max_width - width) * .5f,
            slot_y + (max_height - height) * .5f, width, height};
}

struct TextSlot {
    std::string headline;
    std::string subtitle;
    bool stored = false;
};

struct TextSlots {
    std::array<TextSlot, 10> entries{};
    int active = 1;

    void seed_legacy(const std::string &headline, const std::string &subtitle)
    {
        if (!entries[0].stored)
            entries[0] = {headline, subtitle, true};
    }

    void store(int slot, const std::string &headline, const std::string &subtitle)
    {
        const int index = std::clamp(slot, 1, 10) - 1;
        entries[(size_t)index] = {headline, subtitle, true};
    }

    TextSlot select(int slot, const std::string &current_headline,
                    const std::string &current_subtitle)
    {
        store(active, current_headline, current_subtitle);
        active = std::clamp(slot, 1, 10);
        return entries[(size_t)(active - 1)];
    }
};

inline Box layout(int canvas_width, int canvas_height, int padding,
                  int headline_line_height, int subtitle_line_height,
                  bool subtitle, Shape shape, AccentEdge edge, int logo_size,
                  int headline_width, int subtitle_width, int accent_thickness,
                  int accent_gap = 12, int right_slot_width = 0)
{
    (void)edge;
    (void)headline_width;
    (void)subtitle_width;
    const int height = std::max(1, canvas_height);
    const int width = std::max(1, canvas_width);
    const int pad = bounded_padding(width, height, padding, accent_thickness, accent_gap, true);
    const int card_slot = shape == Shape::logo_card && logo_size > 0
                              ? std::max(48, logo_size + (logo_size ? pad / 2 : 0))
                              : 0;
    const int desired_logo_slot = shape == Shape::logo_card ? card_slot
                                                     : (logo_size ? logo_size + pad / 2 : 0);
    const int requested_right = std::max(0, right_slot_width);
    const int minimum_text_width = std::min(80, std::max(1, width - 2 * pad -
                                                          accent_thickness - accent_gap));
    const int slot_space = std::max(0, width - 2 * pad - accent_thickness - accent_gap -
                                      minimum_text_width);
    const int logo_slot = std::min(desired_logo_slot, slot_space);
    const int actual_right_slot = std::min(requested_right, std::max(0, slot_space - logo_slot));
    const int customer_gap = requested_right > 0 ? std::max(8, pad / 2) : 0;
    const int customer_width = std::max(0, actual_right_slot - customer_gap);
    const int actual_logo_size = logo_size > 0 ? std::min(logo_size,
        std::max(0, logo_slot - pad / 2)) : 0;
    const int logo_x = pad;
    const int accent_x = logo_x + logo_slot;
    const int text_x = accent_x + (actual_logo_size > 0 ? accent_thickness + std::max(0, accent_gap) : 0);
    const int available = std::max(1, width - text_x - pad - actual_right_slot);
    const int line_height = std::max(1, headline_line_height) +
                            (subtitle ? std::max(1, subtitle_line_height) + 4 : 0);
    return {width, height, 0, width, logo_x, actual_logo_size, accent_x, text_x,
            std::max(pad, (height - line_height) / 2), available, customer_width};
}

enum class Easing { smooth, ease_in_out, bounce, back };

inline float easing_fraction(Easing easing, float progress)
{
    const float t = std::clamp(progress, 0.f, 1.f);
    switch (easing) {
    case Easing::ease_in_out:
        return .5f * (1.f - std::cos(3.14159265358979323846f * t));
    case Easing::bounce: {
        constexpr float n = 7.5625f, d = 2.75f;
        if (t < 1.f / d) return n * t * t;
        if (t < 2.f / d) { const float x = t - 1.5f / d; return n * x * x + .75f; }
        if (t < 2.5f / d) { const float x = t - 2.25f / d; return n * x * x + .9375f; }
        const float x = t - 2.625f / d;
        return n * x * x + .984375f;
    }
    case Easing::back: {
        constexpr float c = 1.2f;
        const float x = t - 1.f;
        return 1.f + (c + 1.f) * x * x * x + c * x * x;
    }
    case Easing::smooth:
    default:
        return t * t * (3.f - 2.f * t);
    }
}

struct Transition {
    float opacity = 1.f;
    float start = 1.f;
    float elapsed = 0.f;
    float duration = 0.f;
    float motion = 1.f;
    bool target_visible = true;

    void trigger(bool show) { start = motion; elapsed = 0.f; target_visible = show; }
    float tick(float dt, float duration_seconds, Easing easing = Easing::smooth)
    {
        elapsed += std::max(0.f, dt);
        duration = std::max(0.f, duration_seconds);
        const float t = duration_seconds <= 0.f ? 1.f
                                                : std::clamp(elapsed / duration_seconds, 0.f, 1.f);
        const float target = target_visible ? 1.f : 0.f;
        motion = start + (target - start) * easing_fraction(easing, t);
        opacity = std::clamp(motion, 0.f, 1.f);
        return opacity;
    }
    bool complete() const { return duration <= 0.f || elapsed >= duration; }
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

inline StageMasks staged_masks(float progress, float width, float divider_anchor,
                               float motion_progress = -2.f)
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
    const float overshoot = motion_progress < -1.f ? 0.f : motion_progress - p;
    return {panel, content, std::clamp(divider_x / w, 0.f, 1.f), divider_alpha,
            std::clamp((1.f - content) * 24.f - overshoot * 30.f, -30.f, 54.f)};
}

enum class StageLayer { panel, logo, text, divider };
inline constexpr std::array<StageLayer, 4> staged_layer_order{
    StageLayer::panel, StageLayer::divider, StageLayer::logo, StageLayer::text};

inline float opacity_from_percent(int percent)
{
    return std::clamp(percent, 0, 100) / 100.f;
}

} // namespace lowerthirds
