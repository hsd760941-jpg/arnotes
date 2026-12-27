#include "config.h"
#include "fs.h"
#include "render.h"
#include "search.h"
#include "viewer.h"
#include <gint/display.h>
#include <gint/keyboard.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    char cwd[MAX_PATH_LEN];
    char start_root[MAX_PATH_LEN];
    char status_msg[96];
    fs_entry_t *entries;
    int count;
    int sel;
    int top;
} browser_t;

/* SH-4A safe 32-bit unsigned size formatter (no %llu/%lld/%lu) */
static void format_size(uint32_t bytes, char *out, size_t out_sz)
{
    unsigned int b = (unsigned int)bytes;
    if (b < 1024U) {
        snprintf(out, out_sz, "%uB", b);
    } else if (b < 1024U * 1024U) {
        snprintf(out, out_sz, "%uK", (b + 512U) / 1024U);
    } else {
        snprintf(out, out_sz, "%uM", b / (1024U * 1024U));
    }
}

static void browser_load(browser_t *b, const char *path)
{
    strncpy(b->cwd, path, MAX_PATH_LEN - 1);
    b->cwd[MAX_PATH_LEN - 1] = '\0';
    b->sel = 0;
    b->top = 0;
    b->count = 0;

    if (fs_list_dir(b->cwd, b->entries, MAX_DIR_ENTRIES, &b->count) < 0) {
        snprintf(b->status_msg, sizeof(b->status_msg), "Cannot open folder.");
    }
}

static void show_error(const char *title, const char *msg)
{
    r_clear();
    r_draw_topbar(title, "");
    r_draw_ascii(16, 86, msg, COL_ERR);
    r_draw_ascii(16, 114, "Press any key to return...", COL_TEXT_DIM);
    r_draw_fkeybar("", "", "", "", "", "Back");
    dupdate();
    getkey();
}

static void browser_draw(const browser_t *b)
{
    r_clear();

    char casio_path[MAX_PATH_LEN + 16];
    fs_format_casio_path(b->cwd, casio_path, sizeof(casio_path));
    char right[24];
    snprintf(right, sizeof(right), "%d items", b->count);
    r_draw_topbar(casio_path, right);

    int has_status = (b->status_msg[0] != '\0');
    int list_top = has_status ? (VIEW_TOP + 18) : VIEW_TOP;
    int list_h = VIEW_BOTTOM - list_top;
    int rows_vis = list_h / LINE_H;

    if (has_status) {
        drect(0, VIEW_TOP, SCREEN_W - 1, VIEW_TOP + 16, COL_BG_PANEL);
        r_draw_ascii(6, VIEW_TOP, b->status_msg, COL_H1);
    }

    if (b->count == 0) {
        r_draw_ascii(18, list_top + 36, "Folder is empty.", COL_TEXT_DIM);
        r_draw_ascii(18, list_top + 60, "Copy UTF-8 .txt notes to \\fls0\\ARNOTES\\", COL_H2);
    } else {
        for (int r = 0; r < rows_vis; r++) {
            int idx = b->top + r;
            if (idx >= b->count) break;
            const fs_entry_t *e = &b->entries[idx];
            int y = list_top + r * LINE_H;
            int is_sel = (idx == b->sel);

            /* Subtle separator line between last folder and first file */
            if (idx > 0 && b->entries[idx - 1].is_dir && !e->is_dir && r > 0) {
                drect(6, y, SCREEN_W - 12, y, COL_BORDER);
            }

            if (is_sel) {
                drect(0, y, SCREEN_W - 8, y + LINE_H - 1, COL_BG_SEL);
                drect(0, y + 1, 2, y + LINE_H - 2, e->is_dir ? COL_DIR_BADGE : COL_H2);
            } else if (e->is_dir) {
                drect(0, y, SCREEN_W - 8, y + LINE_H - 1, COL_DIR_BG);
            }

            char disp[MAX_NAME_LEN];
            ar_format_display_name(e->name, e->is_dir, disp, sizeof(disp));

            if (e->is_dir) {
                /* Distinct gold/amber [DIR] badge & folder name */
                r_draw_ascii(8, y + 1, "[DIR]", COL_DIR_BADGE);
                r_draw_text_box(48, SCREEN_W - 14, y + 1, disp, strlen(disp),
                                is_sel ? COL_H1 : COL_DIR, list_top, VIEW_BOTTOM, 1);
            } else {
                char sz[16];
                format_size(e->size, sz, sizeof(sz));
                int sz_w = r_measure_ascii(sz);
                const char *badge = e->is_txt ? "[TXT]" : "[--]";
                uint16_t badge_col = e->is_txt ? COL_TXT_BADGE : COL_TEXT_DIM;
                uint16_t name_col = e->is_txt ? (is_sel ? COL_H2 : COL_TEXT) : COL_TEXT_DIM;

                r_draw_ascii(8, y + 1, badge, badge_col);
                r_draw_ascii(SCREEN_W - 12 - sz_w, y + 1, sz, COL_TEXT_DIM);
                r_draw_text_box(48, SCREEN_W - 18 - sz_w, y + 1, disp, strlen(disp),
                                name_col, list_top, VIEW_BOTTOM, 1);
            }
        }

        int max_top = b->count - rows_vis;
        if (max_top > 0) {
            r_draw_scrollbar(b->top * LINE_H, max_top * LINE_H, list_h);
        }
    }

    r_draw_fkeybar("PgUp", "PgDn", "", "", "Root", "Exit");
    dupdate();
}

int main(void)
{
    browser_t b;
    memset(&b, 0, sizeof(b));
    b.entries = (fs_entry_t *)malloc((size_t)MAX_DIR_ENTRIES * sizeof(fs_entry_t));
    if (!b.entries) {
        show_error("ARNOTES", "Out of memory.");
        return 1;
    }

    /* Start at \fls0\ARNOTES\ if present, otherwise fall back to \fls0\ */
    if (fs_dir_exists(ARNOTES_ROOT)) {
        strncpy(b.start_root, ARNOTES_ROOT, MAX_PATH_LEN - 1);
        browser_load(&b, ARNOTES_ROOT);
    } else {
        strncpy(b.start_root, FLS_ROOT, MAX_PATH_LEN - 1);
        browser_load(&b, FLS_ROOT);
        snprintf(b.status_msg, sizeof(b.status_msg),
                 "\\fls0\\ARNOTES\\ not found - showing \\fls0\\");
    }

    for (;;) {
        int has_status = (b.status_msg[0] != '\0');
        int list_h = VIEW_BOTTOM - (has_status ? (VIEW_TOP + 18) : VIEW_TOP);
        int rows_vis = list_h / LINE_H;
        if (rows_vis < 1) rows_vis = 1;

        if (b.count > 0) {
            if (b.sel >= b.count) b.sel = b.count - 1;
            if (b.sel < b.top) b.top = b.sel;
            if (b.sel >= b.top + rows_vis) b.top = b.sel - rows_vis + 1;
            int max_top = b.count - rows_vis;
            if (max_top < 0) max_top = 0;
            if (b.top > max_top) b.top = max_top;
        } else {
            b.sel = 0;
            b.top = 0;
        }

        browser_draw(&b);

        key_event_t ev = getkey_opt(GETKEY_DEFAULT | GETKEY_REP_ARROWS, NULL);
        if (ev.type != KEYEV_DOWN && ev.type != KEYEV_HOLD) continue;

        if (ev.key == KEY_UP) {
            if (b.sel > 0) b.sel--;
        } else if (ev.key == KEY_DOWN) {
            if (b.sel < b.count - 1) b.sel++;
        } else if (ev.key == KEY_F1) {
            b.sel -= rows_vis;
            if (b.sel < 0) b.sel = 0;
        } else if (ev.key == KEY_F2) {
            b.sel += rows_vis;
            if (b.count > 0 && b.sel >= b.count) b.sel = b.count - 1;
        } else if (ev.key == KEY_F5) {
            /* Jump directly back to \fls0\ARNOTES\ */
            b.status_msg[0] = '\0';
            if (fs_dir_exists(ARNOTES_ROOT)) {
                browser_load(&b, ARNOTES_ROOT);
            } else {
                snprintf(b.status_msg, sizeof(b.status_msg),
                         "\\fls0\\ARNOTES\\ folder does not exist.");
            }
        } else if (ev.key == KEY_EXIT || ev.key == KEY_F6) {
            /* Go up to parent folder inside subfolders; only exit add-in at starting root */
            if (strcmp(b.cwd, b.start_root) == 0 ||
                strcmp(b.cwd, ARNOTES_ROOT) == 0 ||
                strcmp(b.cwd, FLS_ROOT) == 0) {
                break;
            }
            char parent[MAX_PATH_LEN];
            fs_parent_path(b.cwd, parent, sizeof(parent));
            b.status_msg[0] = '\0';
            browser_load(&b, parent);
        } else if (ev.key == KEY_EXE && b.count > 0) {
            const fs_entry_t *e = &b.entries[b.sel];
            char target[MAX_PATH_LEN];
            fs_join_path(b.cwd, e->name, target, sizeof(target));

            if (e->is_dir) {
                b.status_msg[0] = '\0';
                browser_load(&b, target);
            } else {
                char disp[MAX_NAME_LEN];
                ar_format_display_name(e->name, 0, disp, sizeof(disp));
                doc_t doc;
                int err = doc_open(&doc, target, disp);
                if (err == 0) {
                    viewer_run(&doc);
                    doc_close(&doc);
                } else if (err == -1) {
                    show_error("Open Error", "Could not open file.");
                } else if (err == -2) {
                    show_error("Memory Error", "Not enough RAM to load file.");
                } else {
                    show_error("Read Error", "Failed while reading file.");
                }
            }
        }
    }

    free(b.entries);
    return 0;
}
