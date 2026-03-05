#ifndef DYNARRAY_H
#define DYNARRAY_H

#include <cstdlib>
#include <cstdint>
#include <cstring>

struct U32Array {
    uint32_t *data;
    int len;
    int cap;
};

inline void u32_init(U32Array *a) {
    a->data = NULL;
    a->len = 0;
    a->cap = 0;
}

inline void u32_free(U32Array *a) {
    free(a->data);
    a->data = NULL;
    a->len = 0;
    a->cap = 0;
}

inline void u32_grow(U32Array *a) {
    int new_cap = a->cap < 16 ? 16 : a->cap + a->cap / 2;
    a->data = (uint32_t *)realloc(a->data, new_cap * sizeof(uint32_t));
    a->cap = new_cap;
}

inline void u32_push(U32Array *a, uint32_t val) {
    if (a->len >= a->cap) u32_grow(a);
    a->data[a->len++] = val;
}

inline void u32_sort(U32Array *a) {
    int n = a->len;
    int gap = 1;
    while (gap < n / 3) gap = gap * 3 + 1;

    while (gap >= 1) {
        for (int i = gap; i < n; i++) {
            uint32_t tmp = a->data[i];
            int j = i;
            while (j >= gap && a->data[j - gap] > tmp) {
                a->data[j] = a->data[j - gap];
                j -= gap;
            }
            a->data[j] = tmp;
        }
        gap /= 3;
    }
}

inline void u32_unique(U32Array *a) {
    if (a->len <= 1) return;
    int w = 1;
    for (int r = 1; r < a->len; r++) {
        if (a->data[r] != a->data[w - 1]) {
            a->data[w++] = a->data[r];
        }
    }
    a->len = w;
}

inline U32Array u32_intersect(const U32Array *a, const U32Array *b) {
    U32Array out;
    u32_init(&out);
    int i = 0, j = 0;
    while (i < a->len && j < b->len) {
        if (a->data[i] == b->data[j]) {
            u32_push(&out, a->data[i]);
            i++;
            j++;
        } else if (a->data[i] < b->data[j]) {
            i++;
        } else {
            j++;
        }
    }
    return out;
}

inline U32Array u32_union(const U32Array *a, const U32Array *b) {
    U32Array out;
    u32_init(&out);
    int i = 0, j = 0;
    while (i < a->len && j < b->len) {
        if (a->data[i] == b->data[j]) {
            u32_push(&out, a->data[i]);
            i++;
            j++;
        } else if (a->data[i] < b->data[j]) {
            u32_push(&out, a->data[i]);
            i++;
        } else {
            u32_push(&out, b->data[j]);
            j++;
        }
    }
    while (i < a->len) u32_push(&out, a->data[i++]);
    while (j < b->len) u32_push(&out, b->data[j++]);
    return out;
}

inline U32Array u32_diff(const U32Array *a, const U32Array *b) {
    U32Array out;
    u32_init(&out);
    int i = 0, j = 0;
    while (i < a->len && j < b->len) {
        if (a->data[i] == b->data[j]) {
            i++;
            j++;
        } else if (a->data[i] < b->data[j]) {
            u32_push(&out, a->data[i]);
            i++;
        } else {
            j++;
        }
    }
    while (i < a->len) u32_push(&out, a->data[i++]);
    return out;
}

inline U32Array u32_copy(const U32Array *src) {
    U32Array out;
    out.len = src->len;
    out.cap = src->len > 0 ? src->len : 1;
    out.data = (uint32_t *)malloc(out.cap * sizeof(uint32_t));
    memcpy(out.data, src->data, src->len * sizeof(uint32_t));
    return out;
}

struct StrArray {
    char **data;
    int len;
    int cap;
};

inline void sa_init(StrArray *a) {
    a->data = NULL;
    a->len = 0;
    a->cap = 0;
}

inline void sa_push(StrArray *a, const char *s) {
    if (a->len >= a->cap) {
        int new_cap = a->cap < 16 ? 16 : a->cap + a->cap / 2;
        a->data = (char **)realloc(a->data, new_cap * sizeof(char *));
        a->cap = new_cap;
    }
    int n = 0;
    while (s[n]) n++;
    char *dup = (char *)malloc(n + 1);
    for (int i = 0; i <= n; i++) dup[i] = s[i];
    a->data[a->len++] = dup;
}

inline void sa_free(StrArray *a) {
    for (int i = 0; i < a->len; i++) free(a->data[i]);
    free(a->data);
    a->data = NULL;
    a->len = 0;
    a->cap = 0;
}

#endif
