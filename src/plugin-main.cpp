#include <obs-module.h>
#include <obs.h>
#include <graphics/graphics.h>

#include <QColor>
#include <QFont>
#include <QFontMetrics>
#include <QImage>
#include <QPainter>
#include <QSize>
#include <QString>

#include <algorithm>
#include <chrono>
#include <mutex>
#include <string>

#include "layout.hpp"

OBS_DECLARE_MODULE()
OBS_MODULE_USE_DEFAULT_LOCALE("obs-lower-thirds", "en-US")

namespace {
using Clock = std::chrono::steady_clock;

struct Source {
    std::mutex mutex;
    obs_source_t *context{};
    obs_hotkey_id show_key{}, hide_key{};
    gs_texture_t *texture{};
    gs_texture_t *stage_textures[4]{};
    gs_effect_t *effect{};
    QImage frame;
    QImage stage_layers[4];
    int stage_divider_anchor = 0;
    std::string headline, subtitle, logo, font_face;
    int preset = 0, width = 1920, fixed_width = 760;
    int padding = 24, radius = 8, accent = 7;
    int headline_size = 42, subtitle_size = 25, font_weight = 1, alignment = 0;
    uint32_t background = lowerthirds::rgba(27, 38, 52, 217);
    uint32_t accent_color = lowerthirds::rgba(49, 168, 224);
    uint32_t text_color = lowerthirds::rgba(255, 255, 255);
    uint32_t subtitle_color = lowerthirds::rgba(224, 231, 238);
    float opacity = 0.94f, duration_ms = 350.f, hold = 0.f;
    float animation_opacity = 1.f, visible_seconds = 0.f;
    int entrance = 1, exit = 1, direction = 0;
    bool fixed = false, animate = true, dirty = true;
    lowerthirds::Transition transition{};
};

QColor qc(uint32_t c, float alpha = 1.f)
{
    return QColor(c & 0xff, (c >> 8) & 0xff, (c >> 16) & 0xff,
                  int(((c >> 24) & 0xff) * std::clamp(alpha, 0.f, 1.f)));
}

QFont make_font(const Source *s, int size, bool bold)
{
    QFont font(QString::fromStdString(s->font_face));
    font.setPixelSize(size);
    font.setWeight(bold ? QFont::DemiBold : QFont::Normal);
    return font;
}

int fitting_size(const std::string &text, QFont font, int max_width, int minimum)
{
    const QString qtext = QString::fromStdString(text);
    while (font.pixelSize() > minimum && QFontMetrics(font).horizontalAdvance(qtext) > max_width)
        font.setPixelSize(font.pixelSize() - 1);
    return font.pixelSize();
}

void draw(Source *s)
{
    const auto &preset = lowerthirds::presets[std::clamp(s->preset, 0, 15)];
    const auto shape = preset.shape;
    QImage logo;
    if (!s->logo.empty())
        logo.load(QString::fromStdString(s->logo));
    const int logo_size = logo.isNull() ? 0 : std::min(72, s->headline_size + 8);
    const QFont headline_font = make_font(s, s->headline_size, s->font_weight != 0);
    const QFont subtitle_font = make_font(s, s->subtitle_size, false);
    const QFontMetrics headline_metrics(headline_font);
    const QFontMetrics subtitle_metrics(subtitle_font);
    const int measured_headline = headline_metrics.horizontalAdvance(QString::fromStdString(s->headline));
    const int measured_subtitle = subtitle_metrics.horizontalAdvance(QString::fromStdString(s->subtitle));
    const auto box = lowerthirds::layout(
        s->width, s->fixed, s->fixed_width, s->padding,
        headline_metrics.height(), subtitle_metrics.height(), !s->subtitle.empty(),
        shape, preset.edge, logo_size, measured_headline, measured_subtitle, s->accent);

    const int actual_headline_size = fitting_size(s->headline, headline_font, box.text_width, 12);
    const int actual_subtitle_size = fitting_size(s->subtitle, subtitle_font, box.text_width, 10);
    const QFont fitted_headline = make_font(s, actual_headline_size, s->font_weight != 0);
    const QFont fitted_subtitle = make_font(s, actual_subtitle_size, false);
    const QFontMetrics fm_head(fitted_headline), fm_sub(fitted_subtitle);
    const int headline_height = fm_head.height();
    const int subtitle_height = s->subtitle.empty() ? 0 : fm_sub.height();
    const int content_height = headline_height + (subtitle_height ? subtitle_height + 4 : 0);
    const int height = std::max({64, s->padding * 2 + content_height, logo_size + s->padding * 2});
    for (auto &layer : s->stage_layers) {
        layer = QImage(box.width, height, QImage::Format_RGBA8888);
        layer.fill(Qt::transparent);
    }
    QPainter painter(&s->stage_layers[(int)lowerthirds::StageLayer::panel]);
    painter.setRenderHint(QPainter::Antialiasing);
    const QRectF bounds(0, 0, box.width, height);
    const QRectF rounded = shape == lowerthirds::Shape::floating
                               ? bounds.adjusted(4, 2, -4, -2) : bounds;
    const QColor back = qc(s->background);
    if (shape == lowerthirds::Shape::split) {
        painter.fillRect(bounds, back);
    } else {
        painter.setPen(Qt::NoPen);
        painter.setBrush(back);
        const int r = shape == lowerthirds::Shape::capsule ? height / 2 : s->radius;
        painter.drawRoundedRect(rounded, r, r);
    }

    switch (preset.edge) {
    case lowerthirds::AccentEdge::left:
        painter.fillRect(QRectF(0, 0, s->accent, height), qc(s->accent_color)); break;
    case lowerthirds::AccentEdge::right:
        painter.fillRect(QRectF(box.width - s->accent, 0, s->accent, height), qc(s->accent_color)); break;
    case lowerthirds::AccentEdge::top:
        painter.fillRect(QRectF(0, 0, box.width, s->accent), qc(s->accent_color)); break;
    case lowerthirds::AccentEdge::bottom:
        painter.fillRect(QRectF(0, height - s->accent, box.width, s->accent), qc(s->accent_color)); break;
    case lowerthirds::AccentEdge::none: break;
    }
    if (shape == lowerthirds::Shape::logo_card)
        painter.fillRect(QRectF(box.logo_x, 0, std::max(48, box.logo_size + s->padding / 2), height),
                         qc(s->accent_color));

    painter.end();

    if (!logo.isNull()) {
        QPainter logo_painter(&s->stage_layers[(int)lowerthirds::StageLayer::logo]);
        logo_painter.setRenderHint(QPainter::Antialiasing);
        logo_painter.setRenderHint(QPainter::SmoothPixmapTransform);
        const QImage scaled = logo.scaled(QSize(logo_size, logo_size), Qt::KeepAspectRatio,
                                          Qt::SmoothTransformation);
        const int logo_x = shape == lowerthirds::Shape::logo_card ? box.logo_x + s->padding / 4 : box.logo_x;
        const int logo_y = (height - scaled.height()) / 2;
        logo_painter.drawImage(logo_x + (logo_size - scaled.width()) / 2, logo_y, scaled);
        logo_painter.end();
    }

    QPainter text_painter(&s->stage_layers[(int)lowerthirds::StageLayer::text]);
    text_painter.setRenderHint(QPainter::TextAntialiasing);
    const int text_x = box.text_x;
    const Qt::Alignment align = s->alignment == 1 ? Qt::AlignHCenter
                                   : s->alignment == 2 ? Qt::AlignRight : Qt::AlignLeft;
    const int first_y = std::max(s->padding, (height - content_height) / 2);
    text_painter.setFont(fitted_headline);
    text_painter.setPen(qc(s->text_color));
    text_painter.drawText(QRect(text_x, first_y, box.text_width, headline_height),
                     int(align | Qt::AlignVCenter) | int(Qt::TextSingleLine),
                     QString::fromStdString(s->headline));
    if (!s->subtitle.empty()) {
        text_painter.setFont(fitted_subtitle);
        text_painter.setPen(qc(s->subtitle_color));
        text_painter.drawText(QRect(text_x, first_y + headline_height + 4, box.text_width, subtitle_height),
                         int(align | Qt::AlignVCenter) | int(Qt::TextSingleLine),
                         QString::fromStdString(s->subtitle));
    }
    text_painter.end();

    const int divider_x = std::clamp(text_x - std::max(3, s->padding / 3), 0, box.width - 1);
    QPainter divider_painter(&s->stage_layers[(int)lowerthirds::StageLayer::divider]);
    divider_painter.setPen(Qt::NoPen);
    divider_painter.fillRect(QRect(divider_x, first_y, std::max(2, s->accent),
                                   std::max(1, content_height)), qc(s->accent_color));
    divider_painter.end();

    // Keep the established Fade/Slide output as a single cached composition.
    s->frame = QImage(box.width, height, QImage::Format_RGBA8888);
    s->frame.fill(Qt::transparent);
    QPainter composite(&s->frame);
    for (const auto layer : {lowerthirds::StageLayer::panel,
                             lowerthirds::StageLayer::divider,
                             lowerthirds::StageLayer::logo,
                             lowerthirds::StageLayer::text}) {
        if (layer == lowerthirds::StageLayer::divider && s->entrance != 2 && s->exit != 2)
            continue;
        composite.drawImage(0, 0, s->stage_layers[(int)layer]);
    }
    composite.end();
    s->stage_divider_anchor = divider_x;
    s->dirty = true;
}

void apply_preset(obs_data_t *d, const lowerthirds::Preset &p)
{
    obs_data_set_int(d, "background", p.background);
    obs_data_set_int(d, "accent_color", p.accent);
    obs_data_set_int(d, "text_color", p.headline);
    obs_data_set_int(d, "subtitle_color", p.subtitle);
    obs_data_set_int(d, "opacity", p.opacity);
    obs_data_set_int(d, "padding", p.padding);
    obs_data_set_int(d, "radius", p.radius);
    obs_data_set_int(d, "accent_thickness", p.accent_thickness);
    obs_data_set_int(d, "headline_size", p.headline_size);
    obs_data_set_int(d, "subtitle_size", p.subtitle_size);
}

void update(void *ptr, obs_data_t *settings)
{
    auto *s = static_cast<Source *>(ptr);
    if (!s) return;
    std::lock_guard<std::mutex> guard(s->mutex);
    s->headline = obs_data_get_string(settings, "headline");
    s->subtitle = obs_data_get_string(settings, "subtitle");
    s->logo = obs_data_get_string(settings, "logo");
    s->font_face = obs_data_get_string(settings, "font_face");
    s->preset = std::clamp((int)obs_data_get_int(settings, "preset"), 0, 15);
    s->background = (uint32_t)obs_data_get_int(settings, "background");
    s->accent_color = (uint32_t)obs_data_get_int(settings, "accent_color");
    s->text_color = (uint32_t)obs_data_get_int(settings, "text_color");
    s->subtitle_color = (uint32_t)obs_data_get_int(settings, "subtitle_color");
    s->width = std::clamp((int)obs_data_get_int(settings, "canvas_width"), 240, 3840);
    s->fixed = obs_data_get_bool(settings, "fixed_width");
    s->fixed_width = (int)obs_data_get_int(settings, "fixed_width_px");
    s->padding = std::clamp((int)obs_data_get_int(settings, "padding"), 0, 120);
    s->radius = std::clamp((int)obs_data_get_int(settings, "radius"), 0, 60);
    s->accent = std::clamp((int)obs_data_get_int(settings, "accent_thickness"), 1, 32);
    s->headline_size = std::clamp((int)obs_data_get_int(settings, "headline_size"), 16, 96);
    s->subtitle_size = std::clamp((int)obs_data_get_int(settings, "subtitle_size"), 12, 64);
    s->font_weight = (int)obs_data_get_int(settings, "weight");
    s->alignment = std::clamp((int)obs_data_get_int(settings, "alignment"), 0, 2);
    s->opacity = lowerthirds::opacity_from_percent((int)obs_data_get_int(settings, "opacity"));
    s->duration_ms = std::clamp((float)obs_data_get_int(settings, "duration"), 0.f, 3000.f);
    s->hold = std::clamp((float)obs_data_get_int(settings, "hold"), 0.f, 30.f);
    s->entrance = (int)obs_data_get_int(settings, "entrance");
    s->exit = (int)obs_data_get_int(settings, "exit");
    s->direction = (int)obs_data_get_int(settings, "direction");
    s->animate = obs_data_get_bool(settings, "animate");
    draw(s);
}

void request_visibility(void *ptr, bool shown)
{
    auto *s = static_cast<Source *>(ptr);
    if (!s) return;
    std::lock_guard<std::mutex> guard(s->mutex);
    s->transition.trigger(shown);
    s->visible_seconds = 0.f;
}
void show_hotkey(void *data, obs_hotkey_id, obs_hotkey_t *, bool pressed)
{ if (pressed) request_visibility(data, true); }
void hide_hotkey(void *data, obs_hotkey_id, obs_hotkey_t *, bool pressed)
{ if (pressed) request_visibility(data, false); }

void *create(obs_data_t *settings, obs_source_t *context)
{
    auto *s = new Source();
    s->context = context;
    char *path = obs_module_file("lowerthird.effect");
    if (!path) {
        blog(LOG_ERROR, "[LowerThird] lowerthird.effect not found");
        delete s;
        return nullptr;
    }
    char *errors = nullptr;
    obs_enter_graphics();
    s->effect = gs_effect_create_from_file(path, &errors);
    obs_leave_graphics();
    bfree(path);
    if (!s->effect) {
        blog(LOG_ERROR, "[LowerThird] Could not load lowerthird.effect: %s", errors ? errors : "unknown error");
        bfree(errors);
        delete s;
        return nullptr;
    }
    bfree(errors);
    update(s, settings);
    s->show_key = obs_hotkey_register_source(context, "lowerthirds_show", "LowerThird: Show", show_hotkey, s);
    s->hide_key = obs_hotkey_register_source(context, "lowerthirds_hide", "LowerThird: Hide", hide_hotkey, s);
    return s;
}

void destroy(void *ptr)
{
    auto *s = static_cast<Source *>(ptr);
    if (!s) return;
    obs_hotkey_unregister(s->show_key);
    obs_hotkey_unregister(s->hide_key);
    obs_enter_graphics();
    if (s->texture) gs_texture_destroy(s->texture);
    for (auto *texture : s->stage_textures)
        if (texture) gs_texture_destroy(texture);
    if (s->effect) gs_effect_destroy(s->effect);
    obs_leave_graphics();
    delete s;
}

uint32_t get_width(void *ptr)
{ auto *s = static_cast<Source *>(ptr); std::lock_guard<std::mutex> guard(s->mutex); return s->frame.width(); }
uint32_t get_height(void *ptr)
{ auto *s = static_cast<Source *>(ptr); std::lock_guard<std::mutex> guard(s->mutex); return s->frame.height(); }

void tick(void *ptr, float seconds)
{
    auto *s = static_cast<Source *>(ptr);
    std::lock_guard<std::mutex> guard(s->mutex);
    const float duration = s->duration_ms / 1000.f;
    s->animation_opacity = s->animate ? s->transition.tick(seconds, duration)
                                      : (s->transition.target_visible ? 1.f : 0.f);
    if (!s->animate)
        s->transition.opacity = s->animation_opacity;
    if (s->transition.target_visible && s->transition.complete() && s->hold > 0.f) {
        s->visible_seconds += seconds;
        if (s->visible_seconds >= s->hold) {
            s->transition.trigger(false);
            s->visible_seconds = 0.f;
        }
    }
}

void render(void *ptr, gs_effect_t *)
{
    auto *s = static_cast<Source *>(ptr);
    std::lock_guard<std::mutex> guard(s->mutex);
    if (s->frame.isNull()) return;
    if (s->dirty) {
        if (s->texture) gs_texture_destroy(s->texture);
        const uint8_t *data = s->frame.constBits();
        s->texture = gs_texture_create(s->frame.width(), s->frame.height(), GS_RGBA, 1, &data, 0);
        for (size_t i = 0; i < 4; ++i) {
            if (s->stage_textures[i]) gs_texture_destroy(s->stage_textures[i]);
            const uint8_t *layer_data = s->stage_layers[i].constBits();
            s->stage_textures[i] = gs_texture_create(s->stage_layers[i].width(),
                s->stage_layers[i].height(), GS_RGBA, 1, &layer_data, 0);
        }
        s->dirty = false;
    }
    if (!s->texture || !s->effect) return;
    const bool target_visible = s->transition.target_visible;
    const int animation = target_visible ? s->entrance : s->exit;
    // Exact hidden and fully visible endpoints use the same composite as the
    // established render path, avoiding alpha differences between layers.
    if (s->animation_opacity <= 0.f) return;
    const bool staged = animation == 2 && s->animation_opacity < 1.f;
    if (staged) {
        for (auto *texture : s->stage_textures)
            if (!texture) return;
        const auto masks = lowerthirds::staged_masks(s->animation_opacity,
            (float)s->frame.width(), (float)s->stage_divider_anchor);
        gs_blend_state_push();
        gs_blend_function_separate(GS_BLEND_SRCALPHA, GS_BLEND_INVSRCALPHA,
                                   GS_BLEND_ONE, GS_BLEND_INVSRCALPHA);
        for (const auto layer : lowerthirds::staged_layer_order) {
            const int index = (int)layer;
            float clip_right = 1.f;
            float layer_opacity = s->opacity;
            float translate_x = 0.f;
            if (layer == lowerthirds::StageLayer::panel)
                clip_right = masks.panel_right;
            else if (layer == lowerthirds::StageLayer::logo || layer == lowerthirds::StageLayer::text) {
                clip_right = masks.content_right;
                translate_x = -masks.content_shift;
            } else {
                layer_opacity *= masks.divider_alpha;
                translate_x = masks.divider_x * s->frame.width() - s->stage_divider_anchor;
            }
            gs_matrix_push();
            if (translate_x != 0.f) gs_matrix_translate3f(translate_x, 0.f, 0.f);
            gs_effect_set_texture(gs_effect_get_param_by_name(s->effect, "image"),
                                  s->stage_textures[index]);
            gs_effect_set_float(gs_effect_get_param_by_name(s->effect, "opacity"), layer_opacity);
            gs_effect_set_float(gs_effect_get_param_by_name(s->effect, "clip_min"), 0.f);
            gs_effect_set_float(gs_effect_get_param_by_name(s->effect, "clip_max"), clip_right);
            while (gs_effect_loop(s->effect, "Draw"))
                gs_draw_sprite(s->stage_textures[index], 0, s->frame.width(), s->frame.height());
            gs_matrix_pop();
        }
        gs_blend_state_pop();
        return;
    }
    const bool sliding = target_visible ? s->entrance == 1 : s->exit == 1;
    const float slide = sliding ? float(s->frame.height()) * (1.f - s->animation_opacity) : 0.f;
    gs_matrix_push();
    if (slide) gs_matrix_translate3f(0.f, s->direction == 0 ? -slide : slide, 0.f);
    gs_effect_set_texture(gs_effect_get_param_by_name(s->effect, "image"), s->texture);
    gs_effect_set_float(gs_effect_get_param_by_name(s->effect, "opacity"),
                        s->animation_opacity * s->opacity);
    gs_effect_set_float(gs_effect_get_param_by_name(s->effect, "clip_min"), 0.f);
    gs_effect_set_float(gs_effect_get_param_by_name(s->effect, "clip_max"), 1.f);
    gs_blend_state_push();
    gs_blend_function_separate(GS_BLEND_SRCALPHA, GS_BLEND_INVSRCALPHA,
                               GS_BLEND_ONE, GS_BLEND_INVSRCALPHA);
    while (gs_effect_loop(s->effect, "Draw"))
        gs_draw_sprite(s->texture, 0, s->frame.width(), s->frame.height());
    gs_blend_state_pop();
    gs_matrix_pop();
}

const char *name(void *) { return obs_module_text("SourceName"); }

void defaults(obs_data_t *d)
{
    const auto &p = lowerthirds::presets[0];
    obs_data_set_default_int(d, "preset", 0);
    obs_data_set_default_string(d, "headline", "YOUR HEADLINE");
    obs_data_set_default_string(d, "subtitle", "Name or supporting detail");
    obs_data_set_default_string(d, "font_face", "Arial");
    obs_data_set_default_int(d, "canvas_width", 1920);
    obs_data_set_default_bool(d, "fixed_width", false);
    obs_data_set_default_int(d, "fixed_width_px", 760);
    obs_data_set_default_int(d, "background", p.background);
    obs_data_set_default_int(d, "accent_color", p.accent);
    obs_data_set_default_int(d, "text_color", p.headline);
    obs_data_set_default_int(d, "subtitle_color", p.subtitle);
    obs_data_set_default_int(d, "opacity", p.opacity);
    obs_data_set_default_int(d, "padding", p.padding);
    obs_data_set_default_int(d, "radius", p.radius);
    obs_data_set_default_int(d, "accent_thickness", p.accent_thickness);
    obs_data_set_default_int(d, "headline_size", p.headline_size);
    obs_data_set_default_int(d, "subtitle_size", p.subtitle_size);
    obs_data_set_default_int(d, "weight", 1);
    obs_data_set_default_int(d, "alignment", 0);
    obs_data_set_default_int(d, "duration", 350);
    obs_data_set_default_int(d, "hold", 0);
    obs_data_set_default_int(d, "entrance", 1);
    obs_data_set_default_int(d, "exit", 1);
    obs_data_set_default_int(d, "direction", 0);
    obs_data_set_default_bool(d, "animate", true);
}

bool preset_changed(obs_properties_t *, obs_property_t *, obs_data_t *d)
{
    const int index = std::clamp((int)obs_data_get_int(d, "preset"), 0, 15);
    apply_preset(d, lowerthirds::presets[index]);
    return true;
}
bool show_button(obs_properties_t *, obs_property_t *, void *data)
{ request_visibility(data, true); return true; }
bool hide_button(obs_properties_t *, obs_property_t *, void *data)
{ request_visibility(data, false); return true; }

obs_properties_t *properties(void *data)
{
    auto *props = obs_properties_create();
    // Keep these at the root so operators can trigger the source without
    // opening the Animation group. The IDs remain compatible with saved UI.
    obs_properties_add_button(props, "show_now", obs_module_text("ShowNow"), show_button);
    obs_properties_add_button(props, "hide_now", obs_module_text("HideNow"), hide_button);
    auto *group = obs_properties_create();
    auto *list = obs_properties_add_list(group, "preset", "Preset", OBS_COMBO_TYPE_LIST, OBS_COMBO_FORMAT_INT);
    for (int i = 0; i < (int)lowerthirds::presets.size(); ++i)
        obs_property_list_add_int(list, lowerthirds::presets[i].name, i);
    obs_property_set_modified_callback(list, preset_changed);
    obs_properties_add_int(group, "canvas_width", "Canvas width", 240, 3840, 1);
    obs_properties_add_bool(group, "fixed_width", "Use fixed width");
    obs_properties_add_int(group, "fixed_width_px", "Fixed width", 240, 3840, 1);
    obs_properties_add_group(props, "layout", "Layout / preset", OBS_GROUP_NORMAL, group);

    group = obs_properties_create();
    obs_properties_add_text(group, "headline", "Headline", OBS_TEXT_DEFAULT);
    obs_properties_add_text(group, "subtitle", "Subtitle", OBS_TEXT_DEFAULT);
    obs_properties_add_path(group, "logo", "Optional logo/image", OBS_PATH_FILE,
                            "Images (*.png *.jpg *.jpeg *.bmp)", nullptr);
    obs_properties_add_group(props, "content", "Content", OBS_GROUP_NORMAL, group);

    group = obs_properties_create();
    obs_properties_add_int(group, "padding", "Padding", 0, 120, 1);
    obs_properties_add_int(group, "radius", "Corner radius", 0, 60, 1);
    obs_properties_add_int(group, "accent_thickness", "Accent thickness", 1, 32, 1);
    obs_properties_add_group(props, "geometry", "Geometry", OBS_GROUP_NORMAL, group);

    group = obs_properties_create();
    obs_properties_add_color(group, "background", "Background");
    obs_properties_add_color(group, "accent_color", "Accent");
    obs_properties_add_color(group, "text_color", "Headline color");
    obs_properties_add_color(group, "subtitle_color", "Subtitle color");
    obs_properties_add_int_slider(group, "opacity", "Opacity (%)", 0, 100, 1);
    obs_properties_add_group(props, "colors", "Colors / opacity", OBS_GROUP_NORMAL, group);

    group = obs_properties_create();
    obs_properties_add_list(group, "font_face", "Font face", OBS_COMBO_TYPE_LIST, OBS_COMBO_FORMAT_STRING);
    auto *font_list = obs_properties_get(group, "font_face");
    const char *faces[] = {"Arial", "Calibri", "Segoe UI", "Georgia", "Tahoma", "Verdana"};
    for (const char *face : faces)
        obs_property_list_add_string(font_list, face, face);
    obs_properties_add_int(group, "headline_size", "Headline size", 16, 96, 1);
    obs_properties_add_int(group, "subtitle_size", "Subtitle size", 12, 64, 1);
    auto *weight = obs_properties_add_list(group, "weight", "Weight", OBS_COMBO_TYPE_LIST, OBS_COMBO_FORMAT_INT);
    obs_property_list_add_int(weight, "Normal", 0);
    obs_property_list_add_int(weight, "Semi-bold", 1);
    auto *alignment = obs_properties_add_list(group, "alignment", "Alignment", OBS_COMBO_TYPE_LIST, OBS_COMBO_FORMAT_INT);
    obs_property_list_add_int(alignment, "Left", 0);
    obs_property_list_add_int(alignment, "Center", 1);
    obs_property_list_add_int(alignment, "Right", 2);
    obs_properties_add_group(props, "typography", "Typography", OBS_GROUP_NORMAL, group);

    group = obs_properties_create();
    obs_properties_add_bool(group, "animate", "Enable animation");
    auto *entrance = obs_properties_add_list(group, "entrance", "Entrance", OBS_COMBO_TYPE_LIST, OBS_COMBO_FORMAT_INT);
    obs_property_list_add_int(entrance, "Fade", 0); obs_property_list_add_int(entrance, "Slide", 1);
    obs_property_list_add_int(entrance, "Staged Reveal", 2);
    auto *exit = obs_properties_add_list(group, "exit", "Exit", OBS_COMBO_TYPE_LIST, OBS_COMBO_FORMAT_INT);
    obs_property_list_add_int(exit, "Fade", 0); obs_property_list_add_int(exit, "Slide", 1);
    obs_property_list_add_int(exit, "Staged Reveal", 2);
    obs_properties_add_int(group, "duration", "Duration (ms)", 0, 3000, 25);
    obs_properties_add_int(group, "hold", "Hold time (seconds, 0 = no auto-hide)", 0, 30, 1);
    auto *direction = obs_properties_add_list(group, "direction", "Slide direction", OBS_COMBO_TYPE_LIST, OBS_COMBO_FORMAT_INT);
    obs_property_list_add_int(direction, "Up", 0); obs_property_list_add_int(direction, "Down", 1);
    obs_properties_add_group(props, "animation", "Animation", OBS_GROUP_NORMAL, group);
    (void)data;
    return props;
}
} // namespace

bool obs_module_load(void)
{
    obs_source_info info{};
    info.id = "falti_lower_thirds_source";
    info.type = OBS_SOURCE_TYPE_INPUT;
    info.output_flags = OBS_SOURCE_VIDEO | OBS_SOURCE_CUSTOM_DRAW;
    info.get_name = name;
    info.create = create;
    info.destroy = destroy;
    info.update = update;
    info.get_width = get_width;
    info.get_height = get_height;
    info.video_tick = tick;
    info.video_render = render;
    info.get_defaults = defaults;
    info.get_properties = properties;
    obs_register_source(&info);
    return true;
}
