#ifndef PS2_CRT_UI_TEXT_H
#define PS2_CRT_UI_TEXT_H

#include <stdint.h>

extern int ui_language_ru;

/* The English string is also the fallback and stable translation key. */
const char *ui_tr(const char *english);
uint32_t ui_next_codepoint(const char **cursor);
const unsigned char *ui_glyph(uint32_t codepoint);
int ui_text_width(const char *text, int scale);

#endif
