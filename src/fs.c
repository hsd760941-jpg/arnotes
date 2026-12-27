#include "fs.h"
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

static int ascii_lower(int c)
{
    if (c >= 'A' && c <= 'Z') return c + ('a' - 'A');
    return c;
}

static int strcasecmp_local(const char *a, const char *b)
{
    while (*a && *b) {
        int da = ascii_lower((unsigned char)*a++);
        int db = ascii_lower((unsigned char)*b++);
        if (da != db) return da - db;
    }
    return ascii_lower((unsigned char)*a) - ascii_lower((unsigned char)*b);
}

static int has_txt_ext(const char *name)
{
    size_t n = strlen(name);
    if (n < 4) return 0;
    return strcasecmp_local(name + n - 4, ".txt") == 0;
}

static int entry_cmp(const void *pa, const void *pb)
{
    const fs_entry_t *a = (const fs_entry_t *)pa;
    const fs_entry_t *b = (const fs_entry_t *)pb;

    if (a->is_dir != b->is_dir)
        return b->is_dir - a->is_dir; /* Directories first */
    if (!a->is_dir && a->is_txt != b->is_txt)
        return b->is_txt - a->is_txt; /* .txt files before others */
    return strcasecmp_local(a->name, b->name);
}

void fs_join_path(const char *dir, const char *name, char *out, size_t out_sz)
{
    if (out_sz == 0) return;
    size_t dl = strlen(dir);
    if (dl == 0 || (dl == 1 && dir[0] == '/')) {
        snprintf(out, out_sz, "/%s", name);
    } else if (dir[dl - 1] == '/') {
        snprintf(out, out_sz, "%s%s", dir, name);
    } else {
        snprintf(out, out_sz, "%s/%s", dir, name);
    }
}

void fs_parent_path(const char *path, char *out, size_t out_sz)
{
    if (out_sz == 0) return;
    size_t len = strlen(path);
    while (len > 1 && path[len - 1] == '/') len--;
    size_t slash = len;
    while (slash > 0 && path[slash - 1] != '/') slash--;
    if (slash <= 1) {
        snprintf(out, out_sz, "/");
    } else {
        size_t copy = slash - 1;
        if (copy >= out_sz) copy = out_sz - 1;
        memcpy(out, path, copy);
        out[copy] = '\0';
    }
}

void fs_format_casio_path(const char *posix_path, char *out, size_t out_sz)
{
    if (out_sz == 0) return;
    const char *prefix = "\\fls0";
    size_t pos = 0;

    while (*prefix && pos + 1 < out_sz) {
        out[pos++] = *prefix++;
    }
    if (!posix_path || posix_path[0] == '\0' || (posix_path[0] == '/' && posix_path[1] == '\0')) {
        if (pos + 1 < out_sz) out[pos++] = '\\';
        out[pos] = '\0';
        return;
    }

    const char *p = posix_path;
    if (*p != '/' && pos + 1 < out_sz) out[pos++] = '\\';
    while (*p && pos + 1 < out_sz) {
        out[pos++] = (*p == '/') ? '\\' : *p;
        p++;
    }
    if (pos > 0 && out[pos - 1] != '\\' && pos + 1 < out_sz) {
        out[pos++] = '\\';
    }
    out[pos] = '\0';
}

int fs_dir_exists(const char *posix_path)
{
    DIR *dp = opendir(posix_path);
    if (!dp) return 0;
    closedir(dp);
    return 1;
}

/* Static BSS scratch buffers for minimal stack usage during world-switch VFS calls */
static char g_full_path[MAX_PATH_LEN];
static struct stat g_stat_buf;

int fs_list_dir(const char *posix_path, fs_entry_t *entries, int max_entries, int *out_count)
{
    *out_count = 0;
    DIR *dp = opendir(posix_path);
    if (!dp) return -1;

    int count = 0;
    struct dirent *ent;

    while ((ent = readdir(dp)) != NULL && count < max_entries) {
        if (strcmp(ent->d_name, ".") == 0 || strcmp(ent->d_name, "..") == 0)
            continue;

        fs_entry_t *e = &entries[count];
        memset(e, 0, sizeof(*e));
        strncpy(e->name, ent->d_name, MAX_NAME_LEN - 1);
        e->name[MAX_NAME_LEN - 1] = '\0';

        fs_join_path(posix_path, ent->d_name, g_full_path, sizeof(g_full_path));
        if (stat(g_full_path, &g_stat_buf) == 0) {
            e->is_dir = S_ISDIR(g_stat_buf.st_mode) ? 1 : 0;
            e->size = (g_stat_buf.st_size > 0) ? (uint32_t)g_stat_buf.st_size : 0;
        } else {
            e->is_dir = (ent->d_type == DT_DIR) ? 1 : 0;
            e->size = 0;
        }
        e->is_txt = e->is_dir ? 0 : (uint8_t)has_txt_ext(e->name);
        count++;
    }

    closedir(dp);
    if (count > 1) {
        qsort(entries, (size_t)count, sizeof(fs_entry_t), entry_cmp);
    }
    *out_count = count;
    return 0;
}

int fs_read_file(const char *posix_path, char **out_buf, size_t *out_len, int *out_truncated)
{
    *out_buf = NULL;
    *out_len = 0;
    if (out_truncated) *out_truncated = 0;

    FILE *fp = fopen(posix_path, "rb");
    if (!fp) return -1;

    long fsize = 0;
    if (fseek(fp, 0, SEEK_END) == 0) {
        fsize = ftell(fp);
        fseek(fp, 0, SEEK_SET);
    }

    if (fsize < 0) fsize = 0;
    size_t to_read = (size_t)fsize;
    int truncated = 0;
    if (to_read > MAX_FILE_BYTES) {
        to_read = MAX_FILE_BYTES;
        truncated = 1;
    }

    /* Fallback if ftell returned 0 on non-seekable handle: grow up to MAX_FILE_BYTES */
    char *buf = (char *)malloc(to_read + 1);
    if (!buf) {
        fclose(fp);
        return -2;
    }

    size_t nread = 0;
    if (to_read > 0) {
        nread = fread(buf, 1, to_read, fp);
        if (ferror(fp)) {
            free(buf);
            fclose(fp);
            return -3;
        }
    }
    fclose(fp);

    /* Strip optional UTF-8 BOM */
    size_t src = 0;
    if (nread >= 3 &&
        (uint8_t)buf[0] == 0xEF &&
        (uint8_t)buf[1] == 0xBB &&
        (uint8_t)buf[2] == 0xBF) {
        src = 3;
    }

    /* Normalize CRLF and lone CR to LF in place */
    size_t dst = 0;
    while (src < nread) {
        char c = buf[src++];
        if (c == '\r') {
            buf[dst++] = '\n';
            if (src < nread && buf[src] == '\n') src++;
        } else if (c == '\0') {
            buf[dst++] = ' ';
        } else {
            buf[dst++] = c;
        }
    }
    buf[dst] = '\0';

    *out_buf = buf;
    *out_len = dst;
    if (out_truncated) *out_truncated = truncated;
    return 0;
}
