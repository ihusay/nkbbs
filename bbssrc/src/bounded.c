#define NKBBS_BOUNDED_IMPLEMENTATION
#include "bounded.h"
#include <stdarg.h>
#include <stdlib.h>

static const size_t unknown = (size_t)-1;

/* Bytes of src that fit in room, without cutting a two-byte GBK character. */
static size_t fit(const char *src, size_t len, size_t room)
{
    size_t i = 0;
    if (len <= room)
        return len;
    while (i < room) {
        size_t step = (unsigned char)src[i] >= 0x81 ? 2 : 1;
        if (i + step > room)
            break;
        i += step;
    }
    return i;
}

static void put(char *dst, size_t size, const char *src, size_t len)
{
    if (size == 0)
        return;
    if (size != unknown)
        len = fit(src, len, size - 1);
    memmove(dst, src, len);
    dst[len] = '\0';
}

int nk_sprintf(char *dst, size_t size, const char *format, ...)
{
    /* Format elsewhere first: old code passes dst as one of its own arguments. */
    char local[2048], *text = local;
    va_list ap;
    va_start(ap, format);
    int len = vsnprintf(local, sizeof local, format, ap);
    va_end(ap);
    if (len < 0)
        len = 0, local[0] = '\0';
    if ((size_t)len >= sizeof local) {
        text = malloc((size_t)len + 1);
        if (text == NULL) {
            text = local;
            len = sizeof local - 1;
        } else {
            va_start(ap, format);
            vsnprintf(text, (size_t)len + 1, format, ap);
            va_end(ap);
        }
    }
    put(dst, size, text, (size_t)len);
    if (text != local)
        free(text);
    return size == 0 ? 0 : (int)strlen(dst);
}

char *nk_strcpy(char *dst, size_t size, const char *src)
{
    if (src == NULL)
        src = "";
    put(dst, size, src, strlen(src));
    return dst;
}

char *nk_strncat(char *dst, size_t size, const char *src, size_t count)
{
    size_t used = size == unknown ? strlen(dst) : strnlen(dst, size);
    if (src == NULL)
        src = "";
    if (used == size) {     /* not terminated, or no room at all */
        if (size)
            dst[size - 1] = '\0';
        return dst;
    }
    put(dst + used, size == unknown ? unknown : size - used, src, strnlen(src, count));
    return dst;
}

char *nk_strcat(char *dst, size_t size, const char *src)
{
    return nk_strncat(dst, size, src, unknown);
}

/* A count smaller than the buffer keeps strncpy's exact behaviour, because old
   code patches the middle of strings with it. */
char *nk_strncpy(char *dst, size_t size, const char *src, size_t count)
{
    if (src == NULL)
        src = "";
    size_t len = strnlen(src, count);
    if (size == 0)
        return dst;
    if (count >= size) {
        count = size;
        len = fit(src, len, size - 1);
    }
    memmove(dst, src, len);
    memset(dst + len, 0, count - len);
    return dst;
}

/* Clamp a caller's idea of its buffer length to the real one. */
int nk_len(int len, size_t size)
{
    return size != unknown && len > 0 && (size_t)len > size ? (int)size : len;
}
