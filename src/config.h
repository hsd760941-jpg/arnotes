#ifndef ARNOTES_CONFIG_H
#define ARNOTES_CONFIG_H

#include "calc_launcher.h"
#include <gint/display.h>
#include <stdint.h>

/* Warm low-contrast reading theme RGB565 palette */
#define WARM_BG          ((uint16_t)0x18A2) /* #1A1612 */
#define WARM_TEXT        ((uint16_t)0x4A27) /* #4D4339 */
#define WARM_BORDER      ((uint16_t)0x2103) /* #26201B */

/* fx-CG50 native VRAM resolution (matches gint DWIDTH x DHEIGHT) */
#define SCREEN_W       396
#define SCREEN_H       224

/* Layout geometry */
#define TOP_BAR_H       20
#define BOT_BAR_H       18
#define VIEW_TOP        22
#define VIEW_BOTTOM    204
#define VIEW_H         (VIEW_BOTTOM - VIEW_TOP)
#define LINE_H          18
#define MARGIN_L         6
#define MARGIN_R        10 /* Extra room for scrollbar on the right */
#define TEXT_W         (SCREEN_W - MARGIN_L - MARGIN_R)
#define SCROLL_STEP_PX   6
#define PAGE_STEP_PX   (VIEW_H - LINE_H)

/* Safe memory caps for fx-CG50 (2 MiB total RAM) */
#define MAX_FILE_BYTES   (512 * 1024)
#define MAX_VISUAL_LINES 16384
#define MAX_HEADINGS     512
#define MAX_DIR_ENTRIES  256
#define MAX_NAME_LEN     96
#define MAX_PATH_LEN     256
#define MAX_SEARCH_LEN   96
#define MAX_MATCHES      512
#define MAX_LINE_GLYPHS  256

/* Default storage root in gint POSIX/Fugue VFS (maps to \fls0\ARNOTES\) */
#define ARNOTES_ROOT     "/ARNOTES"
#define FLS_ROOT         "/"

/* High-contrast dark theme RGB565 palette (C_RGB takes 5-bit 0..31 channels) */
#define COL_BG           (app_is_warm_theme() ? WARM_BG     : C_RGB(2, 3, 5))
#define COL_BG_BAR       (app_is_warm_theme() ? WARM_BG     : C_RGB(5, 7, 11))
#define COL_BG_SEL       (app_is_warm_theme() ? WARM_BORDER : C_RGB(6, 12, 22))
#define COL_BG_PANEL     (app_is_warm_theme() ? WARM_BG     : C_RGB(3, 5, 9))
#define COL_BORDER       (app_is_warm_theme() ? WARM_BORDER : C_RGB(10, 13, 18))
#define COL_TEXT         (app_is_warm_theme() ? WARM_TEXT   : C_RGB(30, 30, 31))
#define COL_TEXT_DIM     (app_is_warm_theme() ? WARM_TEXT   : C_RGB(18, 20, 23))
#define COL_H1           (app_is_warm_theme() ? WARM_TEXT   : C_RGB(31, 25, 8))   /* Gold */
#define COL_H2           (app_is_warm_theme() ? WARM_TEXT   : C_RGB(10, 27, 31))  /* Cyan */
#define COL_H3           (app_is_warm_theme() ? WARM_TEXT   : C_RGB(13, 29, 17))  /* Mint */
#define COL_BULLET       (app_is_warm_theme() ? WARM_TEXT   : C_RGB(31, 20, 7))   /* Amber */
#define COL_DIR          (app_is_warm_theme() ? WARM_TEXT   : C_RGB(31, 25, 11))  /* Warm gold folder name */
#define COL_DIR_BADGE    (app_is_warm_theme() ? WARM_TEXT   : C_RGB(31, 21, 5))   /* Gold/amber [DIR] badge */
#define COL_DIR_BG       (app_is_warm_theme() ? WARM_BG     : C_RGB(5, 4, 2))     /* Subtle warm tint on folder rows */
#define COL_TXT_BADGE    (app_is_warm_theme() ? WARM_TEXT   : C_RGB(9, 24, 18))   /* Clean teal/mint [TXT] badge */
#define COL_KEY_BG       (app_is_warm_theme() ? WARM_BG     : C_RGB(4, 6, 11))    /* Picker key tile bg */
#define COL_KEY_SEL      (app_is_warm_theme() ? WARM_BORDER : C_RGB(7, 15, 26))   /* Picker focused tile bg */
#define COL_KEY_BDR      (app_is_warm_theme() ? WARM_BORDER : C_RGB(9, 12, 18))
#define COL_KEY_SEL_BDR  (app_is_warm_theme() ? WARM_TEXT   : C_RGB(12, 26, 31))
#define COL_SEARCH_GO    (app_is_warm_theme() ? WARM_BG     : C_RGB(3, 14, 7))    /* Green Search button bg */
#define COL_SEARCH_GOSEL (app_is_warm_theme() ? WARM_BORDER : C_RGB(5, 20, 10))
#define COL_SEARCH_GOBDR (app_is_warm_theme() ? WARM_BORDER : C_RGB(6, 28, 12))   /* Green Search button border */
#define COL_MATCH_BG     (app_is_warm_theme() ? WARM_BORDER : C_RGB(14, 10, 2))   /* Warm amber match highlight */
#define COL_MATCH_CUR    (app_is_warm_theme() ? WARM_BORDER : C_RGB(22, 13, 2))   /* Active match highlight */
#define COL_ACCENT       (app_is_warm_theme() ? WARM_TEXT   : C_RGB(10, 21, 31))  /* Accent blue */
#define COL_SCROLL_TRK   (app_is_warm_theme() ? WARM_BORDER : C_RGB(6, 8, 12))
#define COL_SCROLL_THB   (app_is_warm_theme() ? WARM_TEXT   : C_RGB(14, 18, 24))
#define COL_ERR          (app_is_warm_theme() ? WARM_TEXT   : C_RGB(31, 11, 11))  /* Soft red */
#define COL_OK           (app_is_warm_theme() ? WARM_TEXT   : C_RGB(12, 28, 14))  /* Soft green */

#endif /* ARNOTES_CONFIG_H */
