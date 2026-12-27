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
    check(edge_count >= 4, "presets vary accent orientation");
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

    const uint32_t test_color = rgba(0x12, 0x34, 0x56, 0x78);
    check(test_color == 0x78563412u, "OBS RGBA color integer uses little-endian byte layout");
    check(red(test_color) == 0x12 && green(test_color) == 0x34 &&
              blue(test_color) == 0x56 && alpha(test_color) == 0x78,
          "packed colors decode to intended QColor channels");
    check(opacity_from_percent(-1) == 0.f && opacity_from_percent(30) == .3f &&
              opacity_from_percent(101) == 1.f,
          "opacity percent is clamped and converted to normalized alpha");

    const auto short_text = layout(1920, false, 760, 24, 50, 30, true,
                                   Shape::bar, AccentEdge::left, 0, 100, 90, 7);
    const auto long_text = layout(1920, false, 760, 24, 50, 30, true,
                                  Shape::bar, AccentEdge::left, 0, 540, 500, 7);
    check(long_text.width > short_text.width, "auto width follows measured text length");
    check(long_text.width <= 1920, "auto width is clamped to canvas");
    const auto constrained = layout(1280, true, 2000, 20, 42, 24, true,
                                    Shape::logo_card, AccentEdge::left, 48, 540, 500, 7);
    check(constrained.width == 1280, "fixed width is clamped to canvas");
    check(constrained.text_x + constrained.text_width <= constrained.width,
          "text rectangle remains within source width");
    check(constrained.text_x - constrained.logo_x == 48 + 10,
          "logo slot and gap are included exactly once");
    const auto tiny_canvas = layout(100, true, 20, 20, 42, 24, false,
                                    Shape::bar, AccentEdge::none, 0, 500, 0, 5);
    check(tiny_canvas.width == 100 && tiny_canvas.height >= 64,
          "small canvas bounds remain valid");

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

    if (failures != 0)
        std::fprintf(stderr, "%d test check(s) failed\n", failures);
    return failures == 0 ? 0 : 1;
}
