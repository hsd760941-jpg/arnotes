#include "calc_launcher.h"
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

/* Static BSS state & scratch buffers: keeps main() and world-switch paths tiny */
static browser_t g_browser;
static fs_entry_t g_entries[MAX_DIR_ENTRIES];
static doc_t g_doc;
static char g_casio_path[MAX_PATH_LEN + 16];
static char g_path_tmp[MAX_PATH_LEN];
static char g_disp_tmp[MAX_NAME_LEN];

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
    for (;;) {
        r_clear();
        r_draw_topbar(title, "");
        r_draw_ascii(16, 86, msg, COL_ERR);
        r_draw_ascii(16, 114, "Press any key to return...", COL_TEXT_DIM);
        r_draw_fkeybar("", "", "", "", "", "Back");
        dupdate();
        key_event_t ev;
        int grc = app_getkey(&ev);
        if (grc < 0) return;
        if (grc == 0) continue;
        return;
    }
}

static void browser_draw(const browser_t *b)
{
    r_clear();

    fs_format_casio_path(b->cwd, g_casio_path, sizeof(g_casio_path));
    char right[24];
    snprintf(right, sizeof(right), "%d items", b->count);
    r_draw_topbar(g_casio_path, right);

    int has_status = (b->status_msg[0] != '\0');
    int list_top = has_status ? (VIEW_TOP + 18) : VIEW_TOP;
    int list_h = VIEW_BOTTOM - list_top;
    int rows_vis = list_h / LINE_H;

    if (has_status) {
        drect(0, VIEW_TOP, SCREEN_W - 1, VIEW_TOP + 16, COL_BG_PANEL);
        r_draw_ascii(6, VIEW_TOP, b->status_msg, COL_H1);
    }

    if (b->count == 0) {
        int ar = app_is_arabic();
        int dir = ar ? 2 : 1;
        const char *m1 = ar ? "المجلد فارغ" : "Folder is empty.";
        const char *m2 = ar ? "انسخ ملفات txt إلى \\fls0\\ARNOTES\\"
                            : "Copy UTF-8 .txt notes to \\fls0\\ARNOTES\\";
        r_draw_text_box(16, SCREEN_W - 16, list_top + 36, m1, strlen(m1),
                        COL_TEXT_DIM, list_top, VIEW_BOTTOM, dir);
        r_draw_text_box(16, SCREEN_W - 16, list_top + 60, m2, strlen(m2),
                        COL_H2, list_top, VIEW_BOTTOM, dir);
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

            ar_format_display_name(e->name, e->is_dir, g_disp_tmp, sizeof(g_disp_tmp));

            if (e->is_dir) {
                /* Distinct gold/amber [DIR] badge & folder name */
                r_draw_ascii(8, y + 1, "[DIR]", COL_DIR_BADGE);
                r_draw_text_box(48, SCREEN_W - 14, y + 1, g_disp_tmp, strlen(g_disp_tmp),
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
                r_draw_text_box(48, SCREEN_W - 18 - sz_w, y + 1, g_disp_tmp, strlen(g_disp_tmp),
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
    for (;;) {
        if (!calc_launcher_run()) return 0;
        app_clear_reset();

        memset(&g_browser, 0, sizeof(g_browser));
        g_browser.entries = g_entries;

        /* Start at \fls0\ARNOTES\ if present, otherwise fall back to \fls0\ */
        if (fs_dir_exists(ARNOTES_ROOT)) {
            strncpy(g_browser.start_root, ARNOTES_ROOT, MAX_PATH_LEN - 1);
            browser_load(&g_browser, ARNOTES_ROOT);
        } else {
            strncpy(g_browser.start_root, FLS_ROOT, MAX_PATH_LEN - 1);
            browser_load(&g_browser, FLS_ROOT);
            snprintf(g_browser.status_msg, sizeof(g_browser.status_msg),
                     "\\fls0\\ARNOTES\\ not found - showing \\fls0\\");
        }

        for (;;) {
            int has_status = (g_browser.status_msg[0] != '\0');
            int list_h = VIEW_BOTTOM - (has_status ? (VIEW_TOP + 18) : VIEW_TOP);
            int rows_vis = list_h / LINE_H;
            if (rows_vis < 1) rows_vis = 1;

            if (g_browser.count > 0) {
                if (g_browser.sel >= g_browser.count) g_browser.sel = g_browser.count - 1;
                if (g_browser.sel < g_browser.top) g_browser.top = g_browser.sel;
                if (g_browser.sel >= g_browser.top + rows_vis) g_browser.top = g_browser.sel - rows_vis + 1;
                int max_top = g_browser.count - rows_vis;
                if (max_top < 0) max_top = 0;
                if (g_browser.top > max_top) g_browser.top = max_top;
            } else {
                g_browser.sel = 0;
                g_browser.top = 0;
            }

            browser_draw(&g_browser);

            key_event_t ev;
            int grc = app_getkey(&ev);
            if (grc < 0) break;
            if (grc == 0) continue;

            if (ev.key == KEY_UP) {
                if (g_browser.sel > 0) g_browser.sel--;
            } else if (ev.key == KEY_DOWN) {
                if (g_browser.sel < g_browser.count - 1) g_browser.sel++;
            } else if (ev.key == KEY_F1) {
                g_browser.sel -= rows_vis;
                if (g_browser.sel < 0) g_browser.sel = 0;
            } else if (ev.key == KEY_F2) {
                g_browser.sel += rows_vis;
                if (g_browser.count > 0 && g_browser.sel >= g_browser.count) g_browser.sel = g_browser.count - 1;
            } else if (ev.key == KEY_F5) {
                /* Jump directly back to \fls0\ARNOTES\ */
                g_browser.status_msg[0] = '\0';
                if (fs_dir_exists(ARNOTES_ROOT)) {
                    browser_load(&g_browser, ARNOTES_ROOT);
                } else {
                    snprintf(g_browser.status_msg, sizeof(g_browser.status_msg),
                             "\\fls0\\ARNOTES\\ folder does not exist.");
                }
            } else if (ev.key == KEY_EXIT || ev.key == KEY_F6) {
                /* Go up to parent folder inside subfolders; return to calc launcher at root */
                if (strcmp(g_browser.cwd, g_browser.start_root) == 0 ||
                    strcmp(g_browser.cwd, ARNOTES_ROOT) == 0 ||
                    strcmp(g_browser.cwd, FLS_ROOT) == 0) {
                    break;
                }
                fs_parent_path(g_browser.cwd, g_path_tmp, sizeof(g_path_tmp));
                g_browser.status_msg[0] = '\0';
                browser_load(&g_browser, g_path_tmp);
            } else if (ev.key == KEY_EXE && g_browser.count > 0) {
                const fs_entry_t *e = &g_browser.entries[g_browser.sel];
                fs_join_path(g_browser.cwd, e->name, g_path_tmp, sizeof(g_path_tmp));

                if (e->is_dir) {
                    g_browser.status_msg[0] = '\0';
                    browser_load(&g_browser, g_path_tmp);
                } else {
                    ar_format_display_name(e->name, 0, g_disp_tmp, sizeof(g_disp_tmp));
                    int err = doc_open(&g_doc, g_path_tmp, g_disp_tmp);
                    if (err == 0) {
                        viewer_run(&g_doc);
                        doc_close(&g_doc);
                        if (app_reset_requested()) break;
                    } else if (err == -1) {
                        show_error("Open Error", "Could not open file.");
                        if (app_reset_requested()) break;
                    } else if (err == -2) {
                        show_error("Memory Error", "Not enough RAM to load file.");
                        if (app_reset_requested()) break;
                    } else {
                        show_error("Read Error", "Failed while reading file.");
                        if (app_reset_requested()) break;
                    }
                }
            }
        }
    }
}
