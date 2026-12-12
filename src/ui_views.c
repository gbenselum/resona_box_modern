/*
 * Stage UI views renderer for Resona Box (320x172, 1.7" screen).
 * Designed strictly for small-screen legibility:
 *   - ZERO scale-1 text anywhere (minimum 14px tall scale-2, hero values 21-28px).
 *   - Common symbols (power, speaker, swap, gear, arrows) instead of word clutter.
 *   - Single-block carousel on Home with < > arrows, block counter, and chain dots.
 * GPL-3.0 licensed.
 */
#include "ui_views.h"
#include "ui_theme.h"

#include <resona/libc.h>
#include <resona/platform.h>

uint16_t ui_engine_color(uint32_t engine, bool is_rpk)
{
    if (is_rpk) return COL_ENG_RPK;
    switch (engine) {
    case RESONA_ENGINE_GATE: return COL_ENG_GATE;
    case RESONA_ENGINE_COMP: return COL_ENG_COMP;
    case RESONA_ENGINE_AMP:  return COL_ENG_AMP;
    case RESONA_ENGINE_NAM:  return COL_ENG_NAM;
    case RESONA_ENGINE_CAB:  return COL_ENG_CAB;
    default:                 return COL_CYAN;
    }
}

uint16_t ui_engine_bg(uint32_t engine, bool is_rpk)
{
    if (is_rpk) return COL_ENG_RPK_BG;
    switch (engine) {
    case RESONA_ENGINE_GATE: return COL_ENG_GATE_BG;
    case RESONA_ENGINE_COMP: return COL_ENG_COMP_BG;
    case RESONA_ENGINE_AMP:  return COL_ENG_AMP_BG;
    case RESONA_ENGINE_NAM:  return COL_ENG_NAM_BG;
    case RESONA_ENGINE_CAB:  return COL_ENG_CAB_BG;
    default:                 return COL_SURFACE;
    }
}

static void draw_page_dots(const ui_canvas_t *c, int cx, int y, uint32_t page, uint32_t count)
{
    uint32_t i;
    int total_w, start_x;
    if (count <= 1) return;
    if (count > 10) count = 10;
    total_w = (int)count * 14 - 6;
    start_x = cx - total_w / 2;
    for (i = 0; i < count; ++i) {
        if (i == page) {
            gfx_rrect_fill(c, start_x + (int)i * 14 - 2, y, 12, 5, 2, COL_CYAN);
        } else {
            gfx_rrect_fill(c, start_x + (int)i * 14 + 1, y + 1, 6, 4, 1, COL_BORDER);
        }
    }
}

/* ---- Fine Vertical Edge Meters: OUTPUT on left (x=2), INPUT on right (x=314) ---- */
void ui_render_meters_strip(const ui_canvas_t *c, const ui_state_t *s)
{
    gfx_rect(c, 2, 56, 4, 92, COL_BG);
    gfx_vmeter(c, 2, 56, 4, 92, s->out_level, s->out_peak);
    gfx_rect(c, 314, 56, 4, 92, COL_BG);
    gfx_vmeter(c, 314, 56, 4, 92, s->in_level, s->in_peak);
}

/* Word-wrap a preset name onto up to 2 spacious Scale-2 lines (or Scale-3 if short). */
static void draw_preset_name_2line(const ui_canvas_t *c, int x, int y_top, int h,
                                   int max_w, const char *name, uint16_t col)
{
    char line1[20], line2[20];
    int step = 11; /* 5*2 + 1 */
    int max_chars = (max_w + 1) / step;
    size_t len;

    if (!name || !name[0]) name = "INIT";
    len = strlen(name);
    if (max_chars > 18) max_chars = 18;

    /* Short single-word names render HUGE at Scale 3 (21px tall!) */
    if (gfx_text_width(name, 3, 2) <= max_w) {
        gfx_text(c, x, y_top + (h - 21) / 2, name, col, 3, 2);
        return;
    }

    if ((int)len <= max_chars) {
        const char *sp = NULL;
        if (len >= 8) {
            for (const char *p = name; *p; ++p) {
                if (*p == ' ') { sp = p; break; }
            }
        }
        if (!sp) {
            gfx_text(c, x, y_top + (h - 14) / 2, name, col, 2, 1);
            return;
        }
        {
            size_t n1 = (size_t)(sp - name);
            if (n1 >= sizeof(line1)) n1 = sizeof(line1) - 1;
            memcpy(line1, name, n1);
            line1[n1] = '\0';
            while (*sp == ' ') ++sp;
            strncpy(line2, sp, sizeof(line2) - 1);
            line2[sizeof(line2) - 1] = '\0';
            gfx_text_trunc(c, x, y_top + 5, max_w, line1, col, 2, 1);
            gfx_text_trunc(c, x, y_top + 26, max_w, line2, col, 2, 1);
            return;
        }
    }

    {
        int split = max_chars;
        for (int i = max_chars; i > 0; --i) {
            if (name[i] == ' ') { split = i; break; }
        }
        if (split >= (int)sizeof(line1)) split = (int)sizeof(line1) - 1;
        memcpy(line1, name, (size_t)split);
        line1[split] = '\0';
        {
            const char *rest = name + split;
            while (*rest == ' ') ++rest;
            strncpy(line2, rest, sizeof(line2) - 1);
            line2[sizeof(line2) - 1] = '\0';
        }
        gfx_text_trunc(c, x, y_top + 5, max_w, line1, col, 2, 1);
        gfx_text_trunc(c, x, y_top + 26, max_w, line2, col, 2, 1);
    }
}

/* ---- HOME VIEW: Top Preset + Icon Bar, Center 1-Block Carousel, Bottom Chain Dots ---- */
static void render_home(const ui_canvas_t *c, const ui_state_t *s)
{
    char num_str[8];
    bool pre_sel = (s->home_focus == HOME_FOCUS_PRESET);
    bool pre_act = s->preset_browse || s->preset_save;
    uint16_t pre_bg = COL_SURFACE;
    uint16_t pre_bd = COL_BORDER;
    uint16_t pre_fg = COL_INK;

    if (s->preset_index >= 0 && s->preset_index < 50) {
        snprintf(num_str, sizeof(num_str), "%02d", s->preset_index + 1);
    } else {
        snprintf(num_str, sizeof(num_str), "--");
    }

    if (s->preset_save) {
        pre_bg = s->preset_conflict ? COL_DANGER_BG : COL_OK_BG;
        pre_bd = s->preset_conflict ? COL_RED : COL_GREEN;
        pre_fg = pre_bd;
    } else if (s->preset_browse) {
        pre_bg = COL_EDIT_BG;
        pre_bd = COL_AMBER;
        pre_fg = COL_INK;
    } else if (pre_sel) {
        pre_bg = COL_FOCUS_BG;
        pre_bd = COL_FOCUS;
        pre_fg = COL_FOCUS;
    }

    /* 1. Unified Rounded Preset Card: Number + 2-Line Name (x=4, y=2, w=198, h=46, r=12) */
    gfx_rrect_fill(c, 4, 2, 198, 46, 12, pre_bg);
    gfx_rrect_outline(c, 4, 2, 198, 46, 12, (pre_sel || pre_act) ? 2 : 1, pre_bd);
    gfx_hero_digits_center(c, 36, 11, num_str, pre_fg);
    gfx_vline(c, 66, 9, 32, (pre_sel || pre_act) ? pre_bd : COL_BORDER);
    {
        const char *pname = (s->preset_name && s->preset_name[0]) ? s->preset_name : "INIT";
        uint16_t ncol = s->preset_save ? pre_bd : COL_INK;
        if (s->preset_save && s->preset_conflict) pname = "REPLACE?";
        else if (s->bypass) { pname = "BYPASS"; ncol = COL_RED; }
        draw_preset_name_2line(c, 74, 2, 46, 122, pname, ncol);
    }

    /* Fine vertical edge meters: OUTPUT on left, INPUT on right */
    ui_render_meters_strip(c, s);

    /* 2. Top-Right 3 Enlarged Rounded Symbol Buttons (w=34, h=46, r=10): Speaker, Swap, Gear */
    {
        bool vol_sel = (s->home_focus == HOME_FOCUS_VOL);
        bool vol_ed = vol_sel && s->editing;
        bool fx_sel = (s->home_focus == HOME_FOCUS_FX);
        bool sys_sel = (s->home_focus == HOME_FOCUS_SYS);

        /* Speaker (x=206, y=2, w=34, h=46) */
        uint16_t vbg = vol_ed ? COL_EDIT_BG : (vol_sel ? COL_FOCUS_BG : COL_SURFACE);
        uint16_t vbd = vol_ed ? COL_AMBER : (vol_sel ? COL_FOCUS : COL_BORDER);
        uint16_t vfg = vol_ed ? COL_AMBER : (vol_sel ? COL_FOCUS : COL_INK);
        gfx_rrect_fill(c, 206, 2, 34, 46, 10, vbg);
        gfx_rrect_outline(c, 206, 2, 34, 46, 10, vol_sel ? 2 : 1, vbd);
        gfx_icon_speaker(c, 212, 15, vfg);

        /* Swap Arrows (x=243, y=2, w=34, h=46) */
        uint16_t fbg = fx_sel ? COL_FOCUS_BG : COL_SURFACE;
        uint16_t fbd = fx_sel ? COL_FOCUS : COL_BORDER;
        uint16_t ffg = fx_sel ? COL_FOCUS : COL_SILVER;
        gfx_rrect_fill(c, 243, 2, 34, 46, 10, fbg);
        gfx_rrect_outline(c, 243, 2, 34, 46, 10, fx_sel ? 2 : 1, fbd);
        gfx_icon_swap(c, 249, 15, ffg);

        /* Gear (x=280, y=2, w=34, h=46, r=12 to match right physical corner) */
        uint16_t sbg = sys_sel ? COL_FOCUS_BG : COL_SURFACE;
        uint16_t sbd = sys_sel ? COL_FOCUS : (s->global_eq_enabled ? COL_CYAN : COL_BORDER);
        uint16_t sfg = sys_sel ? COL_FOCUS : COL_SILVER;
        gfx_rrect_fill(c, 280, 2, 34, 46, 12, sbg);
        gfx_rrect_outline(c, 280, 2, 34, 46, 12, sys_sel ? 2 : 1, sbd);
        gfx_icon_gear(c, 297, 25, sfg, sbg);
        if (s->global_eq_enabled) {
            gfx_icon_circle_fill(c, 305, 11, 3, COL_CYAN);
        }
    }

    /* 4. Center Hero 1-Block Carousel (y=54..150, h=96 — 4px given to top bar!) */
    if (s->single_rpk) {
        bool card_sel = (s->home_focus == HOME_FOCUS_CHAIN0);
        bool card_ed = card_sel && s->editing;
        bool has_prev = s->rpk_index > 0;
        bool has_next = (s->rpk_index + 1U) < s->rpk_total;
        uint16_t bg = card_ed ? COL_EDIT_BG : (card_sel ? COL_FOCUS_BG : COL_SURFACE);
        uint16_t bd = card_ed ? COL_AMBER : (card_sel ? COL_FOCUS : COL_BORDER);
        const ui_rpk_tile_t *t = &s->rpk_card;
        char cnt[12];

        gfx_icon_arrow_left_lg(c, 13, 92, has_prev ? (card_sel ? COL_FOCUS : COL_SILVER) : COL_TRACK);
        gfx_icon_arrow_right_lg(c, 295, 92, has_next ? (card_sel ? COL_FOCUS : COL_SILVER) : COL_TRACK);

        gfx_rrect_fill(c, 34, 54, 252, 96, 6, bg);
        gfx_rrect_outline(c, 34, 54, 252, 96, 6, card_sel ? 2 : 1, bd);

        snprintf(cnt, sizeof(cnt), "%u/%u", (unsigned)s->rpk_index + 1U, (unsigned)s->rpk_total);
        gfx_text_right(c, 274, 62, cnt, COL_SILVER, 2, 1);

        if (t->is_toggle) {
            gfx_icon_power(c, 58, 72, t->toggle_on ? COL_GREEN : COL_MUTED, bg);
            gfx_text_center(c, 160, t->has_custom_ui ? 78 : 84, t->toggle_on ? "ON" : "OFF",
                            t->toggle_on ? COL_GREEN : COL_MUTED, 5, 3);
            if (t->has_custom_ui) {
                gfx_text_center(c, 160, 126, "UI", COL_CYAN, 2, 1);
            }
        } else {
            gfx_text_trunc(c, 46, 62, 168, t->label ? t->label : "", COL_SILVER, 2, 1);
            if (t->is_mapped) {
                gfx_icon_circle_fill(c, 218, 69, 5, COL_RED);
            }
            {
                int vsc = 4;
                int vsp;
                while (vsc > 2 && gfx_text_width(t->value, vsc, vsc >= 4 ? 3 : 2) > 224) --vsc;
                vsp = vsc >= 4 ? 3 : (vsc == 3 ? 2 : 1);
                gfx_text_center(c, 160, 84 + (34 - 7 * vsc) / 2, t->value ? t->value : "",
                                card_ed ? COL_AMBER : COL_INK, vsc, vsp);
            }
            if (t->permille >= 0) {
                gfx_bar(c, 46, 128, 228, 12, t->permille, card_ed ? COL_AMBER : COL_CYAN, COL_TRACK);
            }
        }
        draw_page_dots(c, UI_W / 2, 158, s->rpk_index, s->rpk_total);
    } else if (s->chain_count == 0) {
        gfx_rrect_fill(c, 34, 54, 252, 96, 6, COL_SURFACE_DIM);
        gfx_rrect_outline(c, 34, 54, 252, 96, 6, 1, COL_BORDER);
        gfx_text_center(c, UI_W / 2, 92, "EMPTY", COL_MUTED, 3, 2);
    } else {
        uint8_t idx = s->active_chain_idx < s->chain_count ? s->active_chain_idx : 0;
        const ui_chain_block_t *b = &s->chain[idx];
        bool card_sel = (s->home_focus >= HOME_FOCUS_CHAIN0);
        bool on = b->enabled && !s->bypass;
        uint16_t accent = ui_engine_color(b->engine, b->is_rpk);
        uint16_t card_bg = on ? ui_engine_bg(b->engine, b->is_rpk) : COL_SURFACE_DIM;
        uint16_t border = card_sel ? (s->reorder_mode ? COL_AMBER : COL_FOCUS) : (on ? accent : COL_BORDER);
        bool has_prev = idx > 0;
        bool has_next = (idx + 1U) < s->chain_count;
        char cnt[8];

        /* Big Left / Right Navigation Arrows (tucked cleanly inside the edge meters) */
        gfx_icon_arrow_left_lg(c, 13, 92,
            has_prev ? (s->reorder_mode ? COL_AMBER : (card_sel ? COL_FOCUS : COL_SILVER)) : COL_TRACK);
        gfx_icon_arrow_right_lg(c, 295, 92,
            has_next ? (s->reorder_mode ? COL_AMBER : (card_sel ? COL_FOCUS : COL_SILVER)) : COL_TRACK);

        /* Huge Center Current Block Card (x=34, y=54, w=252, h=96) */
        gfx_rrect_fill(c, 34, 54, 252, 96, 6, card_bg);
        gfx_rrect_outline(c, 34, 54, 252, 96, 6, card_sel ? 2 : 1, border);
        /* Flush colored top bar inside card */
        gfx_rrect_fill(c, 40, 58, 240, 5, 2, on ? accent : COL_TRACK);

        /* Row 1: Power icon (left), Block Name Scale 3 (center), 3/5 counter (right) */
        gfx_icon_power(c, 56, 80, on ? accent : COL_MUTED, card_bg);

        {
            const char *nm = b->short_name ? b->short_name : "FX";
            int sc = gfx_text_width(nm, 3, 2) <= 164 ? 3 : 2;
            gfx_text_center(c, 160, sc == 3 ? 70 : 74, nm,
                            on ? COL_INK : COL_MUTED, sc, sc == 3 ? 2 : 1);
        }

        snprintf(cnt, sizeof(cnt), "%u/%u", (unsigned)idx + 1U, (unsigned)s->chain_count);
        gfx_text_right(c, 274, 73, cnt, card_sel ? (on ? accent : COL_FOCUS) : COL_SILVER, 2, 1);

        /* Subtle divider between block name and what the block has */
        gfx_hline(c, 46, 100, 228, on ? accent : COL_BORDER);

        /* Row 2: What the block has (model / mode / key setting) in Scale 2 */
        if (b->tripped) {
            gfx_text_center(c, 160, 114, "! CPU !", COL_RED, 2, 1);
        } else if (b->model_tag && b->model_tag[0]) {
            int tw = gfx_text_width(b->model_tag, 2, 1);
            uint16_t sub_col = on ? COL_INK : COL_SILVER;
            if (tw <= 228) {
                gfx_text_center(c, 160, 114, b->model_tag, sub_col, 2, 1);
            } else {
                gfx_text_trunc(c, 46, 114, 228, b->model_tag, sub_col, 2, 1);
            }
        } else {
            gfx_text_center(c, 160, 114, on ? "ON" : "OFF", on ? accent : COL_MUTED, 2, 1);
        }

        /* 5. Bottom Chain Indicator Pills (5 color-coded pills, active one is larger) */
        {
            uint8_t i;
            int total_w = (int)s->chain_count * 38 - 10;
            int sx = (UI_W - total_w) / 2;
            for (i = 0; i < s->chain_count; ++i) {
                bool bi_on = s->chain[i].enabled && !s->bypass;
                bool is_cur = (i == idx);
                uint16_t bcol = ui_engine_color(s->chain[i].engine, s->chain[i].is_rpk);
                int px = sx + (int)i * 38;
                if (is_cur) {
                    gfx_rrect_fill(c, px - 2, 157, 32, 9, 3, bi_on ? bcol : COL_FOCUS);
                } else if (bi_on) {
                    gfx_rrect_fill(c, px, 159, 28, 6, 2, bcol);
                } else {
                    gfx_rrect_outline(c, px, 159, 28, 6, 2, 1, COL_BORDER);
                }
            }
        }
    }
}

/* ---- EFFECT EDITOR VIEW: Top Header + 2 Huge 56px Parameter Cards ---- */
static void render_editor(const ui_canvas_t *c, const ui_state_t *s)
{
    uint16_t accent = ui_engine_color(s->ed_engine, false);
    bool blk_sel = (s->ed_focus == ED_FOCUS_BLOCK);
    bool st_sel = (s->ed_focus == ED_FOCUS_STATE);
    bool mod_sel = (s->ed_focus == ED_FOCUS_MODEL);
    char cnt[12];
    uint8_t i;
    int card_idx = 0;

    snprintf(cnt, sizeof(cnt), "%u/%u", (unsigned)s->ed_block_index + 1U, (unsigned)s->ed_block_count);

    /* Top Header (y=4..34): Block Switcher + Power Pill */
    gfx_rrect_fill(c, 6, 4, 250, 30, 5,
                   blk_sel ? (s->editing ? COL_EDIT_BG : COL_FOCUS_BG) : COL_SURFACE);
    gfx_rrect_outline(c, 6, 4, 250, 30, 5, blk_sel ? 2 : 1,
                      blk_sel ? (s->editing ? COL_AMBER : COL_FOCUS) : accent);
    gfx_rrect_fill(c, 10, 8, 5, 22, 2, accent);

    gfx_text_trunc(c, 22, 12, 166, s->ed_title ? s->ed_title : "FX",
                   (blk_sel && s->editing) ? COL_AMBER : COL_INK, 2, 1);
    gfx_text_right(c, 246, 12, cnt, accent, 2, 1);

    /* Right Power Toggle Pill (x=262, y=4, w=52, h=30) */
    {
        uint16_t pbg = s->ed_enabled ? accent : COL_SURFACE;
        uint16_t pfg = s->ed_enabled ? COL_BG : COL_MUTED;
        uint16_t pbd = st_sel ? (s->editing ? COL_AMBER : COL_FOCUS) : (s->ed_enabled ? accent : COL_BORDER);
        gfx_rrect_fill(c, 262, 4, 52, 30, 5, pbg);
        gfx_rrect_outline(c, 262, 4, 52, 30, 5, st_sel ? 2 : 1, pbd);
        gfx_icon_power(c, 288, 19, pfg, pbg);
    }

    /* If focused on MODEL/TYPE, show Model/Type as Giant Card 0 (y=40..96) */
    if (s->ed_has_selector && mod_sel) {
        uint16_t bg = s->editing ? COL_EDIT_BG : COL_FOCUS_BG;
        uint16_t bd = s->editing ? COL_AMBER : COL_FOCUS;
        gfx_rrect_fill(c, 6, 40, 308, 56, 6, bg);
        gfx_rrect_outline(c, 6, 40, 308, 56, 6, 2, bd);
        gfx_text(c, 16, 47, s->ed_selector_is_model ? "MODEL" : "TYPE", accent, 2, 1);
        if (s->ed_selector_counter && s->ed_selector_counter[0]) {
            gfx_text_right(c, 304, 47, s->ed_selector_counter, bd, 2, 1);
        }
        gfx_text_trunc(c, 16, 70, 288, s->ed_selector_text ? s->ed_selector_text : "--",
                       s->editing ? COL_AMBER : COL_INK, 2, 1);
        card_idx = 1;
    }

    /* Render 2 Giant Parameter Cards (56px tall each, y=40 and y=100) */
    for (i = 0; i < s->row_count && card_idx < UI_EDITOR_ROWS; ++i, ++card_idx) {
        const ui_row_t *r = &s->rows[i];
        int y = 40 + card_idx * 60;
        bool sel = (s->ed_focus == ED_FOCUS_PARAM && s->selected_row == i);
        bool edit = sel && s->editing;
        uint16_t bg = edit ? COL_EDIT_BG : (sel ? ui_engine_bg(s->ed_engine, false) : COL_SURFACE);
        uint16_t bd = edit ? COL_AMBER : (sel ? COL_FOCUS : COL_BORDER);
        uint16_t vcol = edit ? COL_AMBER : (sel ? COL_INK : COL_SILVER);
        int vright = 304;
        int vsc = gfx_text_width(r->value, 3, 1) <= 136 ? 3 : 2;

        gfx_rrect_fill(c, 6, y, 308, 56, 6, bg);
        gfx_rrect_outline(c, 6, y, 308, 56, 6, sel ? 2 : 1, bd);

        /* Parameter Name (Scale 2) */
        gfx_text_trunc(c, 16, y + 10, 148, r->label ? r->label : "", sel ? COL_INK : COL_SILVER, 2, 1);

        /* E2 Mapped Red Dot Indicator */
        if (r->is_mapped) {
            gfx_icon_circle_fill(c, vright - 6, y + 16, 5, COL_RED);
            vright -= 18;
        }

        /* HUGE Parameter Value (Scale 3 or Scale 2) */
        gfx_text_right(c, vright, y + (vsc == 3 ? 7 : 10), r->value ? r->value : "", vcol, vsc, 1);

        /* Thick 10px Progress Bar in the module's own signature color */
        if (r->permille >= 0) {
            gfx_bar(c, 16, y + 38, 288, 10, r->permille, edit ? COL_AMBER : accent, COL_TRACK);
        }
    }

    draw_page_dots(c, UI_W / 2, 162, s->page, s->page_count);
}

/* ---- GLOBAL 5-BAND EQ VIEW (Zero Scale-1 Text!) ---- */
static void fmt_eq_val(char out[12], int steps)
{
    unsigned mag = (unsigned)(steps < 0 ? -steps : steps);
    snprintf(out, 12, "%s%u.%u", steps < 0 ? "-" : "+", mag / 2U, (mag & 1U) ? 5U : 0U);
}

static void render_global_eq(const ui_canvas_t *c, const ui_state_t *s)
{
    static const char *const k_short[6] = {"100", "250", "630", "1K6", "4K", "LVL"};
    static const int k_x[6] = {6, 58, 110, 162, 214, 266};
    bool on_sel = (s->eq_selected == 0);
    int i;

    /* Top Header: EQ Icon + Big Active Band Readout (Scale 2) + Power Pill */
    gfx_icon_eq(c, 8, 11, COL_CYAN);

    if (s->eq_selected >= 1 && s->eq_selected <= 6) {
        int col = s->eq_selected - 1;
        int st = col < 5 ? s->eq_bands[col] : s->eq_level;
        char val[12], hdr[24];
        fmt_eq_val(val, st);
        snprintf(hdr, sizeof(hdr), "%s  %s DB", k_short[col], val);
        gfx_rrect_fill(c, 34, 4, 222, 30, 5, s->editing ? COL_EDIT_BG : COL_SURFACE);
        gfx_rrect_outline(c, 34, 4, 222, 30, 5, 1, s->editing ? COL_AMBER : COL_BORDER);
        gfx_text_center(c, 145, 12, hdr, s->editing ? COL_AMBER : COL_CYAN, 2, 1);
    } else {
        gfx_text(c, 36, 12, "GLOBAL EQ", COL_INK, 2, 1);
    }

    /* Power Pill (x=262, y=4, w=52, h=30) */
    {
        uint16_t pbg = s->global_eq_enabled ? COL_GREEN : COL_SURFACE;
        uint16_t pfg = s->global_eq_enabled ? COL_BG : COL_MUTED;
        gfx_rrect_fill(c, 262, 4, 52, 30, 5, pbg);
        gfx_rrect_outline(c, 262, 4, 52, 30, 5, on_sel ? 2 : 1,
                          on_sel ? COL_CYAN : (s->global_eq_enabled ? COL_GREEN : COL_BORDER));
        gfx_icon_power(c, 288, 19, pfg, pbg);
    }

    /* 6 Wide Graphic Faders with Scale-2 Band Labels */
    for (i = 0; i < 6; ++i) {
        int x = k_x[i];
        int w = 48;
        bool sel = (s->eq_selected == (uint8_t)(i + 1));
        bool edit = sel && s->editing;
        int steps = (i < 5) ? s->eq_bands[i] : s->eq_level;
        int limit = (i < 5) ? 30 : 24;
        int zero_y = 90;
        int half_h = 38;
        int thumb_y = zero_y - (steps * half_h) / limit;
        uint16_t bar_col = steps >= 0 ? (s->global_eq_enabled ? COL_CYAN : COL_MUTED)
                                      : (s->global_eq_enabled ? COL_AMBER : COL_MUTED);
        uint16_t thumb_col = edit ? COL_AMBER : (sel ? COL_CYAN : (s->global_eq_enabled ? COL_INK : COL_MUTED));

        gfx_rrect_fill(c, x, 38, w, 128, 5, edit ? COL_EDIT_BG : (sel ? COL_FOCUS_BG : COL_SURFACE));
        gfx_rrect_outline(c, x, 38, w, 128, 5, sel ? 2 : 1,
                          edit ? COL_AMBER : (sel ? COL_CYAN : COL_BORDER));

        if (s->eq_mapped_col == (uint8_t)(i + 1)) {
            gfx_icon_circle_fill(c, x + w - 9, 46, 4, COL_RED);
        }

        gfx_rrect_fill(c, x + w / 2 - 5, 52, 10, 76, 3, COL_TRACK);
        gfx_hline(c, x + 7, zero_y, w - 14, COL_MUTED);

        if (thumb_y < zero_y) {
            gfx_rect(c, x + w / 2 - 5, thumb_y, 10, zero_y - thumb_y, bar_col);
        } else if (thumb_y > zero_y) {
            gfx_rect(c, x + w / 2 - 5, zero_y, 10, thumb_y - zero_y, bar_col);
        }

        gfx_rrect_fill(c, x + w / 2 - 13, thumb_y - 4, 26, 8, 2, thumb_col);

        /* Scale-2 Band Label (14px tall!) */
        gfx_text_center(c, x + w / 2, 144, k_short[i],
                        sel ? (edit ? COL_AMBER : COL_CYAN) : COL_SILVER, 2, 1);
    }
}

/* ---- SETTINGS & PICKER: 3 Spacious 40px Rows, All Scale-2 ---- */
static void render_list_view(const ui_canvas_t *c, const ui_state_t *s)
{
    char cnt[12];
    uint8_t i;

    snprintf(cnt, sizeof(cnt), "%u/%u", (unsigned)s->abs_selected + 1U, (unsigned)s->total_items);
    gfx_text(c, 8, 10, s->list_title ? s->list_title : "MENU", COL_INK, 2, 1);
    gfx_text_right(c, 310, 10, cnt, COL_CYAN, 2, 1);
    gfx_hline(c, 6, 30, 308, COL_BORDER);

    for (i = 0; i < s->row_count && i < UI_LIST_ROWS; ++i) {
        const ui_row_t *r = &s->rows[i];
        int y = 36 + (int)i * 44;
        bool sel = (s->selected_row == i);
        bool edit = sel && s->editing && r->is_mutable;
        uint16_t bg = edit ? COL_EDIT_BG : (sel ? COL_FOCUS_BG : COL_SURFACE);
        uint16_t bd = edit ? COL_AMBER : (sel ? COL_CYAN : COL_BORDER);

        gfx_rrect_fill(c, 6, y, 302, 40, 6, bg);
        gfx_rrect_outline(c, 6, y, 302, 40, 6, sel ? 2 : 1, bd);

        gfx_text_trunc(c, 14, y + 11, 178, r->label ? r->label : "",
                       sel ? COL_INK : COL_SILVER, 2, 1);

        if (r->is_active_badge) {
            gfx_icon_check(c, 276, y + 12, COL_GREEN);
        } else if (r->permille == -3) {
            gfx_pill(c, 248, y + 8, 52, 24, COL_GREEN, COL_BG, "ON");
        } else if (r->permille == -2) {
            gfx_pill(c, 248, y + 8, 52, 24, COL_TRACK, COL_MUTED, "OFF");
        } else {
            uint16_t vcol = edit ? COL_AMBER : (sel ? COL_CYAN : (r->is_mutable ? COL_INK : COL_SILVER));
            gfx_text_right(c, 298, y + 11, r->value ? r->value : "", vcol, 2, 1);
            if (r->is_bipolar) {
                gfx_bipolar_bar(c, 14, y + 32, 284, 5, r->bipolar, COL_CYAN, COL_AMBER, COL_TRACK);
            } else if (r->permille >= 0) {
                gfx_bar(c, 14, y + 32, 284, 5, r->permille, edit ? COL_AMBER : COL_CYAN, COL_TRACK);
            }
        }
    }

    /* Right vertical scrollbar */
    if (s->total_items > UI_LIST_ROWS) {
        int track_h = 128;
        int thumb_h = track_h * UI_LIST_ROWS / (int)s->total_items;
        int thumb_y;
        if (thumb_h < 18) thumb_h = 18;
        thumb_y = 36 + ((track_h - thumb_h) * (int)s->abs_selected) / (int)(s->total_items - 1);
        gfx_rrect_fill(c, 313, 36, 4, track_h, 2, COL_TRACK);
        gfx_rrect_fill(c, 313, thumb_y, 4, thumb_h, 2, COL_CYAN);
    }
}

/* ---- Full-Width Stage Overlays (All Huge Scale-2/3 + Symbols) ---- */

void ui_render_saved_overlay(const ui_canvas_t *c, int slot)
{
    char sub[16];
    gfx_rrect_fill(c, 16, 30, 288, 112, 6, COL_OK_BG);
    gfx_rrect_outline(c, 16, 30, 288, 112, 6, 2, COL_GREEN);
    gfx_icon_check(c, 260, 76, COL_GREEN);
    if (slot >= 0) snprintf(sub, sizeof(sub), "#%02d", slot + 1);
    else snprintf(sub, sizeof(sub), "OK");
    gfx_text(c, 34, 48, sub, COL_SILVER, 2, 1);
    gfx_text(c, 34, 80, "SAVED", COL_GREEN, 3, 2);
}

static void render_popup_overlay(const ui_canvas_t *c, const ui_state_t *s)
{
    int vsc = 5;
    int vsp;
    gfx_rrect_fill(c, 14, 24, 292, 124, 6, COL_SURFACE);
    gfx_rrect_outline(c, 14, 24, 292, 124, 6, 2, s->popup_accent);

    if (s->popup_is_vol) {
        gfx_icon_speaker(c, 30, 36, s->popup_accent);
        gfx_text(c, 58, 37, "VOLUME", COL_SILVER, 2, 1);
    } else {
        gfx_text_trunc(c, 30, 36, 260, s->popup_title ? s->popup_title : "", COL_SILVER, 2, 1);
    }

    while (vsc > 2 && gfx_text_width(s->popup_value, vsc, vsc >= 4 ? 3 : 2) > 260) --vsc;
    vsp = vsc >= 4 ? 3 : (vsc == 3 ? 2 : 1);
    gfx_text_center(c, UI_W / 2, 62 + (46 - 7 * vsc) / 2, s->popup_value ? s->popup_value : "",
                    s->popup_accent, vsc, vsp);

    if (s->popup_permille >= 0) {
        gfx_bar(c, 30, 118, 260, 16, s->popup_permille, s->popup_accent, COL_TRACK);
    }
}

static void render_toast_overlay(const ui_canvas_t *c, const ui_state_t *s)
{
    gfx_rrect_fill(c, 14, 42, 292, 88, 6, COL_DANGER_BG);
    gfx_rrect_outline(c, 14, 42, 292, 88, 6, 2, s->toast_accent);
    gfx_text_trunc(c, 28, 56, 264, s->toast_title ? s->toast_title : "INFO", COL_SILVER, 2, 1);
    gfx_text_trunc(c, 28, 88, 264, s->toast_msg ? s->toast_msg : "", s->toast_accent, 2, 1);
}

void ui_render_loading(const ui_canvas_t *c, const char *title, const char *sub, uint32_t anim_ms)
{
    int bar_x = 30 + (int)((anim_ms / 18U) % 196U);
    gfx_rrect_fill(c, 14, 38, 292, 96, 6, COL_SURFACE);
    gfx_rrect_outline(c, 14, 38, 292, 96, 6, 2, COL_CYAN);
    gfx_text_center(c, UI_W / 2, 54, title ? title : "LOADING", COL_INK, 2, 1);
    if (sub && sub[0]) {
        gfx_text_center(c, UI_W / 2, 80, sub, COL_CYAN, 2, 1);
    }
    gfx_rrect_fill(c, 30, 110, 260, 10, 4, COL_TRACK);
    gfx_rrect_fill(c, bar_x, 110, 64, 10, 4, COL_CYAN);
}

void ui_render_error_screen(const ui_canvas_t *c, const char *title, const char *detail)
{
    gfx_clear(c, COL_BG);
    gfx_rrect_fill(c, 12, 24, 296, 124, 6, COL_DANGER_BG);
    gfx_rrect_outline(c, 12, 24, 296, 124, 6, 2, COL_RED);
    gfx_text_trunc(c, 24, 44, 272, title ? title : "ERROR", COL_RED, 2, 1);
    gfx_text_trunc(c, 24, 84, 272, detail ? detail : "", COL_INK, 2, 1);
}

void ui_render_splash(const ui_canvas_t *c, const char *version,
                      uint32_t elapsed_ms, uint32_t duration_ms)
{
    static const uint16_t k_bar_cols[7] = {
        COL_ENG_GATE, COL_ENG_COMP, COL_CYAN, COL_AMBER,
        COL_ENG_NAM,  COL_ENG_CAB,  COL_CYAN
    };
    char ver_buf[20];
    int permille = 1000;
    int i;

    if (duration_ms > 0U) {
        permille = (int)((elapsed_ms * 1000U) / duration_ms);
        if (permille > 1000) permille = 1000;
    }

    gfx_clear(c, COL_BG);

    /* Outer rounded stage bezel card matching physical glass corners */
    gfx_rrect_fill(c, 6, 6, UI_W - 12, UI_H - 12, 14, COL_SURFACE);
    gfx_rrect_outline(c, 6, 6, UI_W - 12, UI_H - 12, 14, 2, COL_CYAN);

    /* Subtle 4-string bass motif (G, D, A, E strings getting progressively thicker) */
    gfx_rect(c, 18, 22, UI_W - 36, 1, COL_BORDER);
    gfx_rect(c, 18, 42, UI_W - 36, 1, COL_BORDER);
    gfx_rect(c, 18, 62, UI_W - 36, 2, COL_BORDER);
    gfx_rect(c, 18, 82, UI_W - 36, 2, COL_BORDER);

    /* Hero Title: "BASS" (Scale 4 white) + "DELIGHT" (Scale 3 warm gold) */
    gfx_text_center(c, UI_W / 2 + 2, 20, "BASS", COL_ENG_RPK_BG, 4, 3);
    gfx_text_center(c, UI_W / 2,     18, "BASS", COL_INK,        4, 3);
    gfx_text_center(c, UI_W / 2 + 1, 55, "DELIGHT", COL_ENG_AMP_BG, 3, 2);
    gfx_text_center(c, UI_W / 2,     53, "DELIGHT", COL_AMBER,      3, 2);

    /* Animated 7-bar sub-bass spectrum pulse */
    for (i = 0; i < 7; ++i) {
        uint32_t ph = ((elapsed_ms / 18U) + (uint32_t)i * 7U) % 40U;
        int tri = (ph < 20U) ? (int)ph : (int)(40U - ph); /* 0..20 */
        int bh = 5 + (tri * 19) / 20;                    /* 5..24 px */
        int bx = 87 + i * 22;
        int by = 110 - bh;
        gfx_rrect_fill(c, bx, by, 14, bh, 3, k_bar_cols[i]);
    }

    /* Version pill badge */
    snprintf(ver_buf, sizeof(ver_buf), "V%s", (version && version[0]) ? version : "1.0.0");
    gfx_rrect_fill(c, 108, 117, 104, 24, 8, COL_ENG_RPK_BG);
    gfx_rrect_outline(c, 108, 117, 104, 24, 8, 1, COL_CYAN);
    gfx_text_center(c, UI_W / 2, 122, ver_buf, COL_INK, 2, 1);

    /* Smooth bottom boot sweep bar */
    gfx_bar(c, 28, 149, UI_W - 56, 5, permille, COL_CYAN, COL_TRACK);
}

/* ---- Master Render Entry Point ---- */

void ui_render_all(const ui_canvas_t *c, const ui_state_t *s)
{
    gfx_clear(c, COL_BG);

    switch (s->view) {
    case VIEW_EDITOR:
        render_editor(c, s);
        break;
    case VIEW_GLOBAL_EQ:
        render_global_eq(c, s);
        break;
    case VIEW_SETTINGS:
    case VIEW_PICKER:
        render_list_view(c, s);
        break;
    case VIEW_HOME:
    default:
        render_home(c, s);
        break;
    }

    if (s->popup_active) {
        render_popup_overlay(c, s);
    } else if (s->saved_overlay) {
        ui_render_saved_overlay(c, s->saved_slot);
    }
    if (s->toast_msg) {
        render_toast_overlay(c, s);
    }
}
