#include "viewer.h"
#include "arabic.h"
#include "calc_launcher.h"
#include "font_ar.h"
#include "fs.h"
#include "render.h"
#include "search.h"
#include <gint/display.h>
#include <gint/keyboard.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int doc_push_line(doc_t *doc, uint32_t off, uint16_t len, uint8_t flags, uint8_t indent_px)
{
    if (doc->line_count >= MAX_VISUAL_LINES) return -1;
    if (doc->line_count >= doc->line_cap) {
        int new_cap = (doc->line_cap == 0) ? 256 : (doc->line_cap * 2);
        if (new_cap > MAX_VISUAL_LINES) new_cap = MAX_VISUAL_LINES;
        line_span_t *p = (line_span_t *)realloc(doc->lines, (size_t)new_cap * sizeof(line_span_t));
        if (!p) return -1;
        doc->lines = p;
        doc->line_cap = new_cap;
    }
    line_span_t *ln = &doc->lines[doc->line_count++];
    ln->off = off;
    ln->len = len;
    ln->flags = flags;
    ln->indent_px = indent_px;
    return 0;
}

static int doc_push_heading(doc_t *doc, uint32_t visual_line, uint32_t off, uint16_t len, uint8_t level)
{
    if (doc->heading_count >= MAX_HEADINGS) return -1;
    if (doc->heading_count >= doc->heading_cap) {
        int new_cap = (doc->heading_cap == 0) ? 32 : (doc->heading_cap * 2);
        if (new_cap > MAX_HEADINGS) new_cap = MAX_HEADINGS;
        heading_t *p = (heading_t *)realloc(doc->headings, (size_t)new_cap * sizeof(heading_t));
        if (!p) return -1;
        doc->headings = p;
        doc->heading_cap = new_cap;
    }
    heading_t *h = &doc->headings[doc->heading_count++];
    h->visual_line = visual_line;
    h->off = off;
    h->len = len;
    h->level = level;
    return 0;
}

static void doc_wrap_all(doc_t *doc)
{
    size_t pos = 0;
    while (pos <= doc->text_len) {
        size_t nl = pos;
        while (nl < doc->text_len && doc->text[nl] != '\n') nl++;
        size_t raw_len = nl - pos;
        const char *line = doc->text + pos;

        while (raw_len > 0 && line[raw_len - 1] == ' ') raw_len--;

        size_t lead = 0;
        while (lead < raw_len && line[lead] == ' ') lead++;

        uint8_t base_flags = 0;
        uint8_t indent_px = 0;
        size_t content_off = pos;
        size_t content_len = raw_len;

        if (lead < raw_len && line[lead] == '#') {
            int hashes = 0;
            while (lead + (size_t)hashes < raw_len && line[lead + hashes] == '#') hashes++;
            int level = (hashes >= 3) ? 3 : hashes;
            base_flags = (level == 1) ? LINE_FLAG_H1 : ((level == 2) ? LINE_FLAG_H2 : LINE_FLAG_H3);

            size_t h_off = lead + (size_t)hashes;
            while (h_off < raw_len && line[h_off] == ' ') h_off++;
            size_t h_len = (h_off < raw_len) ? (raw_len - h_off) : raw_len;
            uint32_t h_abs = (uint32_t)(pos + (h_off < raw_len ? h_off : 0));
            if (h_len > 0xFFFF) h_len = 0xFFFF;
            doc_push_heading(doc, (uint32_t)doc->line_count, h_abs, (uint16_t)h_len, (uint8_t)level);

            content_off = pos + h_off;
            content_len = (h_off < raw_len) ? (raw_len - h_off) : 0;
            if (content_len == 0) {
                content_off = pos;
                content_len = raw_len;
            }
        } else if (lead + 1 < raw_len && line[lead] == '-' && line[lead + 1] == ' ') {
            base_flags = LINE_FLAG_BULLET;
            indent_px = 14;
            content_off = pos + lead + 2;
            content_len = raw_len - (lead + 2);
        } else if (lead + 3 <= raw_len &&
                   (uint8_t)line[lead] == 0xE2 &&
                   (uint8_t)line[lead + 1] == 0x80 &&
                   (uint8_t)line[lead + 2] == 0xA2) { /* UTF-8 '•' */
            base_flags = LINE_FLAG_BULLET;
            indent_px = 14;
            size_t skip = lead + 3;
            if (skip < raw_len && line[skip] == ' ') skip++;
            content_off = pos + skip;
            content_len = raw_len - skip;
        }

        if (content_len > 0 && ar_has_rtl(doc->text + content_off, content_len)) {
            base_flags |= LINE_FLAG_RTL;
        }

        if (content_len == 0) {
            doc_push_line(doc, (uint32_t)content_off, 0, base_flags, indent_px);
        } else {
            int max_px = TEXT_W - indent_px;
            if (max_px < 40) max_px = 40;
            size_t sub = 0;
            int first = 1;
            while (sub < content_len) {
                size_t take = ar_find_wrap_len(doc->text + content_off + sub,
                                               content_len - sub, max_px);
                if (take == 0) break;
                size_t trim = take;
                while (trim > 0 && doc->text[content_off + sub + trim - 1] == ' ') trim--;
                uint16_t chunk_len = (trim > 0xFFFF) ? 0xFFFF : (uint16_t)trim;
                uint8_t flags = base_flags | (first ? 0 : LINE_FLAG_CONT);
                if (doc_push_line(doc, (uint32_t)(content_off + sub), chunk_len, flags, indent_px) < 0)
                    break;
                sub += take;
                while (sub < content_len && doc->text[content_off + sub] == ' ') sub++;
                first = 0;
            }
        }

        if (nl >= doc->text_len) break;
        pos = nl + 1;
    }

    int total_h = doc->line_count * LINE_H;
    doc->max_scroll_y = (total_h > VIEW_H) ? (total_h - VIEW_H) : 0;
    doc->scroll_y = 0;
}

int doc_open(doc_t *doc, const char *posix_path, const char *display_name)
{
    memset(doc, 0, sizeof(*doc));
    strncpy(doc->title, display_name, MAX_NAME_LEN - 1);
    doc->title[MAX_NAME_LEN - 1] = '\0';

    int err = fs_read_file(posix_path, &doc->text, &doc->text_len, &doc->truncated);
    if (err < 0) return err;

    doc_wrap_all(doc);
    return 0;
}

void doc_close(doc_t *doc)
{
    if (doc->text) free(doc->text);
    if (doc->lines) free(doc->lines);
    if (doc->headings) free(doc->headings);
    memset(doc, 0, sizeof(*doc));
}

static void doc_clamp_scroll(doc_t *doc)
{
    if (doc->scroll_y < 0) doc->scroll_y = 0;
    if (doc->scroll_y > doc->max_scroll_y) doc->scroll_y = doc->max_scroll_y;
}

static void doc_scroll_to_line(doc_t *doc, int line_idx)
{
    doc->scroll_y = line_idx * LINE_H;
    doc_clamp_scroll(doc);
}

static int line_matches_query(const doc_t *doc, int line_idx, const char *query)
{
    const line_span_t *ln = &doc->lines[line_idx];
    if (ln->len > 0 && search_contains_norm(doc->text + ln->off, ln->len, query)) {
        return 1;
    }
    if ((ln->flags & LINE_FLAG_HEADING) && !(ln->flags & LINE_FLAG_CONT)) {
        uint32_t raw_start = ln->off;
        while (raw_start > 0 && doc->text[raw_start - 1] != '\n') raw_start--;
        size_t raw_len = (size_t)((ln->off + ln->len) - raw_start);
        if (search_contains_norm(doc->text + raw_start, raw_len, query)) {
            return 1;
        }
    }
    return 0;
}

static int doc_count_matches(const doc_t *doc, const char *query)
{
    if (!query || query[0] == '\0') return 0;
    int hits = 0;
    for (int i = 0; i < doc->line_count && hits < MAX_MATCHES; i++) {
        if (line_matches_query(doc, i, query)) hits++;
    }
    return hits;
}

static int line_is_match(const doc_t *doc, int line_idx, int *is_current)
{
    *is_current = 0;
    if (doc->match_count <= 0) return 0;
    for (int i = 0; i < doc->match_count; i++) {
        if ((int)doc->matches[i] == line_idx) {
            if (i == doc->match_idx) *is_current = 1;
            return 1;
        }
    }
    return 0;
}

static void doc_run_search(doc_t *doc, const char *query)
{
    strncpy(doc->search_query, query, MAX_SEARCH_LEN - 1);
    doc->search_query[MAX_SEARCH_LEN - 1] = '\0';
    doc->match_count = 0;
    doc->match_idx = 0;

    if (doc->search_query[0] == '\0') return;

    for (int i = 0; i < doc->line_count && doc->match_count < MAX_MATCHES; i++) {
        if (line_matches_query(doc, i, doc->search_query)) {
            doc->matches[doc->match_count++] = (uint32_t)i;
        }
    }

    if (doc->match_count > 0) {
        doc_scroll_to_line(doc, (int)doc->matches[0]);
    }
}

/* Static BSS scratch buffers for minimal stack usage */
static char g_hdr_left[112];
static uint16_t g_tile_glyphs[16];
static char g_pick_buf[MAX_SEARCH_LEN];

static void viewer_draw(const doc_t *doc)
{
    r_clear();

    char right[40];
    if (doc->search_query[0] != '\0') {
        if (doc->match_count > 0) {
            snprintf(right, sizeof(right), "%d/%d", doc->match_idx + 1, doc->match_count);
        } else {
            snprintf(right, sizeof(right), "0/0");
        }
    } else if (doc->max_scroll_y > 0) {
        int pct = (doc->scroll_y * 100) / doc->max_scroll_y;
        snprintf(right, sizeof(right), "%d%%", pct);
    } else {
        snprintf(right, sizeof(right), "100%%");
    }

    if (doc->truncated) {
        snprintf(g_hdr_left, sizeof(g_hdr_left), "%s [512K]", doc->title);
    } else {
        snprintf(g_hdr_left, sizeof(g_hdr_left), "%s", doc->title);
    }
    r_draw_topbar(g_hdr_left, right);

    int first_line = doc->scroll_y / LINE_H;
    int last_line  = (doc->scroll_y + VIEW_H) / LINE_H + 1;
    if (first_line < 0) first_line = 0;
    if (last_line >= doc->line_count) last_line = doc->line_count - 1;

    for (int i = first_line; i <= last_line; i++) {
        const line_span_t *ln = &doc->lines[i];
        int y = VIEW_TOP + i * LINE_H - doc->scroll_y;
        if (y + LINE_H <= VIEW_TOP || y >= VIEW_BOTTOM) continue;

        /* Highlight search matches clearly */
        int is_cur = 0;
        if (line_is_match(doc, i, &is_cur)) {
            int hy0 = (y < VIEW_TOP) ? VIEW_TOP : y;
            int hy1 = (y + LINE_H - 1 >= VIEW_BOTTOM) ? (VIEW_BOTTOM - 1) : (y + LINE_H - 1);
            drect(0, hy0, SCREEN_W - 8, hy1, is_cur ? COL_MATCH_CUR : COL_MATCH_BG);
            if (is_cur) {
                drect(0, hy0, 2, hy1, COL_H1);
            }
        }

        uint16_t color = COL_TEXT;
        if (ln->flags & LINE_FLAG_H1) color = COL_H1;
        else if (ln->flags & LINE_FLAG_H2) color = COL_H2;
        else if (ln->flags & LINE_FLAG_H3) color = COL_H3;

        /* Heading accent bar on the right edge */
        if (ln->flags & LINE_FLAG_HEADING) {
            int by0 = (y + 2 < VIEW_TOP) ? VIEW_TOP : (y + 2);
            int by1 = (y + LINE_H - 3 >= VIEW_BOTTOM) ? (VIEW_BOTTOM - 1) : (y + LINE_H - 3);
            if (by0 <= by1) {
                drect(SCREEN_W - 9, by0, SCREEN_W - 8, by1, color);
            }
            if ((ln->flags & LINE_FLAG_H1) && !(ln->flags & LINE_FLAG_CONT)) {
                int uy = y + LINE_H - 1;
                if (uy >= VIEW_TOP && uy < VIEW_BOTTOM) {
                    drect(MARGIN_L, uy, SCREEN_W - MARGIN_R - 2, uy, COL_BORDER);
                }
            }
        }

        if ((ln->flags & LINE_FLAG_BULLET) && !(ln->flags & LINE_FLAG_CONT)) {
            r_draw_glyph(SCREEN_W - MARGIN_R - 8, y + 1, 0x2022, COL_BULLET, VIEW_TOP, VIEW_BOTTOM);
        }

        if (ln->len > 0) {
            int indent = ln->indent_px;
            if (ln->flags & LINE_FLAG_HEADING) indent += 6;
            int dir_mode = (ln->flags & LINE_FLAG_RTL) ? 2 : 0;
            r_draw_text_line(y + 1, doc->text + ln->off, ln->len, color,
                             VIEW_TOP, VIEW_BOTTOM, dir_mode, indent);
        }
    }

    r_draw_scrollbar(doc->scroll_y, doc->max_scroll_y, VIEW_H);

    if (doc->search_query[0] != '\0') {
        r_draw_fkeybar("Prev", "Next", "Head", "Find", "Clr", "Exit");
    } else {
        r_draw_fkeybar("PgUp", "PgDn", "Head", "Find", "", "Exit");
    }

    dupdate();
}

/* F3: Jump-to-Heading Menu */
static void viewer_headings_menu(doc_t *doc)
{
    if (doc->heading_count == 0) {
        for (;;) {
            int ar = app_is_arabic();
            int dir = ar ? 2 : 1;
            const char *m1 = ar ? "لا توجد عناوين '#'" : "No '#' headings found.";
            const char *m2 = ar ? "اضغط أي زر للعودة..." : "Press any key...";
            r_clear();
            r_draw_topbar(ar ? "Headings (0) [AR]" : "Headings (0)", "");
            r_draw_text_box(20, SCREEN_W - 20, 96, m1, strlen(m1), COL_TEXT_DIM, VIEW_TOP, VIEW_BOTTOM, dir);
            r_draw_text_box(20, SCREEN_W - 20, 118, m2, strlen(m2), COL_H2, VIEW_TOP, VIEW_BOTTOM, dir);
            r_draw_fkeybar("", "", "", "", "", "Back");
            dupdate();
            key_event_t ev;
            int grc = app_getkey(&ev);
            if (grc < 0) return;
            if (grc == 0) continue;
            return;
        }
    }

    int cur_line = doc->scroll_y / LINE_H;
    int sel = 0;
    for (int i = 0; i < doc->heading_count; i++) {
        if ((int)doc->headings[i].visual_line <= cur_line + 1) sel = i;
        else break;
    }

    const int rows_vis = VIEW_H / LINE_H;
    int top = sel - rows_vis / 2;
    if (top < 0) top = 0;

    for (;;) {
        if (sel < top) top = sel;
        if (sel >= top + rows_vis) top = sel - rows_vis + 1;
        int max_top = doc->heading_count - rows_vis;
        if (max_top < 0) max_top = 0;
        if (top > max_top) top = max_top;

        r_clear();
        char right[32];
        snprintf(right, sizeof(right), "%d/%d", sel + 1, doc->heading_count);
        r_draw_topbar("Jump to Heading", right);

        for (int r = 0; r < rows_vis; r++) {
            int idx = top + r;
            if (idx >= doc->heading_count) break;
            const heading_t *h = &doc->headings[idx];
            int y = VIEW_TOP + r * LINE_H;

            if (idx == sel) {
                drect(0, y, SCREEN_W - 8, y + LINE_H - 1, COL_BG_SEL);
            }

            uint16_t col = (h->level == 1) ? COL_H1 : ((h->level == 2) ? COL_H2 : COL_H3);
            const char *tag = (h->level == 1) ? "H1" : ((h->level == 2) ? "H2" : "H3");
            r_draw_ascii(6, y + 1, tag, col);

            int indent = (h->level - 1) * 10;
            r_draw_text_box(32, SCREEN_W - MARGIN_R - indent, y + 1,
                            doc->text + h->off, h->len, col,
                            VIEW_TOP, VIEW_BOTTOM, 0);
        }

        if (max_top > 0) {
            r_draw_scrollbar(top * LINE_H, max_top * LINE_H, VIEW_H);
        }
        r_draw_fkeybar("PgUp", "PgDn", "", "", "", "Back");
        dupdate();

        key_event_t ev;
        int grc = app_getkey(&ev);
        if (grc < 0) return;
        if (grc == 0) continue;

        if (ev.key == KEY_EXIT || ev.key == KEY_F6 || ev.key == KEY_F3) {
            return;
        } else if (ev.key == KEY_UP) {
            if (sel > 0) sel--;
        } else if (ev.key == KEY_DOWN) {
            if (sel < doc->heading_count - 1) sel++;
        } else if (ev.key == KEY_F1) {
            sel -= rows_vis;
            if (sel < 0) sel = 0;
        } else if (ev.key == KEY_F2) {
            sel += rows_vis;
            if (sel >= doc->heading_count) sel = doc->heading_count - 1;
        } else if (ev.key == KEY_EXE) {
            doc_scroll_to_line(doc, (int)doc->headings[sel].visual_line);
            return;
        }
    }
}

/* ---------- F4: Compact On-Screen Arabic + Digit Search Picker ---------- */

#define PICK_ROWS   4
#define PICK_COLS  10
#define PICK_X0     9
#define PICK_Y0    48
#define PICK_CW    36
#define PICK_CH    26
#define PICK_GX     2
#define PICK_GY     3
#define ACT_Y     166
#define ACT_H      28

/* 28 common Arabic letters + SP + BS + digits 0..9 */
static const char *const PICK_KEYS[PICK_ROWS][PICK_COLS] = {
    { "\xD8\xA7", "\xD8\xA8", "\xD8\xAA", "\xD8\xAB", "\xD8\xAC",
      "\xD8\xAD", "\xD8\xAE", "\xD8\xAF", "\xD8\xB0", "\xD8\xB1" }, /* ا ب ت ث ج ح خ د ذ ر */
    { "\xD8\xB2", "\xD8\xB3", "\xD8\xB4", "\xD8\xB5", "\xD8\xB6",
      "\xD8\xB7", "\xD8\xB8", "\xD8\xB9", "\xD8\xBA", "\xD9\x81" }, /* ز س ش ص ض ط ظ ع غ ف */
    { "\xD9\x82", "\xD9\x83", "\xD9\x84", "\xD9\x85", "\xD9\x86",
      "\xD9\x87", "\xD9\x88", "\xD9\x8A", "SP", "<-" },             /* ق ك ل م ن ه و ي SP <- */
    { "0", "1", "2", "3", "4", "5", "6", "7", "8", "9" },
};

/* English A-Z + SP + BS + digits 0..9 (shown when OPTN toggles to EN) */
static const char *const PICK_KEYS_EN[PICK_ROWS][PICK_COLS] = {
    { "A", "B", "C", "D", "E", "F", "G", "H", "I", "J" },
    { "K", "L", "M", "N", "O", "P", "Q", "R", "S", "T" },
    { "U", "V", "W", "X", "Y", "Z", "-", "_", "SP", "<-" },
    { "0", "1", "2", "3", "4", "5", "6", "7", "8", "9" },
};

static void draw_rect_outline(int x0, int y0, int x1, int y1, uint16_t fill, uint16_t bdr)
{
    drect(x0, y0, x1, y1, fill);
    drect(x0, y0, x1, y0, bdr);
    drect(x0, y1, x1, y1, bdr);
    drect(x0, y0, x0, y1, bdr);
    drect(x1, y0, x1, y1, bdr);
}

static void draw_tile_centered(int x0, int y0, int w, int h, const char *utf8, uint16_t col)
{
    int n = ar_shape_line(utf8, strlen(utf8), g_tile_glyphs, 16);
    if (n <= 0) return;
    int tw = 0;
    for (int i = 0; i < n; i++) tw += font_ar_get(g_tile_glyphs[i])->width;
    int tx = x0 + (w - tw) / 2;
    int ty = y0 + (h - FONT_CELL_H) / 2;
    for (int i = 0; i < n; i++) {
        tx += r_draw_glyph(tx, ty, g_tile_glyphs[i], col, y0, y0 + h);
    }
}

static void query_append(char *buf, size_t *len, const char *s)
{
    size_t sl = strlen(s);
    if (*len + sl >= MAX_SEARCH_LEN) return;
    memcpy(buf + *len, s, sl);
    *len += sl;
    buf[*len] = '\0';
}

static void viewer_search_dialog(doc_t *doc)
{
    strncpy(g_pick_buf, doc->search_query, MAX_SEARCH_LEN - 1);
    g_pick_buf[MAX_SEARCH_LEN - 1] = '\0';
    size_t len = strlen(g_pick_buf);

    int row = 0;
    int col = 0;
    int hits = doc_count_matches(doc, g_pick_buf);

    for (;;) {
        int ar = app_is_arabic();
        const char *const (*grid)[PICK_COLS] = ar ? PICK_KEYS : PICK_KEYS_EN;

        r_clear();

        char right[24];
        if (len == 0) {
            snprintf(right, sizeof(right), ar ? "AR / 0-9" : "EN / 0-9");
        } else {
            snprintf(right, sizeof(right), "%d hits", hits);
        }
        r_draw_topbar(ar ? "Find in Note [AR]" : "Find in Note [EN]", right);

        /* Query display box */
        draw_rect_outline(9, 23, SCREEN_W - 10, 44, COL_BG_PANEL, COL_ACCENT);
        if (len == 0) {
            r_draw_ascii(16, 26, "Pick letters or press 0-9...", COL_TEXT_DIM);
        } else {
            r_draw_text_box(16, SCREEN_W - 16, 25, g_pick_buf, len, COL_H1, 23, 44, 0);
        }

        /* 4x10 EN/AR + digit grid */
        for (int r = 0; r < PICK_ROWS; r++) {
            for (int c = 0; c < PICK_COLS; c++) {
                int x0 = PICK_X0 + c * (PICK_CW + PICK_GX);
                int y0 = PICK_Y0 + r * (PICK_CH + PICK_GY);
                int x1 = x0 + PICK_CW - 1;
                int y1 = y0 + PICK_CH - 1;
                int sel = (row == r && col == c);

                uint16_t fill = sel ? COL_KEY_SEL : COL_KEY_BG;
                uint16_t bdr  = sel ? COL_KEY_SEL_BDR : COL_KEY_BDR;
                uint16_t fg   = sel ? COL_H1 : ((r == 3) ? COL_H2 : COL_TEXT);

                if (r == 2 && c >= 8) {
                    fg = sel ? COL_H1 : COL_BULLET;
                }
                draw_rect_outline(x0, y0, x1, y1, fill, bdr);
                draw_tile_centered(x0, y0, PICK_CW, PICK_CH, grid[r][c], fg);
            }
        }

        /* Row 4: Action buttons (Search, Space, Backspace) */
        const int bx0[3] = { 9,   174, 282 };
        const int bw[3]  = { 161, 104, 105 };
        const char *blbl[3] = { "Search (EXE)", "Space", "Backspace" };
        for (int b = 0; b < 3; b++) {
            int sel = (row == PICK_ROWS && col == b);
            uint16_t fill = (b == 0) ? (sel ? COL_SEARCH_GOSEL : COL_SEARCH_GO)
                                     : (sel ? COL_KEY_SEL : COL_KEY_BG);
            uint16_t bdr  = (b == 0) ? (sel ? COL_H1 : COL_SEARCH_GOBDR)
                                     : (sel ? COL_KEY_SEL_BDR : COL_KEY_BDR);
            uint16_t fg   = (b == 0) ? COL_OK : (sel ? COL_H1 : COL_TEXT);
            draw_rect_outline(bx0[b], ACT_Y, bx0[b] + bw[b] - 1, ACT_Y + ACT_H - 1, fill, bdr);
            draw_tile_centered(bx0[b], ACT_Y, bw[b], ACT_H, blbl[b], fg);
        }

        r_draw_fkeybar("Add", "Space", "Del", "Clr", "Back", "Find");
        dupdate();

        key_event_t ev;
        int grc = app_getkey(&ev);
        if (grc < 0) return;
        if (grc == 0) continue;

        if (ev.key == KEY_EXIT || ev.key == KEY_F5) {
            return;
        } else if (ev.key == KEY_F6) {
            doc_run_search(doc, g_pick_buf);
            return;
        } else if (ev.key == KEY_UP) {
            if (row == 0) {
                row = PICK_ROWS;
                col = (col < 4) ? 0 : ((col < 7) ? 1 : 2);
            } else if (row == PICK_ROWS) {
                row = PICK_ROWS - 1;
                col = (col == 0) ? 2 : ((col == 1) ? 5 : 8);
            } else {
                row--;
            }
        } else if (ev.key == KEY_DOWN) {
            if (row == PICK_ROWS) {
                row = 0;
                col = (col == 0) ? 2 : ((col == 1) ? 5 : 8);
            } else if (row == PICK_ROWS - 1) {
                row = PICK_ROWS;
                col = (col < 4) ? 0 : ((col < 7) ? 1 : 2);
            } else {
                row++;
            }
        } else if (ev.key == KEY_LEFT) {
            int maxc = (row == PICK_ROWS) ? 3 : PICK_COLS;
            col = (col + maxc - 1) % maxc;
        } else if (ev.key == KEY_RIGHT) {
            int maxc = (row == PICK_ROWS) ? 3 : PICK_COLS;
            col = (col + 1) % maxc;
        } else if (ev.key == KEY_DEL || ev.key == KEY_F3) {
            if (len > 0) {
                len = utf8_backspace_len(g_pick_buf, len);
                g_pick_buf[len] = '\0';
                hits = doc_count_matches(doc, g_pick_buf);
            }
        } else if (ev.key == KEY_ACON || ev.key == KEY_F4) {
            len = 0;
            g_pick_buf[0] = '\0';
            hits = 0;
        } else if (ev.key == KEY_F2) {
            query_append(g_pick_buf, &len, " ");
            hits = doc_count_matches(doc, g_pick_buf);
        } else if (ev.key == KEY_0 || ev.key == KEY_1 || ev.key == KEY_2 ||
                   ev.key == KEY_3 || ev.key == KEY_4 || ev.key == KEY_5 ||
                   ev.key == KEY_6 || ev.key == KEY_7 || ev.key == KEY_8 ||
                   ev.key == KEY_9) {
            char ch = '0';
            switch (ev.key) {
            case KEY_0: ch = '0'; break;
            case KEY_1: ch = '1'; break;
            case KEY_2: ch = '2'; break;
            case KEY_3: ch = '3'; break;
            case KEY_4: ch = '4'; break;
            case KEY_5: ch = '5'; break;
            case KEY_6: ch = '6'; break;
            case KEY_7: ch = '7'; break;
            case KEY_8: ch = '8'; break;
            case KEY_9: ch = '9'; break;
            default: break;
            }
            char d[2] = { ch, '\0' };
            query_append(g_pick_buf, &len, d);
            hits = doc_count_matches(doc, g_pick_buf);
        } else if (ev.key == KEY_EXE || ev.key == KEY_F1) {
            if (row == PICK_ROWS) {
                if (col == 0) {
                    doc_run_search(doc, g_pick_buf);
                    return;
                } else if (col == 1) {
                    query_append(g_pick_buf, &len, " ");
                } else {
                    len = utf8_backspace_len(g_pick_buf, len);
                    g_pick_buf[len] = '\0';
                }
            } else if (row == 2 && col == 8) {
                query_append(g_pick_buf, &len, " ");
            } else if (row == 2 && col == 9) {
                len = utf8_backspace_len(g_pick_buf, len);
                g_pick_buf[len] = '\0';
            } else {
                query_append(g_pick_buf, &len, grid[row][col]);
            }
            hits = doc_count_matches(doc, g_pick_buf);
        }
    }
}

void viewer_run(doc_t *doc)
{
    for (;;) {
        viewer_draw(doc);

        key_event_t ev;
        int grc = app_getkey(&ev);
        if (grc < 0) return;
        if (grc == 0) continue;

        int search_active = (doc->search_query[0] != '\0');

        switch (ev.key) {
        case KEY_EXIT:
            /* EXIT during active search returns to normal reading first */
            if (search_active) {
                doc->search_query[0] = '\0';
                doc->match_count = 0;
                doc->match_idx = 0;
                break;
            }
            return;

        case KEY_F6:
            return;

        case KEY_UP:
            doc->scroll_y -= SCROLL_STEP_PX;
            doc_clamp_scroll(doc);
            break;

        case KEY_DOWN:
            doc->scroll_y += SCROLL_STEP_PX;
            doc_clamp_scroll(doc);
            break;

        case KEY_F1:
            if (search_active && doc->match_count > 0) {
                doc->match_idx = (doc->match_idx + doc->match_count - 1) % doc->match_count;
                doc_scroll_to_line(doc, (int)doc->matches[doc->match_idx]);
            } else {
                doc->scroll_y -= PAGE_STEP_PX;
                doc_clamp_scroll(doc);
            }
            break;

        case KEY_F2:
            if (search_active && doc->match_count > 0) {
                doc->match_idx = (doc->match_idx + 1) % doc->match_count;
                doc_scroll_to_line(doc, (int)doc->matches[doc->match_idx]);
            } else {
                doc->scroll_y += PAGE_STEP_PX;
                doc_clamp_scroll(doc);
            }
            break;

        case KEY_LEFT:
            if (search_active && doc->match_count > 0) {
                doc->match_idx = (doc->match_idx + doc->match_count - 1) % doc->match_count;
                doc_scroll_to_line(doc, (int)doc->matches[doc->match_idx]);
            }
            break;

        case KEY_RIGHT:
            if (search_active && doc->match_count > 0) {
                doc->match_idx = (doc->match_idx + 1) % doc->match_count;
                doc_scroll_to_line(doc, (int)doc->matches[doc->match_idx]);
            }
            break;

        case KEY_F3:
            viewer_headings_menu(doc);
            if (app_reset_requested()) return;
            break;

        case KEY_F4:
            viewer_search_dialog(doc);
            if (app_reset_requested()) return;
            break;

        case KEY_F5:
            if (search_active) {
                doc->search_query[0] = '\0';
                doc->match_count = 0;
                doc->match_idx = 0;
            }
            break;

        default:
            break;
        }
    }
}
