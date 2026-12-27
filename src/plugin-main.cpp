#include <obs-module.h>
#include <obs.h>
#include <graphics/graphics.h>
#include <graphics/vec4.h>

#include <QColor>
#include <QFont>
#include <QFontMetrics>
#include <QImage>
#include <QPainter>
#include <QSize>
#include <QString>

#include <algorithm>
#include <array>
#include <atomic>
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
    gs_texrender_t *customer_render{};
    QImage frame;
    QImage stage_layers[4];
    int stage_divider_anchor = 0;
    std::string headline, subtitle, logo, font_face, customer_scene;
    int preset = 0, width = 1920, canvas_height = 160;
    std::atomic<uint32_t> reported_width{1920}, reported_height{160};
    int padding = 24, radius = 8, accent = 7;
    int accent_gap = 12, own_logo_width = 96;
    int effective_padding = 24, customer_render_width = 180;
    uint32_t logo_background = lowerthirds::rgba(20, 29, 40, 220);
    int customer_logo_width = 180, customer_crop_x = 0, customer_crop_y = 0;
    int content_slot = 1;
    int headline_size = 42, subtitle_size = 25, font_weight = 1, alignment = 0;
    uint32_t background = lowerthirds::rgba(27, 38, 52, 217);
    uint32_t accent_color = lowerthirds::rgba(49, 168, 224);
    uint32_t text_color = lowerthirds::rgba(255, 255, 255);
    uint32_t subtitle_color = lowerthirds::rgba(224, 231, 238);
    float opacity = 0.94f, duration_ms = 350.f, hold = 0.f;
    float animation_opacity = 1.f, visible_seconds = 0.f;
    int entrance = 1, exit = 1, direction = 0, in_easing = 0, out_easing = 0;
    bool animate = true, dirty = true, recursion_logged = false;
    lowerthirds::Transition transition{};
};

thread_local std::array<const Source *, 64> active_renders{};
thread_local size_t active_render_count = 0;

struct RenderGuard {
    bool entered = false;
    explicit RenderGuard(const Source *source)
    {
        for (size_t i = 0; i < active_render_count; ++i)
            if (active_renders[i] == source)
                return;
        if (active_render_count == active_renders.size())
            return;
        active_renders[active_render_count++] = source;
        entered = true;
    }
    ~RenderGuard() { if (entered) --active_render_count; }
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

int fitting_size(const std::string &text, QFont font, int max_width,
                 int max_height, int minimum)
{
    const QString qtext = QString::fromStdString(text);
    while (font.pixelSize() > minimum &&
           (QFontMetrics(font).horizontalAdvance(qtext) > max_width ||
            QFontMetrics(font).height() > max_height))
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
    const int height = std::clamp(s->canvas_height, 48, 1080);
    const int pad = lowerthirds::bounded_padding(s->width, height, s->padding,
                                                  s->accent, s->accent_gap,
                                                  true); // Design padding is independent of the selected text slot.
    s->effective_padding = pad;
    const int requested_logo_size = logo.isNull() ? 0 : std::clamp(s->own_logo_width, 48, 320);
    const QFont headline_font = make_font(s, s->headline_size, s->font_weight != 0);
    const QFont subtitle_font = make_font(s, s->subtitle_size, false);
    const QFontMetrics headline_metrics(headline_font);
    const QFontMetrics subtitle_metrics(subtitle_font);
    const int measured_headline = headline_metrics.horizontalAdvance(QString::fromStdString(s->headline));
    const int measured_subtitle = subtitle_metrics.horizontalAdvance(QString::fromStdString(s->subtitle));
    const int right_slot = s->customer_scene.empty() ? 0 :
        std::clamp(s->customer_logo_width, 48, 480) + std::max(8, pad / 2);
    const auto box = lowerthirds::layout(
        s->width, height, pad,
        headline_metrics.height(), subtitle_metrics.height(), !s->subtitle.empty(),
        shape, preset.edge, requested_logo_size, measured_headline, measured_subtitle, s->accent,
        s->accent_gap, right_slot);
    s->customer_render_width = box.customer_width;

    const int available_text_height = std::max(1, height - 2 * pad);
    const int headline_max_height = s->subtitle.empty() ? available_text_height
        : std::max(8, (available_text_height - 4) * 2 / 3);
    const int actual_headline_size = fitting_size(s->headline, headline_font,
                                                   box.text_width, headline_max_height, 8);
    const QFont fitted_headline = make_font(s, actual_headline_size, s->font_weight != 0);
    const QFontMetrics fm_head(fitted_headline);
    const int subtitle_max_height = std::max(8, available_text_height - fm_head.height() - 4);
    const int actual_subtitle_size = fitting_size(s->subtitle, subtitle_font,
        box.text_width, subtitle_max_height, 8);
    const QFont fitted_subtitle = make_font(s, actual_subtitle_size, false);
    const QFontMetrics fm_sub(fitted_subtitle);
    const int headline_height = fm_head.height();
    const int subtitle_height = s->subtitle.empty() ? 0 : fm_sub.height();
    const int content_height = headline_height + (subtitle_height ? subtitle_height + 4 : 0);
    for (auto &layer : s->stage_layers) {
        layer = QImage(box.width, height, QImage::Format_RGBA8888);
        layer.fill(Qt::transparent);
    }
    QPainter painter(&s->stage_layers[(int)lowerthirds::StageLayer::panel]);
    painter.setRenderHint(QPainter::Antialiasing);
    const QRectF bounds(box.panel_x, 0, box.panel_width, height);
    const QColor back = qc(s->background);
    painter.setPen(Qt::NoPen);
    painter.setBrush(back);
    painter.drawRoundedRect(bounds, s->radius, s->radius);

    // Independent logo-panel alpha, not another translucent layer over the main background.
    if (!logo.isNull() && box.logo_size > 0) {
        painter.setCompositionMode(QPainter::CompositionMode_Source);
        painter.setClipRect(QRectF(box.panel_x, 0, box.accent_x - box.panel_x, height));
        painter.setBrush(qc(s->logo_background));
        painter.drawRoundedRect(bounds, s->radius, s->radius);
        painter.setClipping(false);
    }

    painter.end();

    if (!logo.isNull() && box.logo_size > 0) {
        QPainter logo_painter(&s->stage_layers[(int)lowerthirds::StageLayer::logo]);
        logo_painter.setRenderHint(QPainter::Antialiasing);
        logo_painter.setRenderHint(QPainter::SmoothPixmapTransform);
        const int logo_box_height = std::max(1, height - 2 * pad);
        const QImage scaled = logo.scaled(QSize(box.logo_size, logo_box_height), Qt::KeepAspectRatio,
                                          Qt::SmoothTransformation);
        const int logo_x = box.logo_x + (box.logo_size - scaled.width()) / 2;
        const int logo_y = (height - scaled.height()) / 2;
        logo_painter.drawImage(logo_x, logo_y, scaled);
        logo_painter.end();
    }

    QPainter text_painter(&s->stage_layers[(int)lowerthirds::StageLayer::text]);
    text_painter.setRenderHint(QPainter::TextAntialiasing);
    const int text_x = box.text_x;
    const Qt::Alignment align = s->alignment == 1 ? Qt::AlignHCenter
                                   : s->alignment == 2 ? Qt::AlignRight : Qt::AlignLeft;
    const int first_y = std::max(pad, (height - content_height) / 2);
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

    const int divider_x = std::clamp(box.accent_x, 0, box.width - 1);
    QPainter divider_painter(&s->stage_layers[(int)lowerthirds::StageLayer::divider]);
    divider_painter.setPen(Qt::NoPen);
    if (!logo.isNull() && box.logo_size > 0)
        divider_painter.fillRect(QRect(divider_x, first_y, s->accent,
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
        composite.drawImage(0, 0, s->stage_layers[(int)layer]);
    }
    composite.end();
    s->stage_divider_anchor = divider_x;
    s->dirty = true;
}

void apply_preset(obs_data_t *d, const lowerthirds::Preset &p)
{
    const auto v = lowerthirds::preset_values(p);
    obs_data_set_int(d, "background", v.background);
    obs_data_set_int(d, "accent_color", v.accent);
    obs_data_set_int(d, "text_color", v.headline);
    obs_data_set_int(d, "subtitle_color", v.subtitle);
    obs_data_set_int(d, "logo_background", v.logo_background);
    obs_data_set_int(d, "opacity", v.opacity);
    obs_data_set_int(d, "padding", v.padding);
    obs_data_set_int(d, "radius", v.radius);
    obs_data_set_int(d, "accent_thickness", v.accent_thickness);
    obs_data_set_int(d, "accent_gap", v.accent_gap);
    obs_data_set_int(d, "headline_size", v.headline_size);
    obs_data_set_int(d, "subtitle_size", v.subtitle_size);
    obs_data_set_int(d, "own_logo_width", v.own_logo_width);
}

void update(void *ptr, obs_data_t *settings)
{
    auto *s = static_cast<Source *>(ptr);
    if (!s) return;
    std::lock_guard<std::mutex> guard(s->mutex);
    s->headline = obs_data_get_string(settings, "headline");
    s->subtitle = obs_data_get_string(settings, "subtitle");
    s->logo = obs_data_get_string(settings, "logo");
    s->logo_background = (uint32_t)obs_data_get_int(settings, "logo_background");
    const std::string selected_customer_scene = obs_data_get_string(settings, "customer_scene");
    if (s->customer_scene != selected_customer_scene)
        s->recursion_logged = false;
    s->customer_scene = selected_customer_scene;
    s->customer_logo_width = std::clamp((int)obs_data_get_int(settings, "customer_logo_width"), 48, 480);
    s->customer_crop_x = std::clamp((int)obs_data_get_int(settings, "customer_crop_x"), 0, 45);
    s->customer_crop_y = std::clamp((int)obs_data_get_int(settings, "customer_crop_y"), 0, 45);
    s->content_slot = std::clamp((int)obs_data_get_int(settings, "content_slot"), 1, 10);
    s->font_face = obs_data_get_string(settings, "font_face");
    s->preset = std::clamp((int)obs_data_get_int(settings, "preset"), 0, 15);
    // libobs invokes modified callbacks when opening/rebuilding the property UI.
    // Seed existing installations without overwriting their customized values.
    if (!obs_data_has_user_value(settings, "applied_preset"))
        obs_data_set_int(settings, "applied_preset", s->preset);
    s->background = (uint32_t)obs_data_get_int(settings, "background");
    s->accent_color = (uint32_t)obs_data_get_int(settings, "accent_color");
    s->text_color = (uint32_t)obs_data_get_int(settings, "text_color");
    s->subtitle_color = (uint32_t)obs_data_get_int(settings, "subtitle_color");
    s->width = std::clamp((int)obs_data_get_int(settings, "canvas_width"), 240, 3840);
    s->canvas_height = std::clamp((int)obs_data_get_int(settings, "canvas_height"), 48, 1080);
    s->reported_width.store((uint32_t)s->width);
    s->reported_height.store((uint32_t)s->canvas_height);
    s->radius = std::clamp((int)obs_data_get_int(settings, "radius"), 0, 60);
    s->accent = std::clamp((int)obs_data_get_int(settings, "accent_thickness"), 1, 32);
    s->accent_gap = std::clamp((int)obs_data_get_int(settings, "accent_gap"), 2, 64);
    s->padding = lowerthirds::bounded_padding(s->width, s->canvas_height,
        (int)obs_data_get_int(settings, "padding"), s->accent, s->accent_gap,
        true);
    s->own_logo_width = std::clamp((int)obs_data_get_int(settings, "own_logo_width"), 48, 320);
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
    s->in_easing = std::clamp((int)obs_data_get_int(settings, "in_easing"), 0, 3);
    s->out_easing = std::clamp((int)obs_data_get_int(settings, "out_easing"), 0, 3);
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
    obs_enter_graphics();
    s->customer_render = gs_texrender_create(GS_RGBA, GS_ZS_NONE);
    obs_leave_graphics();
    if (!s->customer_render) {
        blog(LOG_ERROR, "[LowerThird] Could not create customer-logo render target");
        obs_enter_graphics();
        gs_effect_destroy(s->effect);
        obs_leave_graphics();
        delete s;
        return nullptr;
    }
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
    if (s->customer_render) gs_texrender_destroy(s->customer_render);
    if (s->effect) gs_effect_destroy(s->effect);
    obs_leave_graphics();
    delete s;
}

uint32_t get_width(void *ptr)
{ return static_cast<Source *>(ptr)->reported_width.load(); }
uint32_t get_height(void *ptr)
{ return static_cast<Source *>(ptr)->reported_height.load(); }

struct SceneScan {
    obs_source_t *target;
    std::array<obs_scene_t *, 64> visited{};
    size_t visited_count = 0;
    bool found = false;
};

bool scene_contains_source(obs_scene_t *scene, SceneScan *scan);

bool scene_scan_item(obs_scene_t *, obs_sceneitem_t *item, void *param)
{
    auto *scan = static_cast<SceneScan *>(param);
    obs_source_t *source = obs_sceneitem_get_source(item);
    if (source == scan->target) {
        scan->found = true;
        return false;
    }
    obs_scene_t *child_scene = nullptr;
    if (obs_sceneitem_is_group(item))
        child_scene = obs_sceneitem_group_get_scene(item);
    else if (source && obs_source_get_type(source) == OBS_SOURCE_TYPE_SCENE)
        child_scene = obs_scene_from_source(source);
    if (child_scene && scene_contains_source(child_scene, scan)) {
        scan->found = true;
        return false;
    }
    return true;
}

bool scene_contains_source(obs_scene_t *scene, SceneScan *scan)
{
    if (!scene)
        return false;
    for (size_t i = 0; i < scan->visited_count; ++i)
        if (scan->visited[i] == scene) {
            scan->found = true;
            return false;
        }
    if (scan->visited_count == scan->visited.size()) {
        scan->found = true;
        return false;
    }
    scan->visited[scan->visited_count++] = scene;
    obs_scene_enum_items(scene, scene_scan_item, scan);
    return scan->found;
}

struct CustomerFrame {
    gs_texture_t *texture = nullptr;
    uint32_t width = 0, height = 0;
};

CustomerFrame render_customer_scene(Source *s)
{
    if (s->customer_scene.empty() || !s->customer_render)
        return {};
    obs_source_t *scene_source = obs_get_source_by_name(s->customer_scene.c_str());
    if (!scene_source)
        return {};
    if (obs_source_get_type(scene_source) != OBS_SOURCE_TYPE_SCENE) {
        obs_source_release(scene_source);
        return {};
    }
    SceneScan scan;
    scan.target = s->context;
    if (scene_contains_source(obs_scene_from_source(scene_source), &scan)) {
        if (!s->recursion_logged) {
            blog(LOG_WARNING, "[LowerThird] Refusing recursive customer logo scene '%s'",
                 s->customer_scene.c_str());
            s->recursion_logged = true;
        }
        obs_source_release(scene_source);
        return {};
    }
    s->recursion_logged = false;
    const uint32_t width = obs_source_get_width(scene_source);
    const uint32_t height = obs_source_get_height(scene_source);
    if (!width || !height || width > 8192 || height > 8192) {
        obs_source_release(scene_source);
        return {};
    }
    gs_texrender_reset(s->customer_render);
    bool rendered = false;
    if (gs_texrender_begin(s->customer_render, width, height)) {
        const struct vec4 clear_color{};
        gs_clear(GS_CLEAR_COLOR, &clear_color, 0.0f, 0);
        gs_ortho(0.0f, (float)width, 0.0f, (float)height, -100.0f, 100.0f);
        gs_blend_state_push();
        gs_blend_function(GS_BLEND_ONE, GS_BLEND_ZERO);
        obs_source_video_render(scene_source);
        gs_blend_state_pop();
        gs_texrender_end(s->customer_render);
        rendered = true;
    }
    obs_source_release(scene_source);
    if (!rendered)
        return {};
    return {gs_texrender_get_texture(s->customer_render), width, height};
}

void draw_customer_logo(Source *s, const CustomerFrame &customer, bool staged,
                        const lowerthirds::StageMasks *masks, float opacity,
                        float slide_y)
{
    if (!customer.texture || !customer.width || !customer.height || s->frame.isNull())
        return;
    const auto crop = lowerthirds::crop_box(customer.width, customer.height,
                                             s->customer_crop_x, s->customer_crop_y);
    if (!crop.width || !crop.height)
        return;
    const float max_w = (float)std::min(s->customer_render_width,
        std::max(1, s->frame.width() - 2 * s->effective_padding));
    const float max_h = (float)std::max(1, s->frame.height() - 2 * s->effective_padding);
    if (max_w <= 0.f) return;
    const float slot_x = (float)s->frame.width() - s->effective_padding - max_w;
    const auto fit = lowerthirds::fit_rect((float)crop.width, (float)crop.height,
        max_w, max_h, slot_x, (float)s->effective_padding);
    const float scale = fit.width / crop.width;
    const float x = fit.x;
    const float y = fit.y + slide_y;
    const float u0 = (float)crop.x / customer.width;
    const float uw = (float)crop.width / customer.width;
    float clip_min = u0;
    float clip_max = u0 + uw;
    float translate_x = 0.f;
    if (staged && masks) {
        translate_x = -masks->content_shift;
        const float fraction = std::clamp(
            (masks->content_right * s->frame.width() - x) / fit.width, 0.f, 1.f);
        clip_max = u0 + uw * fraction;
        if (fraction <= 0.f)
            opacity = 0.f;
    }
    gs_matrix_push();
    gs_matrix_translate3f(x + translate_x, y, 0.f);
    gs_matrix_scale3f(scale, scale, 1.f);
    gs_blend_state_push();
    gs_blend_function_separate(GS_BLEND_ONE, GS_BLEND_INVSRCALPHA,
                               GS_BLEND_ONE, GS_BLEND_INVSRCALPHA);
    gs_effect_set_texture(gs_effect_get_param_by_name(s->effect, "image"), customer.texture);
    gs_effect_set_float(gs_effect_get_param_by_name(s->effect, "opacity"), opacity);
    gs_effect_set_float(gs_effect_get_param_by_name(s->effect, "clip_min"), clip_min);
    gs_effect_set_float(gs_effect_get_param_by_name(s->effect, "clip_max"), clip_max);
    gs_effect_set_float(gs_effect_get_param_by_name(s->effect, "premultiplied"), 1.f);
    while (gs_effect_loop(s->effect, "Draw"))
        gs_draw_sprite_subregion(customer.texture, 0, crop.x, crop.y, crop.width, crop.height);
    gs_blend_state_pop();
    gs_matrix_pop();
}

void tick(void *ptr, float seconds)
{
    auto *s = static_cast<Source *>(ptr);
    std::lock_guard<std::mutex> guard(s->mutex);
    const float duration = s->duration_ms / 1000.f;
    const auto easing = s->transition.target_visible ? (lowerthirds::Easing)s->in_easing
                                                      : (lowerthirds::Easing)s->out_easing;
    s->animation_opacity = s->animate ? s->transition.tick(seconds, duration, easing)
                                      : (s->transition.target_visible ? 1.f : 0.f);
    if (!s->animate) {
        s->transition.opacity = s->animation_opacity;
        s->transition.motion = s->animation_opacity;
        s->transition.elapsed = 0.f;
        s->transition.duration = 0.f;
    }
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
    if (!s) return;
    RenderGuard render_guard(s);
    if (!render_guard.entered) return;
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
    const CustomerFrame customer = render_customer_scene(s);
    if (staged) {
        for (auto *texture : s->stage_textures)
            if (!texture) return;
        const auto masks = lowerthirds::staged_masks(s->animation_opacity,
            (float)s->frame.width(), (float)s->stage_divider_anchor, s->transition.motion);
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
            gs_effect_set_float(gs_effect_get_param_by_name(s->effect, "premultiplied"), 0.f);
            while (gs_effect_loop(s->effect, "Draw"))
                gs_draw_sprite(s->stage_textures[index], 0, s->frame.width(), s->frame.height());
            gs_matrix_pop();
        }
        draw_customer_logo(s, customer, true, &masks, s->opacity, 0.f);
        gs_blend_state_pop();
        return;
    }
    const bool sliding = target_visible ? s->entrance == 1 : s->exit == 1;
    const float slide = sliding ? float(s->frame.height()) * (1.f - s->transition.motion) : 0.f;
    gs_matrix_push();
    if (slide) gs_matrix_translate3f(0.f, s->direction == 0 ? -slide : slide, 0.f);
    gs_effect_set_texture(gs_effect_get_param_by_name(s->effect, "image"), s->texture);
    gs_effect_set_float(gs_effect_get_param_by_name(s->effect, "opacity"),
                        s->animation_opacity * s->opacity);
    gs_effect_set_float(gs_effect_get_param_by_name(s->effect, "clip_min"), 0.f);
    gs_effect_set_float(gs_effect_get_param_by_name(s->effect, "clip_max"), 1.f);
    gs_effect_set_float(gs_effect_get_param_by_name(s->effect, "premultiplied"), 0.f);
    gs_blend_state_push();
    gs_blend_function_separate(GS_BLEND_SRCALPHA, GS_BLEND_INVSRCALPHA,
                               GS_BLEND_ONE, GS_BLEND_INVSRCALPHA);
    while (gs_effect_loop(s->effect, "Draw"))
        gs_draw_sprite(s->texture, 0, s->frame.width(), s->frame.height());
    gs_blend_state_pop();
    // The parent matrix already contains the slide translation.
    draw_customer_logo(s, customer, false, nullptr, s->animation_opacity * s->opacity, 0.f);
    gs_matrix_pop();
}

const char *name(void *) { return obs_module_text("SourceName"); }

void defaults(obs_data_t *d)
{
    const auto &p = lowerthirds::presets[0];
    obs_data_set_default_int(d, "preset", 0);
    obs_data_set_default_string(d, "headline", "YOUR HEADLINE");
    obs_data_set_default_string(d, "subtitle", "Name or supporting detail");
    obs_data_set_default_int(d, "content_slot", 1);
    obs_data_set_default_int(d, "active_slot", 1);
    obs_data_set_default_string(d, "font_face", "Arial");
    obs_data_set_default_int(d, "canvas_width", 1920);
    obs_data_set_default_int(d, "canvas_height", 160);
    obs_data_set_default_int(d, "background", p.background);
    obs_data_set_default_int(d, "accent_color", p.accent);
    obs_data_set_default_int(d, "text_color", p.headline);
    obs_data_set_default_int(d, "subtitle_color", p.subtitle);
    obs_data_set_default_int(d, "opacity", p.opacity);
    obs_data_set_default_int(d, "padding", p.padding);
    obs_data_set_default_int(d, "radius", p.radius);
    obs_data_set_default_int(d, "accent_thickness", p.accent_thickness);
    obs_data_set_default_int(d, "accent_gap", p.accent_gap);
    obs_data_set_default_int(d, "own_logo_width", p.own_logo_width);
    obs_data_set_default_int(d, "logo_background", p.logo_background);
    obs_data_set_default_string(d, "customer_scene", "");
    obs_data_set_default_int(d, "customer_logo_width", 180);
    obs_data_set_default_int(d, "customer_crop_x", 0);
    obs_data_set_default_int(d, "customer_crop_y", 0);
    obs_data_set_default_int(d, "headline_size", p.headline_size);
    obs_data_set_default_int(d, "subtitle_size", p.subtitle_size);
    obs_data_set_default_int(d, "weight", 1);
    obs_data_set_default_int(d, "alignment", 0);
    obs_data_set_default_int(d, "duration", 350);
    obs_data_set_default_int(d, "hold", 0);
    obs_data_set_default_int(d, "entrance", 1);
    obs_data_set_default_int(d, "exit", 1);
    obs_data_set_default_int(d, "direction", 0);
    obs_data_set_default_int(d, "in_easing", 0);
    obs_data_set_default_int(d, "out_easing", 0);
    obs_data_set_default_bool(d, "animate", true);
}

bool padding_changed(obs_properties_t *, obs_property_t *, obs_data_t *d);

bool preset_changed(obs_properties_t *, obs_property_t *, obs_data_t *d)
{
    const int index = std::clamp((int)obs_data_get_int(d, "preset"), 0, 15);
    if (!obs_data_has_user_value(d, "applied_preset")) {
        obs_data_set_int(d, "applied_preset", index);
        return false;
    }
    if (!lowerthirds::preset_selection_changed((int)obs_data_get_int(d, "applied_preset"), index))
        return false;
    apply_preset(d, lowerthirds::presets[index]);
    obs_data_set_int(d, "applied_preset", index);
    padding_changed(nullptr, nullptr, d);
    return true;
}

bool padding_changed(obs_properties_t *, obs_property_t *, obs_data_t *d)
{
    const int height = std::clamp((int)obs_data_get_int(d, "canvas_height"), 48, 1080);
    const int width = std::clamp((int)obs_data_get_int(d, "canvas_width"), 240, 3840);
    const int padding = lowerthirds::bounded_padding(width, height,
        (int)obs_data_get_int(d, "padding"),
        std::clamp((int)obs_data_get_int(d, "accent_thickness"), 1, 32),
        std::clamp((int)obs_data_get_int(d, "accent_gap"), 2, 64),
        true);
    if (padding != obs_data_get_int(d, "padding"))
        obs_data_set_int(d, "padding", padding);
    return true;
}

std::string slot_key(int slot, const char *field)
{
    return "slot_" + std::to_string(std::clamp(slot, 1, 10)) + "_" + field;
}

lowerthirds::TextSlots read_slots(obs_data_t *d)
{
    lowerthirds::TextSlots slots;
    slots.active = std::clamp((int)obs_data_get_int(d, "active_slot"), 1, 10);
    for (int slot = 1; slot <= 10; ++slot) {
        const auto h = slot_key(slot, "headline");
        const auto sub = slot_key(slot, "subtitle");
        if (obs_data_has_user_value(d, h.c_str()) || obs_data_has_user_value(d, sub.c_str()))
            slots.store(slot, obs_data_get_string(d, h.c_str()), obs_data_get_string(d, sub.c_str()));
    }
    return slots;
}

void write_slots(obs_data_t *d, const lowerthirds::TextSlots &slots)
{
    for (int slot = 1; slot <= 10; ++slot) {
        const auto h = slot_key(slot, "headline");
        const auto sub = slot_key(slot, "subtitle");
        const auto &value = slots.slots[(size_t)(slot - 1)];
        obs_data_set_string(d, h.c_str(), value.headline.c_str());
        obs_data_set_string(d, sub.c_str(), value.subtitle.c_str());
    }
}

bool slot_changed(obs_properties_t *, obs_property_t *, obs_data_t *d)
{
    auto slots = read_slots(d);
    const int next = std::clamp((int)obs_data_get_int(d, "content_slot"), 1, 10);
    const std::string current_headline = obs_data_get_string(d, "headline");
    const std::string current_subtitle = obs_data_get_string(d, "subtitle");
    if (slots.active == 1 && !slots.slots[0].stored)
        slots.seed_legacy(current_headline, current_subtitle);
    const auto selected = slots.select(next, current_headline, current_subtitle);
    obs_data_set_int(d, "content_slot", slots.active);
    obs_data_set_int(d, "active_slot", slots.active);
    obs_data_set_string(d, "headline", selected.headline.c_str());
    obs_data_set_string(d, "subtitle", selected.subtitle.c_str());
    padding_changed(nullptr, nullptr, d);
    write_slots(d, slots);
    return true;
}

bool text_changed(obs_properties_t *, obs_property_t *, obs_data_t *d)
{
    const int slot = std::clamp((int)obs_data_get_int(d, "content_slot"), 1, 10);
    auto slots = read_slots(d);
    slots.active = slot;
    slots.store(slot, obs_data_get_string(d, "headline"), obs_data_get_string(d, "subtitle"));
    write_slots(d, slots);
    obs_data_set_int(d, "active_slot", slot);
    padding_changed(nullptr, nullptr, d);
    return false;
}

bool enum_scene_name(void *param, obs_source_t *source)
{
    auto *list = static_cast<obs_property_t *>(param);
    obs_property_list_add_string(list, obs_source_get_name(source), obs_source_get_name(source));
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
    auto *slot = obs_properties_add_list(props, "content_slot", "Text set",
                                         OBS_COMBO_TYPE_LIST, OBS_COMBO_FORMAT_INT);
    for (int i = 1; i <= 10; ++i) {
        const std::string label = "Slot " + std::to_string(i);
        obs_property_list_add_int(slot, label.c_str(), i);
    }
    obs_property_set_modified_callback(slot, slot_changed);
    auto *headline = obs_properties_add_text(props, "headline", "Headline", OBS_TEXT_DEFAULT);
    auto *subtitle = obs_properties_add_text(props, "subtitle", "Subtitle", OBS_TEXT_DEFAULT);
    obs_property_set_modified_callback(headline, text_changed);
    obs_property_set_modified_callback(subtitle, text_changed);
    auto *group = obs_properties_create();
    auto *list = obs_properties_add_list(group, "preset", "Preset", OBS_COMBO_TYPE_LIST, OBS_COMBO_FORMAT_INT);
    for (int i = 0; i < (int)lowerthirds::presets.size(); ++i)
        obs_property_list_add_int(list, lowerthirds::presets[i].name, i);
    obs_property_set_modified_callback(list, preset_changed);
    auto *width = obs_properties_add_int(group, "canvas_width", "Width", 240, 3840, 1);
    auto *height = obs_properties_add_int(group, "canvas_height", "Height", 48, 1080, 1);
    obs_property_set_modified_callback(width, padding_changed);
    obs_property_set_modified_callback(height, padding_changed);
    obs_properties_add_group(props, "layout", "Layout / preset", OBS_GROUP_NORMAL, group);

    group = obs_properties_create();
    obs_properties_add_path(group, "logo", "Fixed own logo/image", OBS_PATH_FILE,
                            "Images (*.png *.jpg *.jpeg *.bmp)", nullptr);
    obs_properties_add_int(group, "own_logo_width", "Own logo width", 48, 320, 1);
    obs_properties_add_color_alpha(group, "logo_background", "Own logo area background");
    auto *customer = obs_properties_add_list(group, "customer_scene", "Customer logo scene",
                                              OBS_COMBO_TYPE_LIST, OBS_COMBO_FORMAT_STRING);
    obs_property_list_add_string(customer, "None", "");
    obs_enum_scenes(enum_scene_name, customer);
    obs_properties_add_int(group, "customer_logo_width", "Customer logo width", 48, 480, 1);
    obs_properties_add_int_slider(group, "customer_crop_x", "Customer logo horizontal crop (%)", 0, 45, 1);
    obs_properties_add_int_slider(group, "customer_crop_y", "Customer logo vertical crop (%)", 0, 45, 1);
    obs_properties_add_group(props, "content", "Logos", OBS_GROUP_NORMAL, group);

    group = obs_properties_create();
    auto *padding = obs_properties_add_int(group, "padding", "Padding", 0, 120, 1);
    obs_property_set_modified_callback(padding, padding_changed);
    obs_properties_add_int(group, "radius", "Corner radius", 0, 60, 1);
    obs_properties_add_int(group, "accent_thickness", "Accent thickness", 1, 32, 1);
    obs_properties_add_int(group, "accent_gap", "Accent-to-text gap", 2, 64, 1);
    obs_properties_add_group(props, "geometry", "Geometry", OBS_GROUP_NORMAL, group);

    group = obs_properties_create();
    obs_properties_add_color_alpha(group, "background", "Background color / alpha");
    obs_properties_add_color(group, "accent_color", "Accent");
    obs_properties_add_color(group, "text_color", "Headline color");
    obs_properties_add_color(group, "subtitle_color", "Subtitle color");
    obs_properties_add_int_slider(group, "opacity", "Overall opacity (%)", 0, 100, 1);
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
    const char *easing_names[] = {"Smooth", "Ease In/Out", "Bounce", "Back"};
    auto *in_easing = obs_properties_add_list(group, "in_easing", "IN easing",
                                               OBS_COMBO_TYPE_LIST, OBS_COMBO_FORMAT_INT);
    auto *out_easing = obs_properties_add_list(group, "out_easing", "OUT easing",
                                                OBS_COMBO_TYPE_LIST, OBS_COMBO_FORMAT_INT);
    for (int i = 0; i < 4; ++i) {
        obs_property_list_add_int(in_easing, easing_names[i], i);
        obs_property_list_add_int(out_easing, easing_names[i], i);
    }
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
