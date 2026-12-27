/* Standalone C unit tests for ARNOTES display name formatting and Arabic normalized search.
 * Compile & run:
 *   gcc -std=c11 -Wall -Wextra -Werror -Isrc tests/test_arnotes.c src/search.c src/utf8.c -o /tmp/test_arnotes && /tmp/test_arnotes
 */
#include "search.h"
#include <stdio.h>
#include <string.h>

static int failures = 0;

static void check_name(const char *raw, int is_dir, const char *expect)
{
    char buf[96];
    ar_format_display_name(raw, is_dir, buf, sizeof(buf));
    if (strcmp(buf, expect) != 0) {
        printf("FAIL [name '%s' dir=%d]: got '%s', expected '%s'\n", raw, is_dir, buf, expect);
        failures++;
    }
}

static void check_match(const char *label, const char *hay, const char *needle, int expect)
{
    int got = search_contains_norm(hay, strlen(hay), needle);
    if (got != expect) {
        printf("FAIL [%s]: hay='%s' needle='%s' got=%d expect=%d\n", label, hay, needle, got, expect);
        failures++;
    }
}

static void check_bs(const char *label, const char *s, size_t expect_len)
{
    size_t got = utf8_backspace_len(s, strlen(s));
    if (got != expect_len) {
        printf("FAIL [%s]: got %u, expected %u\n", label, (unsigned)got, (unsigned)expect_len);
        failures++;
    }
}

int main(void)
{
    /* 1. Display formatting (English names only, hides .txt, '_' -> ' ') */
    check_name("01_PHYS", 1, "01 PHYS");
    check_name("02_CHEM", 1, "02 CHEM");
    check_name("03_MATH", 1, "03 MATH");
    check_name("04_EARTH", 1, "04 EARTH");
    check_name("01_Newton_Laws.txt", 0, "01 Newton Laws");
    check_name("test_ar.txt", 0, "test ar");
    check_name("NOTES.TXT", 0, "NOTES");
    check_name("readme.md", 0, "readme.md");
    check_name("folder.txt", 1, "folder.txt"); /* Directory keeps name */
    check_name(".txt", 0, ".txt");             /* Never return empty */

    /* 2. Arabic normalized search */
    check_match("ar_exact",     "قوانين نيوتن للحركة", "نيوتن", 1);
    check_match("ar_alef_above","الأول والإسلام",      "الاول", 1);
    check_match("ar_alef_below","الإسلام نور",         "اسلام", 1);
    check_match("ar_alef_madda","الآلة الحاسبة",       "الاله", 1);
    check_match("ar_teh_marb",  "طاقة الحركة",         "طاقه",  1);
    check_match("ar_alef_maks", "على الشاشة",          "علي",   1);
    check_match("ar_tashkeel",  "العِلْمُ نُورٌ",       "العلم", 1);
    check_match("ar_tatweel",   "الـفـيـزيـاء",        "فيزياء",1);
    check_match("ar_digits",    "التاريخ ٢٧/١٢/٢٠٢٦",  "2026",  1);
    check_match("ar_ascii_ci",  "Newton F = m * a",    "newton",1);
    check_match("ar_miss",      "قوانين نيوتن",        "كيمياء",0);
    check_match("ar_empty",     "قوانين نيوتن",        "",      0);

    /* 3. UTF-8 backspace */
    check_bs("bs_empty", "", 0);
    check_bs("bs_digit", "123", 2);
    check_bs("bs_arabic_1", "ا", 0);      /* 2-byte UTF-8 */
    check_bs("bs_arabic_2", "اب", 2);     /* 4 bytes -> 2 bytes */
    check_bs("bs_mixed", "ا1", 2);        /* 3 bytes -> 2 bytes */

    if (failures == 0) {
        printf("ALL ARNOTES TESTS PASSED (10 name format + 12 search norm + 5 UTF-8 backspace)\n");
        return 0;
    }
    printf("FAILED: %d errors\n", failures);
    return 1;
}
