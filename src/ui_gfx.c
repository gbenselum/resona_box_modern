/*
 * Fast RGB565 software graphics primitives for Resona Box 1.7" Stage UI.
 * GPL-3.0 licensed.
 */
#include "ui_gfx.h"
#include "ui_theme.h"

#include <resona/libc.h>

/* ---- 5x7 crisp uppercase + symbol bitmap font ---- */
typedef struct {
    char ch;
    uint8_t rows[7];
} glyph5x7_t;

static const glyph5x7_t k_font5x7[] = {
    {' ', {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00}},
    {'0', {0x0E, 0x11, 0x13, 0x15, 0x19, 0x11, 0x0E}},
    {'1', {0x04, 0x0C, 0x04, 0x04, 0x04, 0x04, 0x0E}},
    {'2', {0x0E, 0x11, 0x01, 0x06, 0x08, 0x10, 0x1F}},
    {'3', {0x1E, 0x01, 0x01, 0x0E, 0x01, 0x01, 0x1E}},
    {'4', {0x02, 0x06, 0x0A, 0x12, 0x1F, 0x02, 0x02}},
    {'5', {0x1F, 0x10, 0x10, 0x1E, 0x01, 0x01, 0x1E}},
    {'6', {0x0E, 0x10, 0x10, 0x1E, 0x11, 0x11, 0x0E}},
    {'7', {0x1F, 0x01, 0x02, 0x04, 0x08, 0x08, 0x08}},
    {'8', {0x0E, 0x11, 0x11, 0x0E, 0x11, 0x11, 0x0E}},
    {'9', {0x0E, 0x11, 0x11, 0x0F, 0x01, 0x01, 0x0E}},
    {'A', {0x0E, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11}},
    {'B', {0x1E, 0x11, 0x11, 0x1E, 0x11, 0x11, 0x1E}},
    {'C', {0x0E, 0x11, 0x10, 0x10, 0x10, 0x11, 0x0E}},
    {'D', {0x1E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x1E}},
    {'E', {0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x1F}},
    {'F', {0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x10}},
    {'G', {0x0E, 0x11, 0x10, 0x17, 0x11, 0x11, 0x0E}},
    {'H', {0x11, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11}},
    {'I', {0x0E, 0x04, 0x04, 0x04, 0x04, 0x04, 0x0E}},
    {'J', {0x01, 0x01, 0x01, 0x01, 0x11, 0x11, 0x0E}},
    {'K', {0x11, 0x12, 0x14, 0x18, 0x14, 0x12, 0x11}},
    {'L', {0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x1F}},
    {'M', {0x11, 0x1B, 0x15, 0x15, 0x11, 0x11, 0x11}},
    {'N', {0x11, 0x19, 0x15, 0x13, 0x11, 0x11, 0x11}},
    {'O', {0x0E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E}},
    {'P', {0x1E, 0x11, 0x11, 0x1E, 0x10, 0x10, 0x10}},
    {'Q', {0x0E, 0x11, 0x11, 0x11, 0x15, 0x12, 0x0D}},
    {'R', {0x1E, 0x11, 0x11, 0x1E, 0x14, 0x12, 0x11}},
    {'S', {0x0F, 0x10, 0x10, 0x0E, 0x01, 0x01, 0x1E}},
    {'T', {0x1F, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04}},
    {'U', {0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E}},
    {'V', {0x11, 0x11, 0x11, 0x11, 0x11, 0x0A, 0x04}},
    {'W', {0x11, 0x11, 0x11, 0x15, 0x15, 0x15, 0x0A}},
    {'X', {0x11, 0x11, 0x0A, 0x04, 0x0A, 0x11, 0x11}},
    {'Y', {0x11, 0x11, 0x0A, 0x04, 0x04, 0x04, 0x04}},
    {'Z', {0x1F, 0x01, 0x02, 0x04, 0x08, 0x10, 0x1F}},
    {'-', {0x00, 0x00, 0x00, 0x1F, 0x00, 0x00, 0x00}},
    {'.', {0x00, 0x00, 0x00, 0x00, 0x00, 0x06, 0x06}},
    {',', {0x00, 0x00, 0x00, 0x00, 0x04, 0x04, 0x08}},
    {'/', {0x01, 0x02, 0x04, 0x08, 0x10, 0x00, 0x00}},
    {'+', {0x00, 0x04, 0x04, 0x1F, 0x04, 0x04, 0x00}},
    {'%', {0x19, 0x19, 0x02, 0x04, 0x08, 0x13, 0x13}},
    {'#', {0x0A, 0x1F, 0x0A, 0x0A, 0x1F, 0x0A, 0x00}},
    {':', {0x00, 0x06, 0x06, 0x00, 0x06, 0x06, 0x00}},
    {'<', {0x02, 0x04, 0x08, 0x10, 0x08, 0x04, 0x02}},
    {'>', {0x08, 0x04, 0x02, 0x01, 0x02, 0x04, 0x08}},
    {'!', {0x04, 0x04, 0x04, 0x04, 0x04, 0x00, 0x04}},
    {'=', {0x00, 0x1F, 0x00, 0x1F, 0x00, 0x00, 0x00}},
    {'_', {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x1F}},
    {'(', {0x02, 0x04, 0x08, 0x08, 0x08, 0x04, 0x02}},
    {')', {0x08, 0x04, 0x02, 0x02, 0x02, 0x04, 0x08}},
    {'|', {0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04}},
    {'&', {0x0C, 0x12, 0x14, 0x08, 0x15, 0x12, 0x0D}},
    {'?', {0x0E, 0x11, 0x02, 0x04, 0x04, 0x00, 0x04}},
};

static const uint8_t *lookup_glyph(char ch)
{
    size_t i;

    if (ch >= 'a' && ch <= 'z') {
        ch = (char)(ch - 'a' + 'A');
    }
    for (i = 0; i < sizeof(k_font5x7) / sizeof(k_font5x7[0]); ++i) {
        if (k_font5x7[i].ch == ch) {
            return k_font5x7[i].rows;
        }
    }
    return k_font5x7[(sizeof(k_font5x7) / sizeof(k_font5x7[0])) - 1].rows;
}

/* ---- Core pixel primitives ---- */

void gfx_clear(const ui_canvas_t *c, uint16_t color)
{
    gfx_rect(c, 0, 0, c->w, c->h, color);
}

void gfx_rect(const ui_canvas_t *c, int x, int y, int w, int h, uint16_t color)
{
    int x0, y0, x1, y1, yy, xx;

    if (!c || !c->fb || w <= 0 || h <= 0) {
        return;
    }
    x0 = x < 0 ? 0 : x;
    y0 = y < 0 ? 0 : y;
    x1 = x + w > c->w ? c->w : x + w;
    y1 = y + h > c->h ? c->h : y + h;
    if (x0 >= x1 || y0 >= y1) {
        return;
    }
    for (yy = y0; yy < y1; ++yy) {
        uint16_t *row = c->fb + (size_t)yy * (size_t)c->stride;
        for (xx = x0; xx < x1; ++xx) {
            row[xx] = color;
        }
    }
}

void gfx_hline(const ui_canvas_t *c, int x, int y, int w, uint16_t color)
{
    gfx_rect(c, x, y, w, 1, color);
}

void gfx_vline(const ui_canvas_t *c, int x, int y, int h, uint16_t color)
{
    gfx_rect(c, x, y, 1, h, color);
}

/* Smooth circular corner inset for radius r (0..14) at row dy from edge (0..r-1). */
static int corner_inset(int r, int dy)
{
    int y, rr, rem, s;
    if (r <= 0 || dy >= r) {
        return 0;
    }
    if (r == 1 || r == 2) {
        return dy == 0 ? 1 : 0;
    }
    if (r == 3) {
        static const int t[3] = {2, 1, 0};
        return t[dy];
    }
    if (r == 4) {
        static const int t[4] = {2, 1, 1, 0};
        return t[dy];
    }
    /* Integer circle math: r - round(sqrt(r^2 - (r - dy - 0.5)^2)) */
    y = 2 * (r - dy) - 1;
    rr = 4 * r * r;
    rem = rr - y * y;
    if (rem <= 0) return r;
    s = 0;
    while ((s + 1) * (s + 1) <= rem) ++s;
    return r - (s + 1) / 2;
}

void gfx_rrect_fill(const ui_canvas_t *c, int x, int y, int w, int h, int r, uint16_t color)
{
    int dy;

    if (!c || !c->fb || w <= 0 || h <= 0) {
        return;
    }
    if (r > 14) r = 14;
    if (r * 2 > w) r = w / 2;
    if (r * 2 > h) r = h / 2;
    if (r <= 0) {
        gfx_rect(c, x, y, w, h, color);
        return;
    }
    for (dy = 0; dy < r; ++dy) {
        int ins = corner_inset(r, dy);
        gfx_hline(c, x + ins, y + dy, w - ins * 2, color);
        gfx_hline(c, x + ins, y + h - 1 - dy, w - ins * 2, color);
    }
    if (h > r * 2) {
        gfx_rect(c, x, y + r, w, h - r * 2, color);
    }
}

void gfx_rrect_outline(const ui_canvas_t *c, int x, int y, int w, int h, int r, int thickness, uint16_t color)
{
    int dy, t;

    if (!c || !c->fb || w <= 0 || h <= 0 || thickness <= 0) {
        return;
    }
    if (r > 14) r = 14;
    if (r * 2 > w) r = w / 2;
    if (r * 2 > h) r = h / 2;
    for (t = 0; t < thickness; ++t) {
        int rx = x + t;
        int ry = y + t;
        int rw = w - t * 2;
        int rh = h - t * 2;
        int rr = r > t ? r - t : 0;
        if (rw <= 0 || rh <= 0) {
            break;
        }
        if (rr == 0) {
            gfx_hline(c, rx, ry, rw, color);
            gfx_hline(c, rx, ry + rh - 1, rw, color);
            gfx_vline(c, rx, ry, rh, color);
            gfx_vline(c, rx + rw - 1, ry, rh, color);
            continue;
        }
        {
            int ins0 = corner_inset(rr, 0);
            gfx_hline(c, rx + ins0, ry, rw - ins0 * 2, color);
            gfx_hline(c, rx + ins0, ry + rh - 1, rw - ins0 * 2, color);
        }
        for (dy = 1; dy < rr; ++dy) {
            int ins = corner_inset(rr, dy);
            int prev = corner_inset(rr, dy - 1);
            int span = prev - ins;
            if (span < 1) span = 1;
            gfx_hline(c, rx + ins, ry + dy, span, color);
            gfx_hline(c, rx + rw - ins - span, ry + dy, span, color);
            gfx_hline(c, rx + ins, ry + rh - 1 - dy, span, color);
            gfx_hline(c, rx + rw - ins - span, ry + rh - 1 - dy, span, color);
        }
        if (rh > rr * 2) {
            gfx_vline(c, rx, ry + rr, rh - rr * 2, color);
            gfx_vline(c, rx + rw - 1, ry + rr, rh - rr * 2, color);
        }
    }
}

/* ---- Text rendering ---- */

int gfx_text_width(const char *s, int scale, int spacing)
{
    size_t n = s ? strlen(s) : 0;
    return n == 0 ? 0 : (int)n * (5 * scale + spacing) - spacing;
}

void gfx_text(const ui_canvas_t *c, int x, int y, const char *s, uint16_t color, int scale, int spacing)
{
    const char *p = s;

    if (!s || scale <= 0) {
        return;
    }
    while (*p) {
        const uint8_t *rows = lookup_glyph(*p++);
        int gy, gx;
        for (gy = 0; gy < 7; ++gy) {
            uint8_t bits = rows[gy];
            for (gx = 0; gx < 5; ++gx) {
                if (bits & (uint8_t)(1U << (4 - gx))) {
                    gfx_rect(c, x + gx * scale, y + gy * scale, scale, scale, color);
                }
            }
        }
        x += 5 * scale + spacing;
    }
}

void gfx_text_right(const ui_canvas_t *c, int right, int y, const char *s, uint16_t color, int scale, int spacing)
{
    gfx_text(c, right - gfx_text_width(s, scale, spacing), y, s, color, scale, spacing);
}

void gfx_text_center(const ui_canvas_t *c, int cx, int y, const char *s, uint16_t color, int scale, int spacing)
{
    gfx_text(c, cx - gfx_text_width(s, scale, spacing) / 2, y, s, color, scale, spacing);
}

void gfx_text_trunc(const ui_canvas_t *c, int x, int y, int max_w, const char *s, uint16_t color, int scale, int spacing)
{
    char buf[48];
    int step = 5 * scale + spacing;
    int max_chars;
    size_t len;

    if (!s || max_w <= 0 || step <= 0) {
        return;
    }
    len = strlen(s);
    if (gfx_text_width(s, scale, spacing) <= max_w) {
        gfx_text(c, x, y, s, color, scale, spacing);
        return;
    }
    max_chars = (max_w + spacing) / step;
    if (max_chars <= 0) {
        return;
    }
    if (max_chars >= (int)sizeof(buf)) {
        max_chars = (int)sizeof(buf) - 1;
    }
    if (max_chars > (int)len) {
        max_chars = (int)len;
    }
    memcpy(buf, s, (size_t)max_chars);
    if (max_chars >= 3 && (int)len > max_chars) {
        buf[max_chars - 1] = '.';
        buf[max_chars - 2] = '.';
    }
    buf[max_chars] = '\0';
    gfx_text(c, x, y, buf, color, scale, spacing);
}

/* ---- Bold 7-segment-inspired geometric hero numerals (18x28 px) ----
 * Ultra-legible from 2 meters away on a 1.7" screen.
 * Supports '0'-'9', '-', '+', '.', ' '.
 */
static void draw_hero_char(const ui_canvas_t *c, int x, int y, char ch, uint16_t col)
{
    /* Segment bitmask:
     * bit 0: top, bit 1: top-right, bit 2: bot-right, bit 3: bottom,
     * bit 4: bot-left, bit 5: top-left, bit 6: middle
     */
    static const uint8_t segs[10] = {
        0x3F, /* 0 */
        0x06, /* 1 */
        0x5B, /* 2 */
        0x4F, /* 3 */
        0x66, /* 4 */
        0x6D, /* 5 */
        0x7D, /* 6 */
        0x07, /* 7 */
        0x7F, /* 8 */
        0x6F  /* 9 */
    };
    const int W = 18;
    const int H = 28;
    const int T = 4; /* stroke thickness */
    const int MID = 12;

    if (ch == ' ') {
        return;
    }
    if (ch == '-') {
        gfx_rrect_fill(c, x + 2, y + MID, W - 4, T, 2, col);
        return;
    }
    if (ch == '+') {
        gfx_rrect_fill(c, x + 2, y + MID, W - 4, T, 2, col);
        gfx_rrect_fill(c, x + W / 2 - 2, y + 6, T, 16, 2, col);
        return;
    }
    if (ch == '.') {
        gfx_rrect_fill(c, x + 2, y + H - 5, 5, 5, 2, col);
        return;
    }
    if (ch < '0' || ch > '9') {
        gfx_text(c, x + 2, y + 4, (char[]){ch, 0}, col, 3, 1);
        return;
    }
    {
        uint8_t m = segs[ch - '0'];
        /* Rounded outer silhouette built from crisp overlapping thick bars */
        if (m & 0x01) gfx_rrect_fill(c, x + 1, y, W - 2, T, 2, col);             /* top */
        if (m & 0x08) gfx_rrect_fill(c, x + 1, y + H - T, W - 2, T, 2, col);     /* bottom */
        if (m & 0x40) gfx_rrect_fill(c, x + 1, y + MID, W - 2, T, 2, col);       /* middle */
        if (m & 0x20) gfx_rrect_fill(c, x, y + 1, T, MID + 2, 2, col);           /* top-left */
        if (m & 0x02) gfx_rrect_fill(c, x + W - T, y + 1, T, MID + 2, 2, col);   /* top-right */
        if (m & 0x10) gfx_rrect_fill(c, x, y + MID + 1, T, H - MID - 2, 2, col); /* bot-left */
        if (m & 0x04) gfx_rrect_fill(c, x + W - T, y + MID + 1, T, H - MID - 2, 2, col); /* bot-right */
    }
}

static int hero_char_advance(char ch)
{
    if (ch == '.') return 9;
    if (ch == ' ') return 8;
    return 22; /* 18px glyph + 4px gap */
}

int gfx_hero_digits_width(const char *s)
{
    int w = 0;
    if (!s || !*s) return 0;
    while (*s) {
        w += hero_char_advance(*s);
        ++s;
    }
    return w - 4;
}

void gfx_hero_digits(const ui_canvas_t *c, int x, int y, const char *s, uint16_t color)
{
    if (!s) return;
    while (*s) {
        draw_hero_char(c, x, y, *s, color);
        x += hero_char_advance(*s);
        ++s;
    }
}

void gfx_hero_digits_center(const ui_canvas_t *c, int cx, int y, const char *s, uint16_t color)
{
    gfx_hero_digits(c, cx - gfx_hero_digits_width(s) / 2, y, s, color);
}

/* ---- Progress bars & meters ---- */

void gfx_bar(const ui_canvas_t *c, int x, int y, int w, int h, int permille, uint16_t fill, uint16_t track)
{
    int r = h >= 6 ? 2 : 1;
    int fw;

    if (permille < 0) permille = 0;
    if (permille > 1000) permille = 1000;
    gfx_rrect_fill(c, x, y, w, h, r, track);
    fw = (w * permille + 500) / 1000;
    if (fw > 0) {
        if (fw < r * 2) {
            gfx_rect(c, x, y, fw, h, fill);
        } else {
            gfx_rrect_fill(c, x, y, fw, h, r, fill);
        }
    }
}

void gfx_bipolar_bar(const ui_canvas_t *c, int x, int y, int w, int h, int permille_signed,
                     uint16_t pos_col, uint16_t neg_col, uint16_t track)
{
    int mid = x + w / 2;
    int half = w / 2;
    int r = h >= 6 ? 2 : 1;

    if (permille_signed < -1000) permille_signed = -1000;
    if (permille_signed > 1000) permille_signed = 1000;
    gfx_rrect_fill(c, x, y, w, h, r, track);
    if (permille_signed > 0) {
        int fw = (half * permille_signed + 500) / 1000;
        if (fw > 0) gfx_rect(c, mid, y, fw, h, pos_col);
    } else if (permille_signed < 0) {
        int fw = (half * (-permille_signed) + 500) / 1000;
        if (fw > 0) gfx_rect(c, mid - fw, y, fw, h, neg_col);
    }
    gfx_vline(c, mid, y, h, COL_SILVER);
}

void gfx_meter(const ui_canvas_t *c, int x, int y, int w, int h, uint8_t level, uint8_t peak)
{
    enum { SEGS = 12 };
    int seg_w = (w - (SEGS - 1) * 2) / SEGS;
    int lit = ((int)(level > 9 ? 9 : level) * SEGS + 4) / 9;
    int pk = ((int)(peak > 9 ? 9 : peak) * SEGS + 4) / 9;
    int i;

    if (seg_w < 2) seg_w = 2;
    for (i = 0; i < SEGS; ++i) {
        int sx = x + i * (seg_w + 2);
        uint16_t col = COL_TRACK;
        if (i < lit) {
            col = i < 7 ? COL_GREEN : (i < 10 ? COL_AMBER : COL_RED);
        } else if (pk > 0 && i == pk - 1) {
            col = i < 7 ? COL_GREEN : (i < 10 ? COL_AMBER : COL_RED);
        }
        gfx_rect(c, sx, y, seg_w, h, col);
    }
}

void gfx_vmeter(const ui_canvas_t *c, int x, int y, int w, int h, uint8_t level, uint8_t peak)
{
    enum { SEGS = 16 };
    int seg_h = (h - (SEGS - 1) * 2) / SEGS;
    int lit = ((int)(level > 9 ? 9 : level) * SEGS + 4) / 9;
    int pk = ((int)(peak > 9 ? 9 : peak) * SEGS + 4) / 9;
    int total_h;
    int base_y;
    int i;

    if (seg_h < 2) seg_h = 2;
    total_h = SEGS * seg_h + (SEGS - 1) * 2;
    base_y = y + (h + total_h) / 2;

    for (i = 0; i < SEGS; ++i) {
        int sy = base_y - (i + 1) * seg_h - i * 2;
        uint16_t col = COL_TRACK;
        if (i < lit) {
            col = i < 10 ? COL_GREEN : (i < 14 ? COL_AMBER : COL_RED);
        } else if (pk > 0 && i == pk - 1) {
            col = i < 10 ? COL_GREEN : (i < 14 ? COL_AMBER : COL_RED);
        }
        gfx_rect(c, x, sy, w, seg_h, col);
    }
}

/* ---- Crisp icons ---- */

void gfx_icon_chevron_right(const ui_canvas_t *c, int x, int y, uint16_t color)
{
    gfx_rect(c, x,     y,     2, 2, color);
    gfx_rect(c, x + 2, y + 2, 2, 2, color);
    gfx_rect(c, x + 4, y + 4, 2, 2, color);
    gfx_rect(c, x + 2, y + 6, 2, 2, color);
    gfx_rect(c, x,     y + 8, 2, 2, color);
}

void gfx_icon_chevron_left(const ui_canvas_t *c, int x, int y, uint16_t color)
{
    gfx_rect(c, x + 4, y,     2, 2, color);
    gfx_rect(c, x + 2, y + 2, 2, 2, color);
    gfx_rect(c, x,     y + 4, 2, 2, color);
    gfx_rect(c, x + 2, y + 6, 2, 2, color);
    gfx_rect(c, x + 4, y + 8, 2, 2, color);
}

void gfx_icon_arrow_left_lg(const ui_canvas_t *c, int x, int y, uint16_t color)
{
    /* 12x20 bold left arrow */
    int i;
    for (i = 0; i < 10; ++i) {
        gfx_rect(c, x + (9 - i), y + i, 3, 2, color);
        gfx_rect(c, x + (9 - i), y + 18 - i, 3, 2, color);
    }
}

void gfx_icon_arrow_right_lg(const ui_canvas_t *c, int x, int y, uint16_t color)
{
    /* 12x20 bold right arrow */
    int i;
    for (i = 0; i < 10; ++i) {
        gfx_rect(c, x + i, y + i, 3, 2, color);
        gfx_rect(c, x + i, y + 18 - i, 3, 2, color);
    }
}

void gfx_icon_check(const ui_canvas_t *c, int x, int y, uint16_t color)
{
    gfx_rect(c, x,      y + 8,  4, 4, color);
    gfx_rect(c, x + 4,  y + 12, 4, 4, color);
    gfx_rect(c, x + 8,  y + 8,  4, 4, color);
    gfx_rect(c, x + 12, y + 4,  4, 4, color);
    gfx_rect(c, x + 16, y,      4, 4, color);
}

void gfx_icon_circle_fill(const ui_canvas_t *c, int cx, int cy, int r, uint16_t color)
{
    int dy, dx;
    for (dy = -r; dy <= r; ++dy) {
        for (dx = -r; dx <= r; ++dx) {
            if (dx * dx + dy * dy <= r * r) {
                gfx_rect(c, cx + dx, cy + dy, 1, 1, color);
            }
        }
    }
}

void gfx_icon_power(const ui_canvas_t *c, int cx, int cy, uint16_t color, uint16_t bg)
{
    /* 18x18 crisp power symbol: outer ring + inner cut + top gap + vertical stem */
    gfx_icon_circle_fill(c, cx, cy, 8, color);
    gfx_icon_circle_fill(c, cx, cy, 5, bg);
    gfx_rect(c, cx - 3, cy - 9, 7, 6, bg);
    gfx_rect(c, cx - 1, cy - 9, 3, 9, color);
}

void gfx_icon_speaker(const ui_canvas_t *c, int x, int y, uint16_t color)
{
    /* 22x20 bold speaker + sound waves */
    gfx_rect(c, x,      y + 6, 5, 8,  color);
    gfx_rect(c, x + 5,  y + 4, 2, 12, color);
    gfx_rect(c, x + 7,  y + 2, 2, 16, color);
    gfx_rect(c, x + 9,  y,     3, 20, color);
    /* Wave 1 */
    gfx_rect(c, x + 15, y + 5, 2, 10, color);
    /* Wave 2 */
    gfx_rect(c, x + 19, y + 2, 3, 16, color);
}

void gfx_icon_swap(const ui_canvas_t *c, int x, int y, uint16_t color)
{
    /* 22x20 bold opposing swap arrows with clean center gap */
    /* Top arrow -> (y..y+8) */
    gfx_rect(c, x,      y + 3,  16, 3, color);
    gfx_rect(c, x + 14, y,      3,  9, color);
    gfx_rect(c, x + 17, y + 2,  3,  5, color);
    gfx_rect(c, x + 20, y + 3,  2,  3, color);
    /* Bottom arrow <- (y+11..y+19) */
    gfx_rect(c, x + 6,  y + 14, 16, 3, color);
    gfx_rect(c, x + 5,  y + 11, 3,  9, color);
    gfx_rect(c, x + 2,  y + 13, 3,  5, color);
    gfx_rect(c, x,      y + 14, 2,  3, color);
}

void gfx_icon_gear(const ui_canvas_t *c, int cx, int cy, uint16_t color, uint16_t bg)
{
    /* 22x22 bold 8-tooth gear */
    gfx_rect(c, cx - 3, cy - 11, 7, 23, color);
    gfx_rect(c, cx - 11, cy - 3, 23, 7, color);
    gfx_rect(c, cx - 8, cy - 8, 17, 17, color);
    gfx_icon_circle_fill(c, cx, cy, 8, color);
    gfx_icon_circle_fill(c, cx, cy, 4, bg);
}

void gfx_icon_eq(const ui_canvas_t *c, int x, int y, uint16_t color)
{
    /* 16x14 3-slider EQ icon */
    gfx_rect(c, x + 2,  y,     2, 14, color);
    gfx_rect(c, x,      y + 3, 6, 3,  color);
    gfx_rect(c, x + 8,  y,     2, 14, color);
    gfx_rect(c, x + 6,  y + 8, 6, 3,  color);
    gfx_rect(c, x + 14, y,     2, 14, color);
    gfx_rect(c, x + 12, y + 4, 6, 3,  color);
}

void gfx_icon_bypass(const ui_canvas_t *c, int cx, int cy, uint16_t color, uint16_t bg)
{
    /* 18x18 circle with diagonal slash */
    int i;
    gfx_icon_circle_fill(c, cx, cy, 9, color);
    gfx_icon_circle_fill(c, cx, cy, 6, bg);
    for (i = -6; i <= 6; ++i) {
        gfx_rect(c, cx + i - 1, cy + i - 1, 3, 3, color);
    }
}

void gfx_pill(const ui_canvas_t *c, int x, int y, int w, int h, uint16_t bg, uint16_t fg, const char *label)
{
    gfx_rrect_fill(c, x, y, w, h, 4, bg);
    if (label && label[0]) {
        gfx_text_center(c, x + w / 2, y + (h - 14) / 2, label, fg, 2, 1);
    }
}
