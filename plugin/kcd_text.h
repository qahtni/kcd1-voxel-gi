#ifndef KCD_TEXT_H
#define KCD_TEXT_H
/* Build text without the C runtime: each call writes at w and returns the new end. No closing 0. num: 0 and above. */
static __attribute__((unused)) char *txt(char *w, const char *s) { while (*s) *w++ = *s++; return w; }
static __attribute__((unused)) char *num(char *w, int v) { char t[12]; int i = 0; do { t[i++] = (char)('0' + v % 10); v /= 10; } while (v); while (i) *w++ = t[--i]; return w; }
#endif
