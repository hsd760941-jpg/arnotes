#ifndef ARNOTES_RENDER_H
#define ARNOTES_RENDER_H

#include <stddef.h>
#include <stdint.h>

/* Draw a single 12x16 glyph directly to gint_vram with vertical viewport clipping.
   Returns the glyph's advance width in pixels. */
int r_draw_glyph(int x, int y, uint16_t cp, uint16_t color, int clip_top, int clip_bot);

/* Draw a shaped & BiDi-reordered UTF-8 line.
   If force_ltr != 0 or line has no Arabic, left-aligns at MARGIN_L + indent_px.
   Otherwise right-aligns at SCREEN_W - MARGIN_R - indent_px. */
void r_draw_text_line(int y, const char *utf8, size_t len, uint16_t color,
                      int clip_top, int clip_bot, int force_ltr, int indent_px);

/* Draw a UTF-8 line clipped inside a custom horizontal box [x_left, x_right]. */
void r_draw_text_box(int x_left, int x_right, int y, const char *utf8, size_t len,
                     uint16_t color, int clip_top, int clip_bot, int force_ltr);

/* Draw a plain ASCII string (no shaping/BiDi, fast UI chrome). Returns ending x. */
int r_draw_ascii(int x, int y, const char *s, uint16_t color);

/* Measure width of a plain ASCII string. */
int r_measure_ascii(const char *s);

/* Clear full screen to COL_BG. */
void r_clear(void);

/* Draw top header bar with left and right ASCII labels. */
void r_draw_topbar(const char *left_ascii, const char *right_ascii);

/* Draw bottom F1..F6 function key bar (NULL or "" hides label). */
void r_draw_fkeybar(const char *f1, const char *f2, const char *f3,
                    const char *f4, const char *f5, const char *f6);

/* Draw vertical scrollbar along the right edge of the viewport. */
void r_draw_scrollbar(int scroll_px, int max_scroll_px, int view_h);

#endif /* ARNOTES_RENDER_H */
