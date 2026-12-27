#include "search.h"
#include "utf8.h"
#include <string.h>

static int ascii_lower_ch(int c)
{
    if (c >= 'A' && c <= 'Z') return c + ('a' - 'A');
    return c;
}

static int ends_with_txt_ci(const char *s, size_t len)
{
    if (len < 4) return 0;
    return ascii_lower_ch((unsigned char)s[len - 4]) == '.' &&
           ascii_lower_ch((unsigned char)s[len - 3]) == 't' &&
           ascii_lower_ch((unsigned char)s[len - 2]) == 'x' &&
           ascii_lower_ch((unsigned char)s[len - 1]) == 't';
}

void ar_format_display_name(const char *raw_name, int is_dir, char *out, size_t out_sz)
{
    if (!out || out_sz == 0) return;
    if (!raw_name || raw_name[0] == '\0') {
        out[0] = '\0';
        return;
    }

    size_t len = strlen(raw_name);
    if (!is_dir && ends_with_txt_ci(raw_name, len) && len > 4) {
        len -= 4;
    }

    if (len >= out_sz) len = out_sz - 1;
    for (size_t i = 0; i < len; i++) {
        char c = raw_name[i];
        out[i] = (c == '_') ? ' ' : c;
    }
    out[len] = '\0';
}

uint32_t search_norm_cp(uint32_t cp)
{
    /* Skip Arabic diacritics, invisible controls, and tatweel */
    if (is_arabic_diacritic(cp) || cp == 0x0640) return 0;

    /* Alef variants -> bare Alef (U+0627) */
    if (cp == 0x0622 || cp == 0x0623 || cp == 0x0625 || cp == 0x0671)
        return 0x0627;

    /* Teh Marbuta -> Heh */
    if (cp == 0x0629) return 0x0647;

    /* Alef Maksura / Yeh Hamza -> Yeh */
    if (cp == 0x0649 || cp == 0x0626) return 0x064A;

    /* Waw Hamza -> Waw */
    if (cp == 0x0624) return 0x0648;

    /* Arabic-Indic digits -> ASCII digits */
    if (cp >= 0x0660 && cp <= 0x0669)
        return (uint32_t)('0' + (cp - 0x0660));

    /* ASCII uppercase -> lowercase */
    if (cp >= 'A' && cp <= 'Z')
        return (uint32_t)(cp + ('a' - 'A'));

    return cp;
}

static int decode_and_norm(const char *s, size_t len, uint32_t *out, int max_out)
{
    int n = 0;
    size_t i = 0;
    while (i < len && n < max_out) {
        uint32_t cp = 0;
        size_t adv = utf8_decode(s + i, len - i, &cp);
        if (adv == 0) break;
        i += adv;
        uint32_t nc = search_norm_cp(cp);
        if (nc != 0) out[n++] = nc;
    }
    return n;
}

static uint32_t g_search_needle[SEARCH_MAX_NEEDLE_CPS];
static uint32_t g_search_hay[SEARCH_MAX_HAY_CPS];

int search_contains_norm(const char *hay_utf8, size_t hay_len, const char *needle_utf8)
{
    if (!hay_utf8 || !needle_utf8 || needle_utf8[0] == '\0') return 0;

    int nlen = decode_and_norm(needle_utf8, strlen(needle_utf8), g_search_needle, SEARCH_MAX_NEEDLE_CPS);
    if (nlen <= 0) return 0;

    int hlen = decode_and_norm(hay_utf8, hay_len, g_search_hay, SEARCH_MAX_HAY_CPS);
    if (hlen < nlen) return 0;

    int limit = hlen - nlen;
    for (int i = 0; i <= limit; i++) {
        int j = 0;
        while (j < nlen && g_search_hay[i + j] == g_search_needle[j]) j++;
        if (j == nlen) return 1;
    }
    return 0;
}

size_t utf8_backspace_len(const char *utf8, size_t byte_len)
{
    if (!utf8 || byte_len == 0) return 0;
    size_t n = byte_len - 1;
    while (n > 0 && ((uint8_t)utf8[n] & 0xC0) == 0x80) {
        n--;
    }
    return n;
}
