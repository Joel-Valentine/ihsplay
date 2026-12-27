#include "stats_panel.h"

#include <SDL.h>
#include <stdlib.h>

#include "app.h"
#include "backend/stream_manager.h"

// The graph covers 10 seconds. Redraw only twice a second, to leave the TV's time to the stream.
enum { SLOT_MS = 100, SLOT_COUNT = 100, SLOTS_PER_SECOND = 10, SLOTS_PER_REDRAW = 5 };
// Frames later than these are visible as a small, or a clear stutter.
enum { LATE_WARN_MS = 10, LATE_BAD_MS = 30, GRAPH_MAX_MS = 60 };

typedef struct slot_t {
    IHS_VideoReceiveStats receive;
    Uint32 duration;
} slot_t;

struct stats_panel_t {
    app_t *app;
    lv_obj_t *root, *summary, *detail, *graph;
    lv_timer_t *timer;
    bool active;
    slot_t slots[SLOT_COUNT];
    // Slots since the panel was shown. The latest is at (total - 1) % SLOT_COUNT.
    unsigned total;
    int32_t baseline;
    Uint32 last_tick;
};

static unsigned slot_count(const stats_panel_t *panel) {
    return SDL_min(panel->total, SLOT_COUNT);
}

/** @param age 0 for the latest slot */
static const slot_t *slot_at(const stats_panel_t *panel, unsigned age) {
    return &panel->slots[(panel->total - 1 - age) % SLOT_COUNT];
}

/** How much later the slowest frame arrived than the quickest one on the graph. */
static int late_ms(const stats_panel_t *panel, const slot_t *slot) {
    return (int) (((int64_t) (slot->receive.maxTransit - panel->baseline) * 1000 + 32768) / 65536);
}

static void draw_graph_cb(lv_event_t *e) {
    const stats_panel_t *panel = lv_event_get_user_data(e);
    lv_draw_ctx_t *ctx = lv_event_get_draw_ctx(e);
    lv_area_t area;
    lv_obj_get_content_coords(lv_event_get_current_target(e), &area);
    lv_coord_t width = lv_area_get_width(&area), height = lv_area_get_height(&area);
    lv_draw_rect_dsc_t dsc;
    lv_draw_rect_dsc_init(&dsc);
    for (unsigned age = 0; age < slot_count(panel); ++age) {
        const slot_t *slot = slot_at(panel, age);
        if (slot->receive.frames == 0 && slot->receive.lost == 0) {
            continue;
        }
        int late = slot->receive.frames ? SDL_clamp(late_ms(panel, slot), 0, GRAPH_MAX_MS) : 0;
        bool bad = slot->receive.lost > 0 || late >= LATE_BAD_MS;
        dsc.bg_color = lv_color_hex(bad ? 0xff5a4f : late >= LATE_WARN_MS ? 0xffc043 : 0x1fa9ff);
        lv_coord_t bar = LV_MAX(LV_DPX(1), (lv_coord_t) (height * late / GRAPH_MAX_MS));
        if (slot->receive.lost > 0) {
            // Lost video always stands out, even if everything else came in time.
            bar = height;
        }
        int column = SLOT_COUNT - 1 - (int) age;
        lv_area_t rect = {
                .x1 = (lv_coord_t) (area.x1 + width * column / SLOT_COUNT),
                .x2 = (lv_coord_t) (area.x1 + width * (column + 1) / SLOT_COUNT - 1),
                .y1 = (lv_coord_t) (area.y2 - bar + 1),
                .y2 = area.y2,
        };
        lv_draw_rect(ctx, &dsc, &rect);
    }
}

static void update(stats_panel_t *panel, const stream_video_stats_t *stats) {
    Uint32 duration = 0;
    uint64_t bytes = 0;
    uint32_t frames = 0, received = 0, lost = 0;
    bool has_frames = false;
    for (unsigned age = 0; age < slot_count(panel); ++age) {
        const slot_t *slot = slot_at(panel, age);
        if (age < SLOTS_PER_SECOND) {
            duration += slot->duration;
            bytes += slot->receive.bytes;
            frames += slot->receive.frames;
        }
        received += slot->receive.received;
        lost += slot->receive.lost;
        if (slot->receive.frames && (!has_frames || slot->receive.minTransit < panel->baseline)) {
            panel->baseline = slot->receive.minTransit;
            has_frames = true;
        }
    }
    int worst = 0;
    for (unsigned age = 0; age < slot_count(panel); ++age) {
        const slot_t *slot = slot_at(panel, age);
        if (slot->receive.frames) worst = SDL_max(worst, late_ms(panel, slot));
    }
    duration = SDL_max(duration, 1);
    // LVGL's own printf has no floats, so split the decimals.
    unsigned fps = (frames * 1000 + duration / 2) / duration;
    unsigned kbps = (unsigned) (bytes * 8 / duration);
    unsigned loss = received + lost ? (unsigned) ((uint64_t) lost * 1000 / (received + lost)) : 0;
    if (lost > 0 && loss == 0) loss = 1;
    lv_label_set_text_fmt(panel->summary, "%u FPS   %u.%u Mbps   %u.%u%% lost", fps, kbps / 1000, kbps % 1000 / 100,
                          loss / 10, loss % 10);
    const char *codec = stats->hevc ? "HEVC" : "H.264";
    if (stats->decode_latency_us >= 0) {
        lv_label_set_text_fmt(panel->detail, "Slowest frame: %d ms late\n%dp %s   TV decode: %d ms", worst,
                              stats->height, codec, (stats->decode_latency_us + 500) / 1000);
    } else {
        lv_label_set_text_fmt(panel->detail, "Slowest frame: %d ms late\n%dp %s", worst, stats->height, codec);
    }
    lv_obj_invalidate(panel->graph);
}

static void tick_cb(lv_timer_t *timer) {
    stats_panel_t *panel = timer->user_data;
    stream_manager_t *manager = panel->app->stream_manager;
    bool active = stream_manager_is_stats_shown(manager);
    if (!active) {
        if (panel->active) {
            panel->active = false;
            lv_obj_add_flag(panel->root, LV_OBJ_FLAG_HIDDEN);
        }
        return;
    }
    stream_video_stats_t stats;
    if (!stream_manager_take_video_stats(manager, &stats)) {
        return;
    }
    Uint32 now = SDL_GetTicks();
    if (!panel->active) {
        // These cover all the time the panel was hidden, so start with the next ones.
        panel->active = true;
        panel->total = 0;
        panel->last_tick = now;
        lv_label_set_text_static(panel->summary, "Measuring...");
        lv_label_set_text_static(panel->detail, "\n");
        return;
    }
    // The menu and keyboard use the same corner. Keep measuring behind them.
    if (stream_manager_is_overlay_opened(manager)) {
        lv_obj_add_flag(panel->root, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_clear_flag(panel->root, LV_OBJ_FLAG_HIDDEN);
    }
    slot_t *slot = &panel->slots[panel->total++ % SLOT_COUNT];
    slot->receive = stats.receive;
    slot->duration = now - panel->last_tick;
    panel->last_tick = now;
    if (panel->total % SLOTS_PER_REDRAW == 0) {
        update(panel, &stats);
    }
}

stats_panel_t *stats_panel_create(app_t *app, lv_obj_t *parent, const lv_font_t *font) {
    stats_panel_t *panel = calloc(1, sizeof(stats_panel_t));
    panel->app = app;

    lv_obj_t *root = panel->root = lv_obj_create(parent);
    lv_obj_remove_style_all(root);
    lv_obj_set_size(root, LV_DPX(264), LV_SIZE_CONTENT);
    lv_obj_align(root, LV_ALIGN_BOTTOM_LEFT, LV_DPX(12), -LV_DPX(12));
    lv_obj_set_style_bg_color(root, lv_color_hex(0x111a24), 0);
    lv_obj_set_style_bg_opa(root, LV_OPA_80, 0);
    lv_obj_set_style_radius(root, LV_DPX(4), 0);
    lv_obj_set_style_pad_all(root, LV_DPX(8), 0);
    lv_obj_set_style_pad_row(root, LV_DPX(4), 0);
    lv_obj_set_style_text_color(root, lv_color_white(), 0);
    if (font) lv_obj_set_style_text_font(root, font, 0);
    lv_obj_set_flex_flow(root, LV_FLEX_FLOW_COLUMN);
    // Clicks belong to the game below.
    lv_obj_clear_flag(root, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(root, LV_OBJ_FLAG_HIDDEN);

    panel->summary = lv_label_create(root);
    lv_obj_t *graph = panel->graph = lv_obj_create(root);
    lv_obj_remove_style_all(graph);
    lv_obj_set_size(graph, LV_PCT(100), LV_DPX(36));
    lv_obj_clear_flag(graph, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_event_cb(graph, draw_graph_cb, LV_EVENT_DRAW_MAIN, panel);
    panel->detail = lv_label_create(root);

    panel->timer = lv_timer_create(tick_cb, SLOT_MS, panel);
    return panel;
}

void stats_panel_destroy(stats_panel_t *panel) {
    lv_timer_del(panel->timer);
    lv_obj_del(panel->root);
    free(panel);
}
