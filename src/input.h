#ifndef ARNOTES_INPUT_H
#define ARNOTES_INPUT_H

/*
 * Map a gint keycode from <gint/keycodes.h> to an ASCII character for F4 Search.
 * alpha_mode == 0: digits and math operators ([123])
 * alpha_mode != 0: uppercase letters A-Z, space, '-', '#' ([ABC])
 * Returns 0 if the key does not map to a printable search character.
 */
char input_key_to_ascii(int key, int alpha_mode);

#endif /* ARNOTES_INPUT_H */
