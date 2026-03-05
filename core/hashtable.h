#ifndef HASHTABLE_H
#define HASHTABLE_H

#include "str_util.h"
#include "dynarray.h"

inline uint32_t sdbm_hash(const char *s) {
    uint32_t h = 0;
    while (*s) {
        h = (unsigned char)(*s) + (h << 6) + (h << 16) - h;
        s++;
    }
    return h;
}

struct HTSlot {
    char *key;
    U32Array postings;
    int occupied;
};

struct HashTable {
    HTSlot *slots;
    int cap;
    int count;
};

inline void ht_init(HashTable *ht, int initial_cap) {
    ht->cap = initial_cap;
    ht->count = 0;
    ht->slots = (HTSlot *)calloc(initial_cap, sizeof(HTSlot));
}

inline void ht_free(HashTable *ht) {
    for (int i = 0; i < ht->cap; i++) {
        if (ht->slots[i].occupied) {
            free(ht->slots[i].key);
            u32_free(&ht->slots[i].postings);
        }
    }
    free(ht->slots);
    ht->slots = NULL;
    ht->cap = 0;
    ht->count = 0;
}

inline int ht_probe(uint32_t h, int i, int cap) {
    uint32_t step = 1 + (h % (cap - 1));
    return (int)((h + (uint32_t)i * step) % (uint32_t)cap);
}

inline void ht_resize(HashTable *ht) {
    int old_cap = ht->cap;
    HTSlot *old_slots = ht->slots;
    int new_cap = old_cap * 2;

    ht->slots = (HTSlot *)calloc(new_cap, sizeof(HTSlot));
    ht->cap = new_cap;
    ht->count = 0;

    for (int i = 0; i < old_cap; i++) {
        if (!old_slots[i].occupied) continue;

        uint32_t h = sdbm_hash(old_slots[i].key);
        for (int j = 0; ; j++) {
            int pos = ht_probe(h, j, new_cap);
            if (!ht->slots[pos].occupied) {
                ht->slots[pos].key = old_slots[i].key;
                ht->slots[pos].postings = old_slots[i].postings;
                ht->slots[pos].occupied = 1;
                ht->count++;
                break;
            }
        }
    }

    free(old_slots);
}

inline HTSlot *ht_get_or_create(HashTable *ht, const char *key) {
    if (ht->count * 100 > ht->cap * 65) {
        ht_resize(ht);
    }

    uint32_t h = sdbm_hash(key);
    for (int i = 0; ; i++) {
        int pos = ht_probe(h, i, ht->cap);
        if (!ht->slots[pos].occupied) {
            ht->slots[pos].key = su_dup(key);
            u32_init(&ht->slots[pos].postings);
            ht->slots[pos].occupied = 1;
            ht->count++;
            return &ht->slots[pos];
        }
        if (su_eq(ht->slots[pos].key, key)) {
            return &ht->slots[pos];
        }
    }
}

inline HTSlot *ht_find(HashTable *ht, const char *key) {
    uint32_t h = sdbm_hash(key);
    for (int i = 0; ; i++) {
        int pos = ht_probe(h, i, ht->cap);
        if (!ht->slots[pos].occupied) return NULL;
        if (su_eq(ht->slots[pos].key, key)) return &ht->slots[pos];
    }
}

struct TermEntry {
    char *term;
    U32Array postings;
};

struct TermArray {
    TermEntry *data;
    int len;
    int cap;
};

inline void ta_init(TermArray *a) {
    a->data = NULL;
    a->len = 0;
    a->cap = 0;
}

inline void ta_push(TermArray *a, const char *term, U32Array posts) {
    if (a->len >= a->cap) {
        int new_cap = a->cap < 16 ? 16 : a->cap + a->cap / 2;
        a->data = (TermEntry *)realloc(a->data, new_cap * sizeof(TermEntry));
        a->cap = new_cap;
    }
    a->data[a->len].term = su_dup(term);
    a->data[a->len].postings = posts;
    a->len++;
}

inline void ta_sort(TermArray *a) {
    int n = a->len;
    int gap = 1;
    while (gap < n / 3) gap = gap * 3 + 1;

    while (gap >= 1) {
        for (int i = gap; i < n; i++) {
            TermEntry tmp = a->data[i];
            int j = i;
            while (j >= gap && su_cmp(a->data[j - gap].term, tmp.term) > 0) {
                a->data[j] = a->data[j - gap];
                j -= gap;
            }
            a->data[j] = tmp;
        }
        gap /= 3;
    }
}

inline void ta_free(TermArray *a) {
    for (int i = 0; i < a->len; i++) {
        free(a->data[i].term);
        u32_free(&a->data[i].postings);
    }
    free(a->data);
    a->data = NULL;
    a->len = 0;
    a->cap = 0;
}

#endif
