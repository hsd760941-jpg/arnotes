#include "render.h"
#include "arabic.h"
#include "config.h"
#include "font_ar.h"
#include <gint/display.h>
#include <string.h>

int r_draw_glyph(int x, int y, uint16_t cp, uint16_t color, int clip_top, int clip_bot)
{
    const ar_glyph_t *g = font_ar_get(cp);
    int w = g->width;
    if (w <= 0) return 0;

    if (clip_top < 0) clip_top = 0;
    if (clip_bot > DHEIGHT) clip_bot = DHEIGHT;

    /* Quick reject outside viewport */
    if (y + FONT_CELL_H <= clip_top || y >= clip_bot) return w;
    if (x + w <= 0 || x >= DWIDTH) return w;

    int row_start = (y < clip_top) ? (clip_top - y) : 0;
    int row_end   = (y + FONT_CELL_H > clip_bot) ? (clip_bot - y) : FONT_CELL_H;
    int col_start = (x < 0) ? -x : 0;
    int col_end   = (x + w > DWIDTH) ? (DWIDTH - x) : w;

    uint16_t *vram = gint_vram;
    for (int ry = row_start; ry < row_end; ry++) {
        uint16_t bits = g->rows[ry];
        if (!bits) continue;
        uint16_t *dst = &vram[(y + ry) * DWIDTH + x];
        for (int rx = col_start; rx < col_end; rx++) {
            if (bits & (1U << (FONT_CELL_W - 1 - rx))) {
                dst[rx] = color;
            }
        }
    }

    return w;
}

static uint16_t g_render_glyphs[MAX_LINE_GLYPHS];

void r_draw_text_box(int x_left, int x_right, int y, const char *utf8, size_t len,
                     uint16_t color, int clip_top, int clip_bot, int force_ltr)
{
    if (!utf8 || len == 0) return;

    int n = ar_shape_line(utf8, len, g_render_glyphs, MAX_LINE_GLYPHS);
    if (n <= 0) return;

    int is_rtl = ar_reorder_visual(g_render_glyphs, n, force_ltr);

    int total_w = 0;
    for (int i = 0; i < n; i++) {
        total_w += font_ar_get(g_render_glyphs[i])->width;
    }

    int box_w = x_right - x_left;
    int x = is_rtl ? (x_right - total_w) : x_left;

    /* If text overflows box on RTL, keep right-hand beginning visible */
    if (total_w > box_w && is_rtl) {
        x = x_right - total_w;
    }

    for (int i = 0; i < n; i++) {
        const ar_glyph_t *g = font_ar_get(g_render_glyphs[i]);
        if (x >= x_left - FONT_CELL_W && x < x_right) {
            r_draw_glyph(x, y, g_render_glyphs[i], color, clip_top, clip_bot);
        }
        x += g->width;
        if (x >= x_right) break;
    }
}

void r_draw_text_line(int y, const char *utf8, size_t len, uint16_t color,
                      int clip_top, int clip_bot, int force_ltr, int indent_px)
{
    r_draw_text_box(MARGIN_L + indent_px, SCREEN_W - MARGIN_R - indent_px,
                    y, utf8, len, color, clip_top, clip_bot, force_ltr);
}

int r_draw_ascii(int x, int y, const char *s, uint16_t color)
{
    if (!s) return x;
    while (*s) {
        uint8_t ch = (uint8_t)*s++;
        if (ch < 0x20 || ch > 0x7E) ch = '?';
        x += r_draw_glyph(x, y, ch, color, 0, DHEIGHT);
    }
    return x;
}

int r_measure_ascii(const char *s)
{
    if (!s) return 0;
    int w = 0;
    while (*s) {
        uint8_t ch = (uint8_t)*s++;
        if (ch < 0x20 || ch > 0x7E) ch = '?';
        w += font_ar_get(ch)->width;
    }
    return w;
}

void r_clear(void)
{
    dclear(COL_BG);
}

void r_draw_topbar(const char *left_ascii, const char *right_ascii)
{
    drect(0, 0, SCREEN_W - 1, TOP_BAR_H - 1, COL_BG_BAR);
    drect(0, TOP_BAR_H - 1, SCREEN_W - 1, TOP_BAR_H - 1, COL_BORDER);

    int ty = 2;
    int right_w = right_ascii ? r_measure_ascii(right_ascii) : 0;
    if (right_ascii && right_w > 0) {
        r_draw_ascii(SCREEN_W - 6 - right_w, ty, right_ascii, COL_H2);
    }

    if (left_ascii) {
        int max_x = SCREEN_W - 12 - right_w;
        int x = 6;
        while (*left_ascii && x < max_x) {
            uint8_t ch = (uint8_t)*left_ascii++;
            if (ch < 0x20 || ch > 0x7E) ch = '?';
            const ar_glyph_t *g = font_ar_get(ch);
            if (x + g->width > max_x) break;
            r_draw_glyph(x, ty, ch, COL_H1, 0, TOP_BAR_H - 1);
            x += g->width;
        }
    }
}

void r_draw_fkeybar(const char *f1, const char *f2, const char *f3,
                    const char *f4, const char *f5, const char *f6)
{
    const char *labels[6] = { f1, f2, f3, f4, f5, f6 };
    int y0 = SCREEN_H - BOT_BAR_H;
    int cell_w = SCREEN_W / 6;

    drect(0, y0, SCREEN_W - 1, SCREEN_H - 1, COL_BG_BAR);
    drect(0, y0, SCREEN_W - 1, y0, COL_BORDER);

    for (int i = 0; i < 6; i++) {
        int x0 = i * cell_w;
        int x1 = (i == 5) ? (SCREEN_W - 1) : (x0 + cell_w - 1);
        if (i > 0) {
            drect(x0, y0 + 2, x0, SCREEN_H - 2, COL_BORDER);
        }
        if (labels[i] && labels[i][0]) {
            int lw = r_measure_ascii(labels[i]);
            int tx = x0 + (x1 - x0 + 1 - lw) / 2;
            r_draw_ascii(tx, y0 + 1, labels[i], COL_TEXT);
        }
    }
}

void r_draw_scrollbar(int scroll_px, int max_scroll_px, int view_h)
{
    if (max_scroll_px <= 0 || view_h <= 8) return;

    int sx = SCREEN_W - 5;
    int sy = VIEW_TOP;
    drect(sx, sy, sx + 2, sy + view_h - 1, COL_SCROLL_TRK);

    int total_h = view_h + max_scroll_px;
    int thumb_h = (view_h * view_h) / total_h;
    if (thumb_h < 12) thumb_h = 12;
    if (thumb_h > view_h) thumb_h = view_h;

    int travel = view_h - thumb_h;
    int thumb_y = sy + (int)(((long)scroll_px * travel) / max_scroll_px);
    drect(sx, thumb_y, sx + 2, thumb_y + thumb_h - 1, COL_SCROLL_THB);
}
