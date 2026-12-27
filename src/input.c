#include "input.h"
#include <gint/keycodes.h>

char input_key_to_ascii(int key, int alpha_mode)
{
    if (alpha_mode) {
        /* Standard fx-CG50 ALPHA letter layout */
        switch (key) {
        case KEY_XOT:    return 'A';
        case KEY_LOG:    return 'B';
        case KEY_LN:     return 'C';
        case KEY_SIN:    return 'D';
        case KEY_COS:    return 'E';
        case KEY_TAN:    return 'F';
        case KEY_FRAC:   return 'G';
        case KEY_FD:     return 'H';
        case KEY_LEFTP:  return 'I';
        case KEY_RIGHTP: return 'J';
        case KEY_COMMA:  return 'K';
        case KEY_ARROW:  return 'L';
        case KEY_7:      return 'M';
        case KEY_8:      return 'N';
        case KEY_9:      return 'O';
        case KEY_4:      return 'P';
        case KEY_5:      return 'Q';
        case KEY_6:      return 'R';
        case KEY_MUL:    return 'S';
        case KEY_DIV:    return 'T';
        case KEY_1:      return 'U';
        case KEY_2:      return 'V';
        case KEY_3:      return 'W';
        case KEY_ADD:    return 'X';
        case KEY_SUB:    return 'Y';
        case KEY_0:      return 'Z';
        case KEY_DOT:    return ' ';
        case KEY_EXP:    return '_';
        case KEY_NEG:    return '-';
        default:         return 0;
        }
    }

    /* Numeric & operator mode ([123]) */
    switch (key) {
    case KEY_0:      return '0';
    case KEY_1:      return '1';
    case KEY_2:      return '2';
    case KEY_3:      return '3';
    case KEY_4:      return '4';
    case KEY_5:      return '5';
    case KEY_6:      return '6';
    case KEY_7:      return '7';
    case KEY_8:      return '8';
    case KEY_9:      return '9';
    case KEY_DOT:    return '.';
    case KEY_ADD:    return '+';
    case KEY_SUB:    return '-';
    case KEY_NEG:    return '-';
    case KEY_MUL:    return '*';
    case KEY_DIV:    return '/';
    case KEY_LEFTP:  return '(';
    case KEY_RIGHTP: return ')';
    case KEY_EXP:    return '^';
    case KEY_COMMA:  return ',';
    default:         return 0;
    }
}
