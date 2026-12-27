#ifndef ARNOTES_VIEWER_H
#define ARNOTES_VIEWER_H

#include "config.h"
#include <stddef.h>
#include <stdint.h>

#define LINE_FLAG_H1     0x01
#define LINE_FLAG_H2     0x02
#define LINE_FLAG_H3     0x04
#define LINE_FLAG_BULLET 0x08
#define LINE_FLAG_CONT   0x10 /* Wrapped continuation line */
#define LINE_FLAG_RTL    0x20 /* Parent paragraph base direction is RTL */
#define LINE_FLAG_HEADING (LINE_FLAG_H1 | LINE_FLAG_H2 | LINE_FLAG_H3)

typedef struct {
    uint32_t off;
    uint16_t len;
    uint8_t flags;
    uint8_t indent_px;
} line_span_t;

typedef struct {
    uint32_t visual_line;
    uint32_t off;
    uint16_t len;
    uint8_t level; /* 1, 2, or 3 */
} heading_t;

typedef struct {
    char title[MAX_NAME_LEN];
    char *text;
    size_t text_len;
    int truncated;

    line_span_t *lines;
    int line_count;
    int line_cap;

    heading_t *headings;
    int heading_count;
    int heading_cap;

    int scroll_y;
    int max_scroll_y;

    /* Active search state */
    char search_query[MAX_SEARCH_LEN];
    uint32_t matches[MAX_MATCHES];
    int match_count;
    int match_idx;
} doc_t;

/* Load & wrap a UTF-8 file into doc. Returns 0 on success, negative on error. */
int doc_open(doc_t *doc, const char *posix_path, const char *display_name);

/* Free all dynamically allocated buffers in doc. */
void doc_close(doc_t *doc);

/* Run interactive viewer loop for an already-opened doc.
   Returns when the user presses EXIT to go back to the browser. */
void viewer_run(doc_t *doc);

#endif /* ARNOTES_VIEWER_H */
