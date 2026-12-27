#ifndef ARNOTES_SEARCH_H
#define ARNOTES_SEARCH_H

#include <stddef.h>
#include <stdint.h>

#define SEARCH_MAX_NEEDLE_CPS 48
#define SEARCH_MAX_HAY_CPS    256

/*
 * Format a raw file or folder name for clean UI display ONLY (does not rename on disk).
 * - Replaces '_' with ' '.
 * - If !is_dir and ends with ".txt" (case-insensitive), hides the ".txt" extension.
 * - Falls back to raw_name if stripping leaves an empty string.
 */
void ar_format_display_name(const char *raw_name, int is_dir, char *out, size_t out_sz);

/*
 * Normalize a Unicode codepoint for forgiving Arabic + digit + ASCII search.
 * Returns 0 if the codepoint should be skipped (tashkeel / tatweel / invisibles).
 * Normalizes:
 * - أ/إ/آ/ٱ -> ا
 * - ة -> ه
 * - ى/ئ -> ي, ؤ -> و
 * - ٠..٩ -> 0..9
 * - A..Z -> a..z
 */
uint32_t search_norm_cp(uint32_t cp);

/*
 * Return 1 if needle_utf8 occurs inside hay_utf8[0..hay_len-1] after normalization.
 */
int search_contains_norm(const char *hay_utf8, size_t hay_len, const char *needle_utf8);

/*
 * Return the new byte length after deleting one full UTF-8 codepoint from the end.
 */
size_t utf8_backspace_len(const char *utf8, size_t byte_len);

#endif /* ARNOTES_SEARCH_H */
