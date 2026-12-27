#ifndef ARNOTES_FS_H
#define ARNOTES_FS_H

#include "config.h"
#include <stddef.h>
#include <stdint.h>

typedef struct {
    char name[MAX_NAME_LEN];
    uint32_t size;
    uint8_t is_dir;
    uint8_t is_txt;
} fs_entry_t;

/* Check if a directory exists and can be opened. */
int fs_dir_exists(const char *posix_path);

/* List directory entries sorted (dirs first, then .txt files, then other files).
   Returns 0 on success, negative on error. */
int fs_list_dir(const char *posix_path, fs_entry_t *entries, int max_entries, int *out_count);

/* Join directory path and entry name into out[out_sz]. */
void fs_join_path(const char *dir, const char *name, char *out, size_t out_sz);

/* Compute parent directory path (clamped at "/"). */
void fs_parent_path(const char *path, char *out, size_t out_sz);

/* Format a POSIX path ("/ARNOTES/sub") into Casio display path ("\\fls0\\ARNOTES\\sub"). */
void fs_format_casio_path(const char *posix_path, char *out, size_t out_sz);

/* Read a UTF-8 file (capped at MAX_FILE_BYTES), strip optional UTF-8 BOM,
   and normalize CRLF/CR to LF in place. Caller must free(*out_buf).
   Returns 0 on success, -1 open error, -2 too large / OOM, -3 read error. */
int fs_read_file(const char *posix_path, char **out_buf, size_t *out_len, int *out_truncated);

#endif /* ARNOTES_FS_H */
