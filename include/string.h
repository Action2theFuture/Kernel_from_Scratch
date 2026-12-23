#ifndef STRING_H
#define STRING_H

#include "types.h"

size_t  kstrlen(const char *s);
int     kstrcmp(const char *s1, const char *s2);
int     kstrncmp(const char *s1, const char *s2, size_t n);
char    *kstrcpy(char *dst, const char *src);

/* GCC also calls these four by itself (large struct copies, zero-init), but as memset,
   memcpy, memmove and memcmp: lib/string.c gives them these second names. */
void    *kmemset(void *dst, int c, size_t n);
void    *kmemcpy(void *dst, const void *src, size_t n);
void    *kmemmove(void *dst, const void *src, size_t n);
int     kmemcmp(const void *s1, const void *s2, size_t n);

/* Parse a whole decimal or 0x-prefixed hexadecimal number. false if not a number / overflow. */
bool    parse_u32(const char *s, uint32_t *out);

#endif
