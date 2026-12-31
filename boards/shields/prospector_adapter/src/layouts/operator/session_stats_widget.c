/* SPDX-License-Identifier: MIT */
#include <zephyr/kernel.h>
#if IS_ENABLED(CONFIG_PROSPECTOR_OPERATOR_SESSION_STATS)
#include "session_stats_widget.h"
#include "display_colors.h"
#include <fonts.h>
#include <prospector/session_stats.h>
#include <string.h>
#if IS_ENABLED(CONFIG_PROSPECTOR_POWER_STATUS)
#include <prospector/power_status.h>
#endif

/* The balance bar lines up with the WPM meter below, whose bars span x 11 to 269. */
#define STATS_LEFT           11
#define STATS_RIGHT          269
#define STATS_CENTER         ((STATS_LEFT + STATS_RIGHT) / 2)
#define STATS_SIDE_INSET     15 /* Clears the case's rounded top corners. */
#define STATS_SIDE_LEFT      (STATS_LEFT + STATS_SIDE_INSET)
#define STATS_SIDE_RIGHT     (STATS_RIGHT - STATS_SIDE_INSET)
#define STATS_SIDE_LABEL_Y   4
#define STATS_SIDE_BASELINE  23
#define STATS_SIDE_OFFSET    32 /* Speed number, measured from its outer edge. */
#define STATS_COUNT_BASELINE 20
#define STATS_KEYS_BASELINE  31

#define BALANCE_TRACK_Y      36
#define BALANCE_TRACK_WIDTH  (STATS_RIGHT - STATS_LEFT)
#define BALANCE_MARKER_WIDTH 26
#define BALANCE_RANGE        18
#define BALANCE_POLL_MS      200
#define BALANCE_GLIDE_MS     700

static lv_obj_t *avg_label, *avg_value, *count_label, *count_value, *top_label, *top_value;
static lv_obj_t *balance_track, *balance_tick, *balance_marker;
static lv_timer_t *stats_timer, *balance_timer;
static int32_t balance_target;

static lv_obj_t *stats_text(lv_obj_t *parent, const char *text, int x, int y, const lv_font_t *font,
                            uint32_t color) {
    lv_obj_t *label = lv_label_create(parent);
    lv_obj_remove_flag(label, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    lv_label_set_text(label, text);
    lv_obj_set_style_text_font(label, font, 0);
    lv_obj_set_style_text_color(label, lv_color_hex(color), 0);
    lv_obj_set_pos(label, x, y);
    return label;
}

/* Place one line of text by its drawn pixels, so the space a font leaves around its glyphs
 * does not shift it when the digits change. */
static void stats_place(lv_obj_t *label, lv_text_align_t align, int x, int baseline) {
    const lv_font_t *font = lv_obj_get_style_text_font(label, LV_PART_MAIN);
    const char *text = lv_label_get_text(label);
    lv_font_glyph_dsc_t first, last;
    lv_font_get_glyph_dsc(font, &first, text[0], 0);
    lv_font_get_glyph_dsc(font, &last, text[strlen(text) - 1], 0);
    lv_obj_update_layout(label);
    int ink_left = first.ofs_x;
    int ink_right = lv_obj_get_width(label) - (last.adv_w - last.ofs_x - last.box_w);
    int anchor = align == LV_TEXT_ALIGN_LEFT    ? ink_left
                 : align == LV_TEXT_ALIGN_RIGHT ? ink_right
                                                : (ink_left + ink_right) / 2;
    lv_obj_set_pos(label, x - anchor, baseline - (font->line_height - font->base_line));
}

static lv_obj_t *stats_rect(lv_obj_t *parent, int x, int y, int width, int height, uint32_t color) {
    lv_obj_t *rect = lv_obj_create(parent);
    lv_obj_remove_style_all(rect);
    lv_obj_remove_flag(rect, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_pos(rect, x, y);
    lv_obj_set_size(rect, width, height);
    lv_obj_set_style_bg_color(rect, lv_color_hex(color), 0);
    lv_obj_set_style_bg_opa(rect, LV_OPA_COVER, 0);
    return rect;
}

/* LVGL timer callbacks run with the display's LVGL handler, never input events. */
static void session_stats_widget_refresh(lv_timer_t *timer) {
    ARG_UNUSED(timer);
    struct prospector_session_stats stats;
    prospector_session_stats_get(&stats);
    char count[16];
    prospector_session_stats_format_count(stats.key_count, count, sizeof(count));
    /* The large font has no lowercase glyphs. */
    for (char *c = count; *c; c++) {
        if (*c == 'k')
            *c = 'K';
    }
    lv_label_set_text(count_value, count);
    lv_label_set_text_fmt(avg_value, "%u", stats.avg_wpm);
    lv_label_set_text_fmt(top_value, "%u", stats.top_wpm);
    stats_place(avg_value, LV_TEXT_ALIGN_LEFT, STATS_SIDE_LEFT + STATS_SIDE_OFFSET,
                STATS_SIDE_BASELINE);
    stats_place(count_value, LV_TEXT_ALIGN_CENTER, STATS_CENTER, STATS_COUNT_BASELINE);
    stats_place(top_value, LV_TEXT_ALIGN_RIGHT, STATS_SIDE_RIGHT - STATS_SIDE_OFFSET,
                STATS_SIDE_BASELINE);
}

static void balance_set_x(void *marker, int32_t x) { lv_obj_set_x(marker, x); }

static void balance_refresh(lv_timer_t *timer) {
    ARG_UNUSED(timer);
    struct prospector_session_stats stats;
    prospector_session_stats_get(&stats);
    /* The tug is stored per source; mapping at render time follows late side reports. */
    int32_t balance = stats.tug;
#if IS_ENABLED(CONFIG_PROSPECTOR_POWER_STATUS)
    if (prospector_source_for_position(0) == 1)
        balance = -balance;
#endif
    if (balance < -BALANCE_RANGE)
        balance = -BALANCE_RANGE;
    else if (balance > BALANCE_RANGE)
        balance = BALANCE_RANGE;
    int32_t travel = BALANCE_TRACK_WIDTH - BALANCE_MARKER_WIDTH;
    int32_t target = STATS_LEFT + ((balance + BALANCE_RANGE) * travel) / (2 * BALANCE_RANGE);
    if (target == balance_target)
        return;
    balance_target = target;
    /* Starting again from the current position keeps the marker moving when the target
     * changes on the way. */
    lv_anim_t glide;
    lv_anim_init(&glide);
    lv_anim_set_var(&glide, balance_marker);
    lv_anim_set_exec_cb(&glide, balance_set_x);
    lv_anim_set_values(&glide, lv_obj_get_x_aligned(balance_marker), target);
    lv_anim_set_duration(&glide, BALANCE_GLIDE_MS);
    lv_anim_set_path_cb(&glide, lv_anim_path_ease_out);
    lv_anim_start(&glide);
}

void prospector_session_stats_widget_init(lv_obj_t *parent) {
    if (top_label != NULL)
        return;
    avg_label = stats_text(parent, "AVG\nWPM", STATS_SIDE_LEFT, STATS_SIDE_LABEL_Y, &FG_Medium_12,
                           DISPLAY_COLOR_LABEL);
    avg_value = stats_text(parent, "0", 0, 0, &FG_Medium_20, DISPLAY_COLOR_VALUE);
    count_value = stats_text(parent, "0", 0, 0, &FG_Medium_26, DISPLAY_COLOR_VALUE);
    count_label = stats_text(parent, "KEYS", 0, 0, &FG_Medium_12, DISPLAY_COLOR_LABEL);
    stats_place(count_label, LV_TEXT_ALIGN_CENTER, STATS_CENTER, STATS_KEYS_BASELINE);
    top_value = stats_text(parent, "0", 0, 0, &FG_Medium_20, DISPLAY_COLOR_VALUE);
    top_label =
        stats_text(parent, "TOP\nWPM", 0, STATS_SIDE_LABEL_Y, &FG_Medium_12, DISPLAY_COLOR_LABEL);
    lv_obj_set_style_text_align(top_label, LV_TEXT_ALIGN_RIGHT, 0);
    lv_obj_update_layout(top_label);
    lv_obj_set_x(top_label, STATS_SIDE_RIGHT - lv_obj_get_width(top_label));

    /* Key balance: the marker leans toward the half doing the typing. */
    balance_track = stats_rect(parent, STATS_LEFT, BALANCE_TRACK_Y, BALANCE_TRACK_WIDTH, 2,
                               DISPLAY_COLOR_BALANCE_TRACK);
    balance_tick =
        stats_rect(parent, STATS_CENTER - 1, BALANCE_TRACK_Y - 1, 2, 4, DISPLAY_COLOR_BALANCE_TICK);
    balance_target = STATS_CENTER - BALANCE_MARKER_WIDTH / 2;
    balance_marker = stats_rect(parent, balance_target, BALANCE_TRACK_Y - 1, BALANCE_MARKER_WIDTH,
                                4, DISPLAY_COLOR_BALANCE_MARKER);
    session_stats_widget_refresh(NULL);
    stats_timer = lv_timer_create(session_stats_widget_refresh, 1000, NULL);
    balance_timer = lv_timer_create(balance_refresh, BALANCE_POLL_MS, NULL);
}

/* Theme switch: re-apply the stats row colours. */
void prospector_session_stats_widget_apply_palette(void) {
    if (top_label == NULL)
        return;
    lv_obj_set_style_text_color(avg_label, lv_color_hex(DISPLAY_COLOR_LABEL), 0);
    lv_obj_set_style_text_color(top_label, lv_color_hex(DISPLAY_COLOR_LABEL), 0);
    lv_obj_set_style_text_color(count_label, lv_color_hex(DISPLAY_COLOR_LABEL), 0);
    lv_obj_set_style_text_color(avg_value, lv_color_hex(DISPLAY_COLOR_VALUE), 0);
    lv_obj_set_style_text_color(top_value, lv_color_hex(DISPLAY_COLOR_VALUE), 0);
    lv_obj_set_style_text_color(count_value, lv_color_hex(DISPLAY_COLOR_VALUE), 0);
    lv_obj_set_style_bg_color(balance_track, lv_color_hex(DISPLAY_COLOR_BALANCE_TRACK), 0);
    lv_obj_set_style_bg_color(balance_tick, lv_color_hex(DISPLAY_COLOR_BALANCE_TICK), 0);
    lv_obj_set_style_bg_color(balance_marker, lv_color_hex(DISPLAY_COLOR_BALANCE_MARKER), 0);
}
#endif
