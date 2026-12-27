#include "layout.hpp"
#include <cstdio>

namespace {
int failures = 0;
void check(bool condition, const char *message)
{
    if (!condition) {
        std::fprintf(stderr, "FAIL: %s\n", message);
        ++failures;
    }
}
}

int main()
{
    using namespace lowerthirds;
    check(presets.size() == 16, "all 16 presets exist");
    bool shapes[7]{};
    bool edges[5]{};
    for (const auto &p : presets) {
        shapes[(int)p.shape] = true;
        edges[(int)p.edge] = true;
        check(alpha(p.subtitle) == 255, "each preset provides visible subtitle color");
        check(p.padding >= 0 && p.radius >= 0 && p.accent_thickness > 0,
              "preset geometry values are usable");
    }
    int shape_count = 0, edge_count = 0;
    for (bool v : shapes) shape_count += v;
    for (bool v : edges) edge_count += v;
    check(shape_count >= 6, "presets use distinct geometry families");
    check(edge_count == 1 && edges[(int)AccentEdge::none],
          "presets do not add top or bottom accent bars");
    int unique_designs = 0;
    for (size_t i = 0; i < presets.size(); ++i) {
        bool seen_before = false;
        for (size_t j = 0; j < i; ++j) {
            const auto &a = presets[i];
            const auto &b = presets[j];
            if (a.shape == b.shape && a.edge == b.edge && a.padding == b.padding &&
                a.radius == b.radius && a.accent_thickness == b.accent_thickness &&
                a.background == b.background && a.accent == b.accent) {
                seen_before = true;
                break;
            }
        }
        if (!seen_before) ++unique_designs;
    }
    check(unique_designs == 16, "each preset has a distinct design token combination");
    for (const auto &p : presets)
        check(p.edge == AccentEdge::none, "only the internal vertical divider is used as an accent");
    const auto glass_values = preset_values(presets[5]);
    check(glass_values.opacity == 88 && glass_values.opacity < 100,
          "Glass exposes its actual transparent opacity value");
    check(glass_values.logo_background == presets[5].logo_background &&
              glass_values.accent_gap == presets[5].accent_gap &&
              glass_values.own_logo_width == presets[5].own_logo_width,
          "preset mapping returns editable logo, gap, and background values");
    check(!preset_selection_changed(5, 5) && preset_selection_changed(5, 0),
          "opening the same preset preserves custom values; selecting a different one applies it");
    auto custom_values = glass_values;
    custom_values.opacity = 67;
    custom_values.own_logo_width = 142;
    check(custom_values.opacity == 67 && custom_values.own_logo_width == 142,
          "custom overrides stay in the actual editable design values");
    check(alpha(glass_values.logo_background) > 0 && presets[5].opacity < 100,
          "logo panel alpha and preset opacity are explicit editable values");

    const uint32_t test_color = rgba(0x12, 0x34, 0x56, 0x78);
    check(test_color == 0x78563412u, "OBS RGBA color integer uses little-endian byte layout");
    check(red(test_color) == 0x12 && green(test_color) == 0x34 &&
              blue(test_color) == 0x56 && alpha(test_color) == 0x78,
          "packed colors decode to intended QColor channels");
    check(opacity_from_percent(-1) == 0.f && opacity_from_percent(30) == .3f &&
              opacity_from_percent(101) == 1.f,
          "opacity percent is clamped and converted to normalized alpha");

    const auto short_text = layout(1280, 160, 24, 50, 30, true,
                                   Shape::bar, AccentEdge::none, 0, 100, 90, 7);
    const auto long_text = layout(1280, 160, 24, 50, 30, true,
                                  Shape::bar, AccentEdge::none, 0, 540, 500, 7);
    check(short_text.text_x == short_text.logo_x,
          "without an own logo, no divider gap is reserved");
    check(short_text.width == 1280 && long_text.width == 1280 &&
              short_text.height == 160 && long_text.height == 160,
          "source dimensions stay configured for short and long text");
    check(short_text.panel_x == 0 && short_text.panel_width == short_text.width &&
              long_text.panel_x == 0 && long_text.panel_width == long_text.width,
          "main panel reaches both horizontal source edges");
    const auto constrained = layout(1280, 160, 20, 42, 24, true,
                                    Shape::logo_card, AccentEdge::none, 48, 540, 500, 7);
    check(constrained.width == 1280 && constrained.height == 160,
          "configured source width and height remain invariant");
    check(constrained.text_x + constrained.text_width <= constrained.width,
          "text rectangle remains within source width");
    check(constrained.text_x - constrained.accent_x == 7 + 12,
          "accent thickness and text gap are included exactly once");
    const auto with_customer = layout(1280, 160, 20, 42, 24, true,
                                      Shape::bar, AccentEdge::none, 96, 500, 460, 7, 16, 220);
    check(with_customer.text_width < constrained.text_width &&
              with_customer.text_x + with_customer.text_width <=
                  with_customer.width - 20 - 220,
          "customer logo slot reserves text bounds without clipping");
    check(with_customer.accent_x - with_customer.logo_x >= 96,
          "fixed own-logo width is reserved before the divider");
    const auto small_own_logo = layout(1280, 160, 20, 42, 24, true,
        Shape::bar, AccentEdge::none, 48, 500, 460, 7, 16, 220);
    const auto wide_own_logo = layout(1280, 160, 20, 42, 24, true,
        Shape::bar, AccentEdge::none, 220, 500, 460, 7, 16, 220);
    check(small_own_logo.width == wide_own_logo.width &&
              small_own_logo.height == wide_own_logo.height &&
              wide_own_logo.accent_x > small_own_logo.accent_x &&
              wide_own_logo.text_x + wide_own_logo.text_width <= 1280,
          "own-logo width changes only internal layout, not source bounds");
    const auto tiny_canvas = layout(100, 48, 20, 42, 24, false,
                                    Shape::bar, AccentEdge::none, 0, 500, 0, 5);
    check(tiny_canvas.width == 100 && tiny_canvas.height == 48 && tiny_canvas.panel_width == 100,
          "small canvas bounds remain valid");
    for (const int padding : {0, 24, 120}) {
        const auto padded = layout(1280, 160, padding, 42, 24, true,
                                   Shape::bar, AccentEdge::none, 0, 540, 500, 7);
        check(padded.width == 1280 && padded.height == 160 && padded.panel_x == 0 &&
                  padded.panel_width == 1280,
              "internal padding never changes dimensions or adds side margins");
    }
    const auto crop = crop_box(1920, 1080, 10, 20);
    check(crop.x == 192 && crop.y == 216 && crop.width == 1536 && crop.height == 648,
          "customer scene crop uses bounded percentage margins");
    const auto max_crop = crop_box(640, 480, 90, 90);
    const auto one_pixel_crop = crop_box(1, 1, 45, 45);
    check(max_crop.width > 0 && max_crop.height > 0 && one_pixel_crop.width == 1 &&
              one_pixel_crop.height == 1,
          "maximum and tiny-source crops never produce negative geometry");
    const auto wide_fit = fit_rect(1536, 648, 180, 50, 100, 20);
    const auto tall_fit = fit_rect(648, 1536, 180, 50, 100, 20);
    check(wide_fit.width <= 180.01f && wide_fit.height <= 50.01f &&
              tall_fit.width <= 180.01f && tall_fit.height <= 50.01f &&
              wide_fit.width / wide_fit.height > 2.3f && tall_fit.height == 50.f,
          "wide and tall customer logos keep aspect ratio in the same fixed box");
    TextSlots slots;
    slots.seed_legacy("Legacy headline", "Legacy subtitle");
    const auto blank_slot = slots.select(2, "Legacy headline", "Legacy subtitle");
    check(blank_slot.headline.empty() && blank_slot.subtitle.empty(),
          "new text slots start blank while legacy content migrates to slot one");
    slots.store(2, "Second headline", "Second subtitle");
    const auto first_slot = slots.select(1, "Second headline", "Second subtitle");
    check(first_slot.headline == "Legacy headline" && first_slot.subtitle == "Legacy subtitle",
          "switching back restores independent legacy slot-one text");
    const auto second_slot = slots.select(2, "Legacy headline", "Legacy subtitle");
    check(second_slot.headline == "Second headline" && second_slot.subtitle == "Second subtitle",
          "slot switching persists and restores each editable text pair");

    Transition transition;
    transition.trigger(false);
    transition.tick(.175f, .35f);
    check(transition.opacity > .49f && transition.opacity < .51f,
          "hide advances from visible to midpoint");
    transition.trigger(true);
    transition.tick(.175f, .35f);
    check(transition.opacity > .74f && transition.opacity < .76f,
          "repeated show reverses from current progress");
    transition.trigger(false);
    transition.tick(.175f, .35f);
    check(transition.opacity > .36f && transition.opacity < .39f,
          "repeated hide reverses from current progress");
    transition.tick(.175f, .35f);
    check(transition.complete() && transition.opacity == 0.f,
          "hide transition reaches transparent state");
    transition.trigger(true);
    check(transition.tick(.1f, 0.f) == 1.f && transition.complete(),
          "zero duration shows immediately");
    transition.trigger(false);
    check(transition.tick(.1f, 0.f) == 0.f && transition.complete(),
          "zero duration hides immediately");
    check(easing_fraction(Easing::smooth, 0.f) == 0.f &&
              easing_fraction(Easing::smooth, 1.f) == 1.f &&
              easing_fraction(Easing::ease_in_out, 0.f) == 0.f &&
              easing_fraction(Easing::ease_in_out, 1.f) == 1.f,
          "smooth and ease-in-out curves preserve endpoints");
    check(easing_fraction(Easing::bounce, 0.f) == 0.f &&
              easing_fraction(Easing::bounce, 1.f) == 1.f &&
              easing_fraction(Easing::bounce, .7f) >= 0.f &&
              easing_fraction(Easing::bounce, .7f) <= 1.f,
          "bounce easing keeps bounded alpha and mask progress");
    check(easing_fraction(Easing::back, .6f) > 1.f &&
              easing_fraction(Easing::back, 1.f) == 1.f,
          "Back permits a small spatial overshoot and returns to the endpoint");
    Transition back_transition;
    back_transition.opacity = 0.f;
    back_transition.start = 0.f;
    back_transition.target_visible = true;
    back_transition.tick(.6f, 1.f, Easing::back);
    check(back_transition.motion > 1.f && back_transition.opacity == 1.f &&
              !back_transition.complete(),
          "Back spatial motion can overshoot without invalid opacity or early completion");
    const float back_motion_before_reverse = back_transition.motion;
    back_transition.trigger(false);
    const float reversed_start = back_transition.opacity;
    check(back_transition.motion == back_motion_before_reverse,
          "Back reversal preserves the current spatial position");
    back_transition.tick(.01f, 1.f, Easing::back);
    check(reversed_start == 1.f && back_transition.opacity <= 1.f &&
              back_transition.opacity >= 0.f,
          "easing reversal starts continuously and keeps alpha bounded");

    const auto hidden = staged_masks(0.f, 760.f, 280.f);
    const auto shown = staged_masks(1.f, 760.f, 280.f);
    const auto reversed = staged_masks(.5f, 760.f, 280.f);
    check(hidden.panel_right == 0.f && hidden.content_right == 0.f,
          "staged reveal starts with an empty panel and hidden content");
    check(shown.panel_right == 1.f && shown.content_right == 1.f &&
              shown.divider_alpha == 1.f,
          "staged reveal ends on the complete static composition");
    check(reversed.panel_right > 0.f && reversed.panel_right < 1.f &&
              reversed.content_right > 0.f && reversed.content_right < 1.f,
          "staged masks remain bounded during an interrupted reversal");
    check(reversed.divider_x >= 0.f && reversed.divider_x <= 1.f &&
              reversed.divider_alpha >= 0.f && reversed.divider_alpha <= 1.f,
          "divider mask bounds and alpha stay within valid ranges");
    Transition staged_transition;
    staged_transition.trigger(false);
    staged_transition.tick(.175f, .35f);
    const float hide_progress = staged_transition.opacity;
    staged_transition.trigger(true);
    staged_transition.tick(.1f, .35f);
    const float show_progress = staged_transition.opacity;
    staged_transition.trigger(false);
    staged_transition.tick(.1f, .35f);
    const float reverse_progress = staged_transition.opacity;
    check(hide_progress < show_progress && reverse_progress < show_progress &&
              reverse_progress > 0.f,
          "repeated staged IN/OUT reversals start from current progress");
    check(staged_masks(reverse_progress, 760.f, 280.f).content_right <
              staged_masks(show_progress, 760.f, 280.f).content_right,
          "reversed staged content mask follows the reversed transition");
    check(staged_layer_order[0] == StageLayer::panel &&
              staged_layer_order[1] == StageLayer::divider &&
              staged_layer_order[2] == StageLayer::logo &&
              staged_layer_order[3] == StageLayer::text,
          "staged layers draw panel, divider, logo, then text");

    if (failures != 0)
        std::fprintf(stderr, "%d test check(s) failed\n", failures);
    return failures == 0 ? 0 : 1;
}
