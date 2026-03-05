#ifndef PORTER_H
#define PORTER_H

#include "str_util.h"

static int p_is_consonant(const char *w, int i) {
    char c = w[i];
    if (c == 'a' || c == 'e' || c == 'i' || c == 'o' || c == 'u') return 0;
    if (c == 'y') {
        if (i == 0) return 1;
        return !p_is_consonant(w, i - 1);
    }
    return 1;
}

static int p_measure(const char *w, int len) {
    int m = 0;
    int i = 0;
    while (i < len && p_is_consonant(w, i)) i++;
    while (i < len) {
        while (i < len && !p_is_consonant(w, i)) i++;
        if (i >= len) break;
        m++;
        while (i < len && p_is_consonant(w, i)) i++;
    }
    return m;
}

static int p_has_vowel(const char *w, int len) {
    for (int i = 0; i < len; i++) {
        if (!p_is_consonant(w, i)) return 1;
    }
    return 0;
}

static int p_ends(const char *w, int len, const char *s) {
    int slen = su_len(s);
    if (slen > len) return 0;
    for (int i = 0; i < slen; i++) {
        if (w[len - slen + i] != s[i]) return 0;
    }
    return 1;
}

static int p_double_c(const char *w, int len) {
    if (len < 2) return 0;
    if (w[len - 1] != w[len - 2]) return 0;
    return p_is_consonant(w, len - 1);
}

static int p_cvc(const char *w, int len) {
    if (len < 3) return 0;
    if (!p_is_consonant(w, len - 1)) return 0;
    if (p_is_consonant(w, len - 2)) return 0;
    if (!p_is_consonant(w, len - 3)) return 0;
    char c = w[len - 1];
    if (c == 'w' || c == 'x' || c == 'y') return 0;
    return 1;
}

static void p_setto(char *w, int *len, const char *s) {
    int slen = su_len(s);
    for (int i = 0; i < slen; i++) w[*len + i] = s[i];
    *len = *len + slen;
    w[*len] = '\0';
}

static int p_replace(char *w, int *len, const char *suffix, const char *rep, int min_m) {
    int slen = su_len(suffix);
    if (!p_ends(w, *len, suffix)) return 0;
    int stem_len = *len - slen;
    if (p_measure(w, stem_len) > min_m ||
        (min_m == 0 && p_measure(w, stem_len) >= min_m)) {
        *len = stem_len;
        w[*len] = '\0';
        if (rep[0]) p_setto(w, len, rep);
        return 1;
    }
    return 0;
}

inline int porter_stem(char *w, int len) {
    if (len <= 2) return len;

    if (p_ends(w, len, "sses")) { len -= 2; w[len] = '\0'; }
    else if (p_ends(w, len, "ies")) { len -= 2; w[len] = '\0'; }
    else if (!p_ends(w, len, "ss") && p_ends(w, len, "s")) { len--; w[len] = '\0'; }

    int step1b_extra = 0;
    if (p_ends(w, len, "eed")) {
        if (p_measure(w, len - 3) > 0) { len--; w[len] = '\0'; }
    } else if (p_ends(w, len, "ed") && p_has_vowel(w, len - 2)) {
        len -= 2; w[len] = '\0';
        step1b_extra = 1;
    } else if (p_ends(w, len, "ing") && p_has_vowel(w, len - 3)) {
        len -= 3; w[len] = '\0';
        step1b_extra = 1;
    }
    if (step1b_extra) {
        if (p_ends(w, len, "at") || p_ends(w, len, "bl") || p_ends(w, len, "iz")) {
            w[len] = 'e'; len++; w[len] = '\0';
        } else if (p_double_c(w, len) && w[len-1] != 'l' && w[len-1] != 's' && w[len-1] != 'z') {
            len--; w[len] = '\0';
        } else if (p_measure(w, len) == 1 && p_cvc(w, len)) {
            w[len] = 'e'; len++; w[len] = '\0';
        }
    }

    if (p_ends(w, len, "y") && p_has_vowel(w, len - 1)) {
        w[len - 1] = 'i'; w[len] = '\0';
    }

    if (len > 1) {
        switch (w[len - 2]) {
        case 'a':
            p_replace(w, &len, "ational", "ate", 0) ||
            p_replace(w, &len, "tional", "tion", 0);
            break;
        case 'c':
            p_replace(w, &len, "enci", "ence", 0) ||
            p_replace(w, &len, "anci", "ance", 0);
            break;
        case 'e':
            p_replace(w, &len, "izer", "ize", 0);
            break;
        case 'l':
            p_replace(w, &len, "abli", "able", 0) ||
            p_replace(w, &len, "alli", "al", 0) ||
            p_replace(w, &len, "entli", "ent", 0) ||
            p_replace(w, &len, "eli", "e", 0) ||
            p_replace(w, &len, "ousli", "ous", 0);
            break;
        case 'o':
            p_replace(w, &len, "ization", "ize", 0) ||
            p_replace(w, &len, "ation", "ate", 0) ||
            p_replace(w, &len, "ator", "ate", 0);
            break;
        case 's':
            p_replace(w, &len, "alism", "al", 0) ||
            p_replace(w, &len, "iveness", "ive", 0) ||
            p_replace(w, &len, "fulness", "ful", 0) ||
            p_replace(w, &len, "ousness", "ous", 0);
            break;
        case 't':
            p_replace(w, &len, "aliti", "al", 0) ||
            p_replace(w, &len, "iviti", "ive", 0) ||
            p_replace(w, &len, "biliti", "ble", 0);
            break;
        }
    }

    if (len > 0) {
        switch (w[len - 1]) {
        case 'e':
            p_replace(w, &len, "icate", "ic", 0) ||
            p_replace(w, &len, "ative", "", 0) ||
            p_replace(w, &len, "alize", "al", 0);
            break;
        case 'i':
            p_replace(w, &len, "iciti", "ic", 0);
            break;
        case 'l':
            p_replace(w, &len, "ical", "ic", 0) ||
            p_replace(w, &len, "ful", "", 0);
            break;
        case 's':
            p_replace(w, &len, "ness", "", 0);
            break;
        }
    }

    if (len > 1) {
        switch (w[len - 2]) {
        case 'a':
            if (p_ends(w, len, "al") && p_measure(w, len-2) > 1) { len -= 2; w[len] = '\0'; }
            break;
        case 'c':
            if ((p_ends(w, len, "ance") || p_ends(w, len, "ence")) && p_measure(w, len-4) > 1) { len -= 4; w[len] = '\0'; }
            break;
        case 'e':
            if (p_ends(w, len, "er") && p_measure(w, len-2) > 1) { len -= 2; w[len] = '\0'; }
            break;
        case 'i':
            if (p_ends(w, len, "ic") && p_measure(w, len-2) > 1) { len -= 2; w[len] = '\0'; }
            break;
        case 'l':
            if ((p_ends(w, len, "able") || p_ends(w, len, "ible")) && p_measure(w, len-4) > 1) { len -= 4; w[len] = '\0'; }
            break;
        case 'n':
            if (p_ends(w, len, "ant") && p_measure(w, len-3) > 1) { len -= 3; w[len] = '\0'; }
            else if (p_ends(w, len, "ement") && p_measure(w, len-5) > 1) { len -= 5; w[len] = '\0'; }
            else if (p_ends(w, len, "ment") && p_measure(w, len-4) > 1) { len -= 4; w[len] = '\0'; }
            else if (p_ends(w, len, "ent") && p_measure(w, len-3) > 1) { len -= 3; w[len] = '\0'; }
            break;
        case 'o':
            if (p_ends(w, len, "ion") && len >= 4 && (w[len-4] == 's' || w[len-4] == 't') && p_measure(w, len-3) > 1) { len -= 3; w[len] = '\0'; }
            else if (p_ends(w, len, "ou") && p_measure(w, len-2) > 1) { len -= 2; w[len] = '\0'; }
            break;
        case 's':
            if (p_ends(w, len, "ism") && p_measure(w, len-3) > 1) { len -= 3; w[len] = '\0'; }
            break;
        case 't':
            if (p_ends(w, len, "ate") && p_measure(w, len-3) > 1) { len -= 3; w[len] = '\0'; }
            else if (p_ends(w, len, "iti") && p_measure(w, len-3) > 1) { len -= 3; w[len] = '\0'; }
            break;
        case 'u':
            if (p_ends(w, len, "ous") && p_measure(w, len-3) > 1) { len -= 3; w[len] = '\0'; }
            break;
        case 'v':
            if (p_ends(w, len, "ive") && p_measure(w, len-3) > 1) { len -= 3; w[len] = '\0'; }
            break;
        case 'z':
            if (p_ends(w, len, "ize") && p_measure(w, len-3) > 1) { len -= 3; w[len] = '\0'; }
            break;
        }
    }

    if (p_ends(w, len, "e")) {
        int m = p_measure(w, len - 1);
        if (m > 1 || (m == 1 && !p_cvc(w, len - 1))) {
            len--; w[len] = '\0';
        }
    }

    if (p_measure(w, len) > 1 && p_double_c(w, len) && w[len - 1] == 'l') {
        len--; w[len] = '\0';
    }

    return len;
}

#endif
