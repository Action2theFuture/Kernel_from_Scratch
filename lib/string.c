#include "string.h"

size_t kstrlen(const char *s)
{
    size_t len = 0;

    while (s[len])
        len++;
    return len;
}

int kstrcmp(const char *s1, const char *s2)
{
    while (*s1 && *s1 == *s2)
    {
        s1++;
        s2++;
    }
    return (unsigned char)*s1 - (unsigned char)*s2;
}

int kstrncmp(const char *s1, const char *s2, size_t n)
{
    size_t i = 0;

    while (i < n && s1[i] && s1[i] == s2[i])
        i++;
    if (i == n)
        return 0;
    return (unsigned char)s1[i] - (unsigned char)s2[i];
}

char *kstrcpy(char *dst, const char *src)
{
    char *d = dst;

    while ((*d++ = *src++))
        ;
    return dst;
}

void *kmemset(void *dst, int c, size_t n)
{
    uint8_t *d = dst;

    while (n--)
        *d++ = (uint8_t)c;
    return dst;
}

void *kmemcpy(void *dst, const void *src, size_t n)
{
    uint8_t       *d = dst;
    const uint8_t *s = src;

    while (n--)
        *d++ = *s++;
    return dst;
}

void *kmemmove(void *dst, const void *src, size_t n)
{
    uint8_t       *d = dst;
    const uint8_t *s = src;

    if (d == s || n == 0)
        return dst;
    if (d < s)
        while (n--)
            *d++ = *s++;
    else
        while (n--)
            d[n] = s[n];
    return dst;
}

int kmemcmp(const void *s1, const void *s2, size_t n)
{
    const uint8_t *a = s1;
    const uint8_t *b = s2;

    for (size_t i = 0; i < n; i++)
        if (a[i] != b[i])
            return a[i] - b[i];
    return 0;
}

/*
 * The same four functions, under the names GCC calls by itself.
 *
 * GCC replaces some lines with a function call, even with -fno-builtin:
 *   struct big b = { 0 };    becomes    call memset
 *   *dst = *src;             becomes    call memcpy    (large structs only)
 * It always uses these standard names: it does not know kmemset. Without them
 * the link fails with "undefined reference to `memset'", on a line that never
 * mentions memset.
 *
 * alias: a second name for the same function, not a copy of it. Kernel code
 * keeps calling kmemset, kmemcpy, ... These names are only for GCC.
 */
void *memset(void *dst, int c, size_t n) __attribute__((alias("kmemset")));
void *memcpy(void *dst, const void *src, size_t n) __attribute__((alias("kmemcpy")));
void *memmove(void *dst, const void *src, size_t n) __attribute__((alias("kmemmove")));
int   memcmp(const void *s1, const void *s2, size_t n) __attribute__((alias("kmemcmp")));

static int digit_value(char c)
{
    if (c >= '0' && c <= '9')
        return c - '0';
    if (c >= 'a' && c <= 'f')
        return c - 'a' + 10;
    if (c >= 'A' && c <= 'F')
        return c - 'A' + 10;
    return -1;
}

bool parse_u32(const char *s, uint32_t *out)
{
    uint32_t    base = 10;
    uint32_t    value = 0;
    int         digit;

    if (s[0] == '0' && (s[1] == 'x' || s[1] == 'X'))
    {
        base = 16;
        s += 2;
    }
    if (*s == '\0')
        return false;
    for (; *s; s++)
    {
        digit = digit_value(*s);
        if (digit < 0 || (uint32_t)digit >= base)
            return false;
        if (value > (0xFFFFFFFFu - (uint32_t)digit) / base)
            return false;   /* would overflow */
        value = value * base + (uint32_t)digit;
    }
    *out = value;
    return true;
}
