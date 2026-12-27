#include "viewer.h"
#include "arabic.h"
#include "fs.h"
#include "input.h"
#include "render.h"
#include <gint/display.h>
#include <gint/keyboard.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int ascii_lower(int c)
{
    if (c >= 'A' && c <= 'Z') return c + ('a' - 'A');
    return c;
}

static int contains_ci(const char *hay, size_t hay_len, const char *needle)
{
    size_t nlen = strlen(needle);
    if (nlen == 0 || nlen > hay_len) return 0;
    size_t limit = hay_len - nlen;
    for (size_t i = 0; i <= limit; i++) {
        size_t j = 0;
        while (j < nlen &&
               ascii_lower((unsigned char)hay[i + j]) == ascii_lower((unsigned char)needle[j])) {
            j++;
        }
        if (j == nlen) return 1;
    }
    return 0;
}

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

        /* Trim trailing spaces */
        while (raw_len > 0 && line[raw_len - 1] == ' ') raw_len--;

        /* Detect '#' headings (allow leading spaces) */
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

            /* Record heading text (skip leading '#' and spaces for cleaner F3 menu) */
            size_t h_off = lead + (size_t)hashes;
            while (h_off < raw_len && line[h_off] == ' ') h_off++;
            size_t h_len = (h_off < raw_len) ? (raw_len - h_off) : raw_len;
            uint32_t h_abs = (uint32_t)(pos + (h_off < raw_len ? h_off : 0));
            if (h_len > 0xFFFF) h_len = 0xFFFF;
            doc_push_heading(doc, (uint32_t)doc->line_count, h_abs, (uint16_t)h_len, (uint8_t)level);

            /* Show heading content cleanly without '#' clutter, or keep it? Keeping full text
               allows F4 search for '#' tags as well as displaying exact text. */
            content_off = pos + h_off;
            content_len = (h_off < raw_len) ? (raw_len - h_off) : 0;
            /* Keep raw line offset if empty heading like "#" */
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
        const line_span_t *ln = &doc->lines[i];
        int matched = 0;

        /* Match visible wrapped line */
        if (ln->len > 0 && contains_ci(doc->text + ln->off, ln->len, doc->search_query)) {
            matched = 1;
        }

        /* Also allow searching raw '#' prefix for headings (e.g. "# ", "##", "#CH1") */
        if (!matched && (ln->flags & LINE_FLAG_HEADING) && !(ln->flags & LINE_FLAG_CONT)) {
            uint32_t raw_start = ln->off;
            while (raw_start > 0 && doc->text[raw_start - 1] != '\n') raw_start--;
            size_t raw_len = (size_t)((ln->off + ln->len) - raw_start);
            if (contains_ci(doc->text + raw_start, raw_len, doc->search_query))
                matched = 1;
        }

        if (matched) {
            doc->matches[doc->match_count++] = (uint32_t)i;
        }
    }

    if (doc->match_count > 0) {
        doc_scroll_to_line(doc, (int)doc->matches[0]);
    }
}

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
        int pct = (int)(((long)doc->scroll_y * 100) / doc->max_scroll_y);
        snprintf(right, sizeof(right), "%d%%", pct);
    } else {
        snprintf(right, sizeof(right), "100%%");
    }

    char left[112];
    if (doc->truncated) {
        snprintf(left, sizeof(left), "%s [512K]", doc->title);
    } else {
        snprintf(left, sizeof(left), "%s", doc->title);
    }
    r_draw_topbar(left, right);

    int first_line = doc->scroll_y / LINE_H;
    int last_line  = (doc->scroll_y + VIEW_H) / LINE_H + 1;
    if (first_line < 0) first_line = 0;
    if (last_line >= doc->line_count) last_line = doc->line_count - 1;

    for (int i = first_line; i <= last_line; i++) {
        const line_span_t *ln = &doc->lines[i];
        int y = VIEW_TOP + i * LINE_H - doc->scroll_y;
        if (y + LINE_H <= VIEW_TOP || y >= VIEW_BOTTOM) continue;

        /* Highlight search matches */
        int is_cur = 0;
        if (line_is_match(doc, i, &is_cur)) {
            int hy0 = (y < VIEW_TOP) ? VIEW_TOP : y;
            int hy1 = (y + LINE_H - 1 >= VIEW_BOTTOM) ? (VIEW_BOTTOM - 1) : (y + LINE_H - 1);
            drect(0, hy0, SCREEN_W - 8, hy1, is_cur ? COL_MATCH_CUR : COL_MATCH_BG);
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
            /* Subtle underline under H1 */
            if ((ln->flags & LINE_FLAG_H1) && !(ln->flags & LINE_FLAG_CONT)) {
                int uy = y + LINE_H - 1;
                if (uy >= VIEW_TOP && uy < VIEW_BOTTOM) {
                    drect(MARGIN_L, uy, SCREEN_W - MARGIN_R - 2, uy, COL_BORDER);
                }
            }
        }

        /* Bullet dot on the right side for RTL bullet items */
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
        r_clear();
        r_draw_topbar("Headings (0)", "");
        r_draw_ascii(90, 96, "No '#' headings found.", COL_TEXT_DIM);
        r_draw_ascii(115, 118, "Press any key...", COL_H2);
        r_draw_fkeybar("", "", "", "", "", "Back");
        dupdate();
        getkey();
        return;
    }

    /* Pre-select heading nearest current scroll position */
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

        key_event_t ev = getkey_opt(GETKEY_DEFAULT | GETKEY_REP_ARROWS, NULL);
        if (ev.type != KEYEV_DOWN && ev.type != KEYEV_HOLD) continue;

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

/* F4: Search Dialog (ASCII / numbers / heading tags) */
static void viewer_search_dialog(doc_t *doc)
{
    char buf[MAX_SEARCH_LEN];
    strncpy(buf, doc->search_query, MAX_SEARCH_LEN - 1);
    buf[MAX_SEARCH_LEN - 1] = '\0';
    int len = (int)strlen(buf);
    int alpha_mode = 1; /* Start in [ABC] for easy tag/word entry */

    for (;;) {
        r_clear();
        r_draw_topbar("Search (ASCII / Tags)", alpha_mode ? "[ABC]" : "[123]");

        /* Input panel */
        drect(16, 46, SCREEN_W - 16, 134, COL_BG_PANEL);
        drect(16, 46, SCREEN_W - 16, 46, COL_ACCENT);
        drect(16, 134, SCREEN_W - 16, 134, COL_BORDER);
        drect(16, 46, 16, 134, COL_BORDER);
        drect(SCREEN_W - 16, 46, SCREEN_W - 16, 134, COL_BORDER);

        r_draw_ascii(28, 56, "Query (case-insensitive):", COL_TEXT_DIM);

        /* Text input box */
        drect(28, 78, SCREEN_W - 28, 102, COL_BG);
        drect(28, 78, SCREEN_W - 28, 78, COL_ACCENT);
        drect(28, 102, SCREEN_W - 28, 102, COL_ACCENT);
        int cx = r_draw_ascii(34, 82, buf, COL_H1);
        drect(cx + 1, 82, cx + 2, 97, COL_H2);

        r_draw_ascii(28, 110, "EXE: Search   ALPHA/F6: Mode   DEL: Back", COL_TEXT_DIM);
        r_draw_ascii(28, 148, "Tip: Search CH1, EQ1, Newton, 9.81, or #", COL_TEXT_DIM);

        r_draw_fkeybar("", "", "", "", "#", alpha_mode ? "123" : "ABC");
        dupdate();

        key_event_t ev = getkey_opt(GETKEY_DEFAULT, NULL);
        if (ev.type != KEYEV_DOWN) continue;

        if (ev.key == KEY_EXIT) {
            return;
        } else if (ev.key == KEY_ALPHA || ev.key == KEY_F6) {
            alpha_mode = !alpha_mode;
        } else if (ev.key == KEY_F5) {
            if (len < MAX_SEARCH_LEN - 1) {
                buf[len++] = '#';
                buf[len] = '\0';
            }
        } else if (ev.key == KEY_DEL) {
            if (len > 0) buf[--len] = '\0';
        } else if (ev.key == KEY_ACON) {
            len = 0;
            buf[0] = '\0';
        } else if (ev.key == KEY_EXE) {
            doc_run_search(doc, buf);
            return;
        } else {
            char ch = input_key_to_ascii(ev.key, alpha_mode);
            if (ch != 0 && len < MAX_SEARCH_LEN - 1) {
                buf[len++] = ch;
                buf[len] = '\0';
            }
        }
    }
}

void viewer_run(doc_t *doc)
{
    for (;;) {
        viewer_draw(doc);

        key_event_t ev = getkey_opt(GETKEY_DEFAULT | GETKEY_REP_ARROWS, NULL);
        if (ev.type != KEYEV_DOWN && ev.type != KEYEV_HOLD) continue;

        int search_active = (doc->search_query[0] != '\0');

        switch (ev.key) {
        case KEY_EXIT:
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
            break;

        case KEY_F4:
            viewer_search_dialog(doc);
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
