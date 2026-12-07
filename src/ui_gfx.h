/*
 * Fast RGB565 software graphics primitives for Resona Box 1.7" Stage UI.
 * Freestanding: no libc beyond resona/libc.h, zero heap allocations.
 * GPL-3.0 licensed.
 */
#ifndef STAGE_UI_GFX_H
#define STAGE_UI_GFX_H

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    uint16_t *fb;
    int stride;
    int w;
    int h;
} ui_canvas_t;

void gfx_clear(const ui_canvas_t *c, uint16_t color);
void gfx_rect(const ui_canvas_t *c, int x, int y, int w, int h, uint16_t color);
void gfx_hline(const ui_canvas_t *c, int x, int y, int w, uint16_t color);
void gfx_vline(const ui_canvas_t *c, int x, int y, int h, uint16_t color);

/* Rounded rectangles (radius 0..6) */
void gfx_rrect_fill(const ui_canvas_t *c, int x, int y, int w, int h, int r, uint16_t color);
void gfx_rrect_outline(const ui_canvas_t *c, int x, int y, int w, int h, int r, int thickness, uint16_t color);

/* Crisp pixel typography (5x7 bitmap face with scale & spacing) */
int gfx_text_width(const char *s, int scale, int spacing);
void gfx_text(const ui_canvas_t *c, int x, int y, const char *s, uint16_t color, int scale, int spacing);
void gfx_text_right(const ui_canvas_t *c, int right, int y, const char *s, uint16_t color, int scale, int spacing);
void gfx_text_center(const ui_canvas_t *c, int cx, int y, const char *s, uint16_t color, int scale, int spacing);
void gfx_text_trunc(const ui_canvas_t *c, int x, int y, int max_w, const char *s, uint16_t color, int scale, int spacing);

/* Large bold geometric hero digits (20x28 px per digit) for preset # & big readouts */
int gfx_hero_digits_width(const char *s);
void gfx_hero_digits(const ui_canvas_t *c, int x, int y, const char *s, uint16_t color);
void gfx_hero_digits_center(const ui_canvas_t *c, int cx, int y, const char *s, uint16_t color);

/* Progress bars & meters */
void gfx_bar(const ui_canvas_t *c, int x, int y, int w, int h, int permille, uint16_t fill, uint16_t track);
void gfx_bipolar_bar(const ui_canvas_t *c, int x, int y, int w, int h, int permille_signed, uint16_t pos_col, uint16_t neg_col, uint16_t track);
void gfx_meter(const ui_canvas_t *c, int x, int y, int w, int h, uint8_t level, uint8_t peak);
void gfx_vmeter(const ui_canvas_t *c, int x, int y, int w, int h, uint8_t level, uint8_t peak);

/* Crisp vector-like pixel icons (large, legible on 1.7" screen) */
void gfx_icon_chevron_right(const ui_canvas_t *c, int x, int y, uint16_t color);
void gfx_icon_chevron_left(const ui_canvas_t *c, int x, int y, uint16_t color);
void gfx_icon_arrow_left_lg(const ui_canvas_t *c, int x, int y, uint16_t color);
void gfx_icon_arrow_right_lg(const ui_canvas_t *c, int x, int y, uint16_t color);
void gfx_icon_check(const ui_canvas_t *c, int x, int y, uint16_t color);
void gfx_icon_circle_fill(const ui_canvas_t *c, int cx, int cy, int r, uint16_t color);
void gfx_icon_power(const ui_canvas_t *c, int cx, int cy, uint16_t color, uint16_t bg);
void gfx_icon_speaker(const ui_canvas_t *c, int x, int y, uint16_t color);
void gfx_icon_swap(const ui_canvas_t *c, int x, int y, uint16_t color);
void gfx_icon_gear(const ui_canvas_t *c, int cx, int cy, uint16_t color, uint16_t bg);
void gfx_icon_eq(const ui_canvas_t *c, int x, int y, uint16_t color);
void gfx_icon_bypass(const ui_canvas_t *c, int cx, int cy, uint16_t color, uint16_t bg);

/* Pill badge: rounded filled pill with centered scale-2 text */
void gfx_pill(const ui_canvas_t *c, int x, int y, int w, int h, uint16_t bg, uint16_t fg, const char *label);

#endif /* STAGE_UI_GFX_H */
