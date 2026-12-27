#include "stats_panel.h"

#include <SDL.h>
#include <stdlib.h>
#include <string.h>

#include "app.h"
#include "backend/stream_manager.h"

// The graph covers 10 seconds. Redraw only twice a second, to leave the TV's time to the stream.
enum { SLOT_MS = 100, SLOT_COUNT = 100, SLOTS_PER_SECOND = 10, SLOTS_PER_REDRAW = 5 };
// Frames later than these are visible as a small, or a clear stutter.
enum { LATE_WARN_MS = 10, LATE_BAD_MS = 30, GRAPH_MAX_MS = 60 };

typedef struct slot_t {
    IHS_VideoReceiveStats receive;
    Uint32 duration;
    // Only valid if there were frames
    int late;
} slot_t;

struct stats_panel_t {
    app_t *app;
    lv_obj_t *root, *summary, *detail, *source, *graph;
    lv_timer_t *timer;
    bool active;
    slot_t slots[SLOT_COUNT];
    // Slots since the panel was shown. The latest is at (total - 1) % SLOT_COUNT.
    unsigned total;
    unsigned recoveries;
    // Last measured values in milliseconds, or -1
    int ping, input_delay;
    Uint32 last_tick;
};

static unsigned slot_count(const stats_panel_t *panel) {
    return SDL_min(panel->total, SLOT_COUNT);
}

/** @param age 0 for the latest slot */
static const slot_t *slot_at(const stats_panel_t *panel, unsigned age) {
    return &panel->slots[(panel->total - 1 - age) % SLOT_COUNT];
}

/**
 * How much later the slowest frame of the latest slot arrived than the quickest one of the last 10 seconds.
 * Only ever compared with the past, so a bar on the graph never changes after it appeared.
 */
static int latest_late_ms(const stats_panel_t *panel) {
    const slot_t *latest = slot_at(panel, 0);
    int32_t quickest = latest->receive.minTransit;
    for (unsigned age = 1; age < slot_count(panel); ++age) {
        const slot_t *slot = slot_at(panel, age);
        if (slot->receive.frames) quickest = SDL_min(quickest, slot->receive.minTransit);
    }
    return (int) (((int64_t) (latest->receive.maxTransit - quickest) * 1000 + 32768) / 65536);
}

static int to_ms(uint64_t ticks) {
    return (int) ((ticks * 1000 + 32768) / 65536);
}

static void format_ms(char *text, size_t size, int ms) {
    if (ms >= 0) {
        SDL_snprintf(text, size, "%d ms", ms);
    } else {
        SDL_strlcpy(text, "?", size);
    }
}

static void draw_graph_cb(lv_event_t *e) {
    const stats_panel_t *panel = lv_event_get_user_data(e);
    lv_draw_ctx_t *ctx = lv_event_get_draw_ctx(e);
    lv_area_t area;
    lv_obj_get_content_coords(lv_event_get_current_target(e), &area);
    lv_coord_t width = lv_area_get_width(&area), height = lv_area_get_height(&area);
    lv_draw_rect_dsc_t dsc;
    lv_draw_rect_dsc_init(&dsc);
    // Lines where the colors change
    dsc.bg_color = lv_color_white();
    dsc.bg_opa = LV_OPA_30;
    const int lines[] = {LATE_WARN_MS, LATE_BAD_MS};
    for (int i = 0; i < 2; ++i) {
        lv_coord_t y = (lv_coord_t) (area.y2 - height * lines[i] / GRAPH_MAX_MS);
        lv_area_t line = {.x1 = area.x1, .x2 = area.x2, .y1 = y, .y2 = y};
        lv_draw_rect(ctx, &dsc, &line);
    }
    dsc.bg_opa = LV_OPA_COVER;
    for (unsigned age = 0; age < slot_count(panel); ++age) {
        const slot_t *slot = slot_at(panel, age);
        if (slot->receive.frames == 0 && slot->receive.lost == 0) {
            continue;
        }
        int late = slot->receive.frames ? SDL_min(slot->late, GRAPH_MAX_MS) : 0;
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
    uint32_t pings = 0, inputs = 0;
    uint64_t ping_sum = 0, input_sum = 0;
    int worst = 0;
    uint32_t source_gap = 0;
    for (unsigned age = 0; age < slot_count(panel); ++age) {
        const slot_t *slot = slot_at(panel, age);
        if (age < SLOTS_PER_SECOND) {
            duration += slot->duration;
            bytes += slot->receive.bytes;
            frames += slot->receive.frames;
        }
        if (age < SLOTS_PER_SECOND && slot->receive.pings) {
            pings++;
            ping_sum += slot->receive.minPing;
        }
        // Mouse movements are rare, so look further back.
        if (age < 3 * SLOTS_PER_SECOND && slot->receive.inputs) {
            inputs++;
            input_sum += slot->receive.minInputDelay;
        }
        received += slot->receive.received;
        lost += slot->receive.lost;
        source_gap = SDL_max(source_gap, slot->receive.maxSourceGap);
        if (slot->receive.frames) worst = SDL_max(worst, slot->late);
    }
    duration = SDL_max(duration, 1);
    // LVGL's own printf has no floats, so split the decimals.
    unsigned fps = (frames * 1000 + duration / 2) / duration;
    unsigned kbps = (unsigned) (bytes * 8 / duration);
    unsigned loss = received + lost ? (unsigned) ((uint64_t) lost * 1000 / (received + lost)) : 0;
    if (lost > 0 && loss == 0) loss = 1;
    lv_label_set_text_fmt(panel->summary, "%u FPS   %u.%u Mbps   %u.%u%% lost", fps, kbps / 1000, kbps % 1000 / 100,
                          loss / 10, loss % 10);
    if (pings) panel->ping = to_ms(ping_sum / pings);
    panel->input_delay = inputs ? to_ms(input_sum / inputs) : -1;
    int decode = stats->decode_latency_us >= 0 ? (stats->decode_latency_us + 500) / 1000 : -1;

    char decode_text[16], ping_text[16], target_text[24], delay_text[48];
    format_ms(decode_text, sizeof(decode_text), decode);
    format_ms(ping_text, sizeof(ping_text), panel->ping);
    if (stats->source.targetBitrateKbps > 0) {
        SDL_snprintf(target_text, sizeof(target_text), "%d Mbps", (stats->source.targetBitrateKbps + 500) / 1000);
    } else {
        SDL_strlcpy(target_text, "?", sizeof(target_text));
    }
    if (panel->input_delay >= 0) {
        // Measured up to the frame's arrival, so the decoder comes on top.
        SDL_snprintf(delay_text, sizeof(delay_text), "Mouse delay: %d ms", panel->input_delay + SDL_max(decode, 0));
    } else if (panel->ping >= 0 && decode >= 0) {
        // The host's part is unknown.
        SDL_snprintf(delay_text, sizeof(delay_text), "Delay: over %d ms", panel->ping + decode);
    } else {
        SDL_strlcpy(delay_text, "Delay: ?", sizeof(delay_text));
    }
    lv_label_set_text_fmt(panel->detail, "Slowest frame: %d ms late\nPC gap: %d ms   Repairs: %u\n%dp %s   TV decode: %s\n"
                                         "Ping: %s   Target: %s\n%s", worst, to_ms(source_gap), panel->recoveries,
                          stats->height, stats->hevc ? "HEVC" : "H.264",
                          decode_text, ping_text, target_text, delay_text);
    if (strcmp(lv_label_get_text(panel->source), stats->source.encoder) != 0) {
        lv_label_set_text(panel->source, stats->source.encoder);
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
        panel->recoveries = 0;
        panel->ping = -1;
        panel->last_tick = now;
        lv_label_set_text_static(panel->summary, "Measuring...");
        lv_label_set_text_static(panel->detail, "\n\n\n\n");
        lv_label_set_text_static(panel->source, "");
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
    panel->recoveries += stats.receive.recoveries;
    slot->duration = now - panel->last_tick;
    panel->last_tick = now;
    if (slot->receive.frames) slot->late = latest_late_ms(panel);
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
    panel->source = lv_label_create(root);
    lv_obj_set_width(panel->source, LV_PCT(100));
    lv_label_set_long_mode(panel->source, LV_LABEL_LONG_WRAP);

    panel->timer = lv_timer_create(tick_cb, SLOT_MS, panel);
    return panel;
}

void stats_panel_destroy(stats_panel_t *panel) {
    lv_timer_del(panel->timer);
    lv_obj_del(panel->root);
    free(panel);
}
