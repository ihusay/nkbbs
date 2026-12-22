#ifndef NKBBS_BOUNDED_H
#define NKBBS_BOUNDED_H
/*
 * Bounded replacements for the C string calls used all over the old sources.
 *
 * Whenever the compiler can tell how large the destination is, the result is
 * cut to fit and always terminated.  Plain glibc would write past the end, or
 * abort the session when built with _FORTIFY_SOURCE.  A destination of unknown
 * size (a bare pointer parameter) behaves as before, so functions that fill a
 * caller's buffer must still be given one that is large enough.
 *
 * Source and destination may overlap, and a NULL source counts as "".
 */
#include <stddef.h>
#include <stdio.h>
#include <string.h>

int nk_sprintf(char *dst, size_t size, const char *format, ...)
    __attribute__((format(printf, 3, 4)));
char *nk_strcpy(char *dst, size_t size, const char *src);
char *nk_strcat(char *dst, size_t size, const char *src);
char *nk_strncpy(char *dst, size_t size, const char *src, size_t count);
char *nk_strncat(char *dst, size_t size, const char *src, size_t count);
int nk_len(int len, size_t size);

int getdata(int line, int col, char *prompt, char *buf, int len, int echo,
            int clearlabel);

#ifndef NKBBS_BOUNDED_IMPLEMENTATION
#undef sprintf
#undef strcpy
#undef strcat
#undef strncpy
#undef strncat
#define NK_SIZE(dst) __builtin_dynamic_object_size((dst), 1)
#define sprintf(dst, ...) nk_sprintf((char *)(dst), NK_SIZE(dst), __VA_ARGS__)
#define strcpy(dst, src) nk_strcpy((char *)(dst), NK_SIZE(dst), (const char *)(src))
#define strcat(dst, src) nk_strcat((char *)(dst), NK_SIZE(dst), (const char *)(src))
#define strncpy(dst, src, n) \
    nk_strncpy((char *)(dst), NK_SIZE(dst), (const char *)(src), (n))
#define strncat(dst, src, n) \
    nk_strncat((char *)(dst), NK_SIZE(dst), (const char *)(src), (n))
#define getdata(line, col, prompt, buf, len, echo, clear) \
    getdata((line), (col), (prompt), (buf), nk_len((len), NK_SIZE(buf)), (echo), (clear))
#endif
#endif
