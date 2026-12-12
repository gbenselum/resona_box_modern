/*
 * Stage UI view models and renderers for Resona Box (320x172, 1.7" screen).
 * Zero scale-1 text: all text is scale 2 (14px) or larger, paired with crisp symbols.
 * GPL-3.0 licensed.
 */
#ifndef STAGE_UI_VIEWS_H
#define STAGE_UI_VIEWS_H

#include <stdbool.h>
#include <stdint.h>
#include "ui_gfx.h"

#define UI_MAX_CHAIN     5
#define UI_MAX_ROWS      16
#define UI_EQ_BANDS      5
#define UI_EDITOR_ROWS   2
#define UI_LIST_ROWS     3

typedef enum {
    VIEW_HOME = 0,
    VIEW_EDITOR,
    VIEW_GLOBAL_EQ,
    VIEW_SETTINGS,
    VIEW_PICKER,
} ui_view_t;

typedef enum {
    HOME_FOCUS_PRESET = 0,
    HOME_FOCUS_VOL,
    HOME_FOCUS_FX,
    HOME_FOCUS_SYS,
    HOME_FOCUS_CHAIN0, /* + 0..4 for factory chain, or RPK carousel */
} home_focus_t;

typedef enum {
    ED_FOCUS_BLOCK = 0,
    ED_FOCUS_STATE,
    ED_FOCUS_MODEL,
    ED_FOCUS_PARAM,
} editor_focus_t;

typedef struct {
    const char *label;
    const char *value;
    int16_t permille;     /* 0..1000 for bar, -1 none, -2 toggle OFF, -3 toggle ON */
    int16_t bipolar;      /* -1000..1000 when is_bipolar */
    bool is_bipolar;
    bool is_mutable;
    bool is_mapped;
    bool is_active_badge;
} ui_row_t;

typedef struct {
    const char *label;
    const char *value;
    const char *unit;
    int16_t permille;
    bool is_mapped;
    bool is_toggle;
    bool toggle_on;
    bool has_custom_ui;
} ui_rpk_tile_t;

typedef struct {
    uint32_t engine;
    const char *short_name;
    const char *model_tag;
    bool enabled;
    bool tripped;
    bool is_rpk;
} ui_chain_block_t;

typedef struct {
    ui_view_t view;

    /* Meters */
    uint8_t in_level;
    uint8_t in_peak;
    uint8_t out_level;
    uint8_t out_peak;

    /* Global status */
    uint8_t master_volume;
    bool bypass;
    bool global_eq_enabled;

    /* Home state */
    uint8_t home_focus;
    uint8_t active_chain_idx; /* which block the 1-block carousel displays (0..chain_count-1) */
    int preset_index;         /* 0..49, -1 if none */
    const char *preset_name;
    bool preset_browse;
    bool preset_save;
    bool preset_conflict;
    bool reorder_mode;
    bool editing;

    /* Factory chain blocks */
    uint8_t chain_count;
    ui_chain_block_t chain[UI_MAX_CHAIN];

    /* Single-RPK carousel (1 big card at a time) */
    bool single_rpk;
    ui_rpk_tile_t rpk_card;
    uint32_t rpk_index;
    uint32_t rpk_total;

    /* Editor state */
    uint8_t ed_block_index;
    uint8_t ed_block_count;
    uint32_t ed_engine;
    const char *ed_title;
    bool ed_enabled;
    bool ed_has_selector;
    bool ed_selector_is_model;
    const char *ed_selector_text;
    const char *ed_selector_counter;
    editor_focus_t ed_focus;

    /* Shared list rows (Editor / Settings / Picker) */
    const char *list_title;
    const ui_row_t *rows;
    uint8_t row_count;
    uint8_t selected_row;
    uint32_t page;
    uint32_t page_count;
    uint8_t total_items;
    uint8_t abs_selected;

    /* Global EQ */
    uint8_t eq_selected; /* 0 = ON/OFF, 1..5 = bands, 6 = level */
    int8_t eq_bands[UI_EQ_BANDS];
    int8_t eq_level;
    uint8_t eq_mapped_col;

    /* Overlays */
    bool popup_active;
    bool popup_is_vol;
    const char *popup_title;
    const char *popup_value;
    int16_t popup_permille;
    uint16_t popup_accent;

    bool saved_overlay;
    int saved_slot;

    const char *toast_title;
    const char *toast_msg;
    uint16_t toast_accent;
} ui_state_t;

uint16_t ui_engine_color(uint32_t engine, bool is_rpk);
uint16_t ui_engine_bg(uint32_t engine, bool is_rpk);

void ui_render_all(const ui_canvas_t *c, const ui_state_t *s);
void ui_render_meters_strip(const ui_canvas_t *c, const ui_state_t *s);
void ui_render_saved_overlay(const ui_canvas_t *c, int slot);
void ui_render_loading(const ui_canvas_t *c, const char *title, const char *sub, uint32_t anim_ms);
void ui_render_error_screen(const ui_canvas_t *c, const char *title, const char *detail);
void ui_render_splash(const ui_canvas_t *c, const char *version, uint32_t elapsed_ms, uint32_t duration_ms);

#endif /* STAGE_UI_VIEWS_H */
