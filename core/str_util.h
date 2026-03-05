#ifndef STR_UTIL_H
#define STR_UTIL_H

#include <cstdlib>
#include <cstring>
#include <cstdint>

inline int su_len(const char *s) {
    int n = 0;
    while (s[n]) n++;
    return n;
}

inline char *su_dup(const char *s) {
    int n = su_len(s);
    char *out = (char *)malloc(n + 1);
    for (int i = 0; i <= n; i++) out[i] = s[i];
    return out;
}

inline int su_cmp(const char *a, const char *b) {
    while (*a && *b) {
        if (*a != *b) return (unsigned char)*a - (unsigned char)*b;
        a++;
        b++;
    }
    return (unsigned char)*a - (unsigned char)*b;
}

inline int su_eq(const char *a, const char *b) {
    return su_cmp(a, b) == 0;
}

inline char su_tolower_ch(char c) {
    if (c >= 'A' && c <= 'Z') return c + 32;
    return c;
}

inline void su_lower(char *s) {
    for (int i = 0; s[i]; i++) {
        s[i] = su_tolower_ch(s[i]);
    }
}

inline int su_is_alpha(char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
}

inline int su_is_digit(char c) {
    return c >= '0' && c <= '9';
}

inline int su_is_alnum(char c) {
    return su_is_alpha(c) || su_is_digit(c);
}

inline char *su_copy(char *dst, const char *src) {
    int i = 0;
    while (src[i]) { dst[i] = src[i]; i++; }
    dst[i] = '\0';
    return dst;
}

inline int su_endswith(const char *s, int slen, const char *suffix, int suflen) {
    if (suflen > slen) return 0;
    return su_cmp(s + slen - suflen, suffix) == 0;
}

inline int su_has_vowel(const char *s, int len) {
    for (int i = 0; i < len; i++) {
        char c = s[i];
        if (c == 'a' || c == 'e' || c == 'i' || c == 'o' || c == 'u') return 1;
    }
    return 0;
}

#endif
