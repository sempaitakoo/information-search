#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <dirent.h>

#include "str_util.h"
#include "dynarray.h"
#include "hashtable.h"
#include "porter.h"
#include "idx_format.h"

struct DocInfo {
    char *title;
    char *url;
};

struct DocArray {
    DocInfo *data;
    int len;
    int cap;
};

void da_init(DocArray *a) {
    a->data = NULL;
    a->len = 0;
    a->cap = 0;
}

void da_push(DocArray *a, const char *title, const char *url) {
    if (a->len >= a->cap) {
        int nc = a->cap < 256 ? 256 : a->cap + a->cap / 2;
        a->data = (DocInfo *)realloc(a->data, nc * sizeof(DocInfo));
        a->cap = nc;
    }
    a->data[a->len].title = su_dup(title);
    a->data[a->len].url = su_dup(url);
    a->len++;
}

void da_free(DocArray *a) {
    for (int i = 0; i < a->len; i++) {
        free(a->data[i].title);
        free(a->data[i].url);
    }
    free(a->data);
}

static char *read_line(FILE *f) {
    int cap = 256;
    char *buf = (char *)malloc(cap);
    int len = 0;
    int c;
    while ((c = fgetc(f)) != EOF && c != '\n') {
        if (len + 1 >= cap) {
            cap *= 2;
            buf = (char *)realloc(buf, cap);
        }
        buf[len++] = (char)c;
    }
    if (len == 0 && c == EOF) { free(buf); return NULL; }
    buf[len] = '\0';
    return buf;
}

static char *read_body(FILE *f) {
    int cap = 4096;
    char *buf = (char *)malloc(cap);
    int len = 0;
    int c;
    while ((c = fgetc(f)) != EOF) {
        if (len + 1 >= cap) {
            cap *= 2;
            buf = (char *)realloc(buf, cap);
        }
        buf[len++] = (char)c;
    }
    buf[len] = '\0';
    return buf;
}

static void index_text(HashTable *ht, const char *text, uint32_t doc_id) {
    char word[512];
    int wlen = 0;
    int i = 0;

    while (text[i]) {
        while (text[i] && !su_is_alnum(text[i])) i++;
        if (!text[i]) break;

        wlen = 0;
        while (text[i] && (su_is_alnum(text[i]) || text[i] == '-' || text[i] == '\'')) {
            if (wlen < 510) word[wlen++] = su_tolower_ch(text[i]);
            i++;
        }

        while (wlen > 0 && (word[wlen-1] == '-' || word[wlen-1] == '\'')) wlen--;
        int start = 0;
        while (start < wlen && (word[start] == '-' || word[start] == '\'')) start++;
        if (start > 0) {
            wlen -= start;
            for (int k = 0; k < wlen; k++) word[k] = word[k + start];
        }

        if (wlen < 2) continue;
        word[wlen] = '\0';

        int all_digit = 1;
        for (int k = 0; k < wlen; k++) {
            if (!su_is_digit(word[k])) { all_digit = 0; break; }
        }
        if (all_digit) continue;

        wlen = porter_stem(word, wlen);
        if (wlen < 2) continue;

        HTSlot *slot = ht_get_or_create(ht, word);
        if (slot->postings.len == 0 || slot->postings.data[slot->postings.len - 1] != doc_id) {
            u32_push(&slot->postings, doc_id);
        }
    }
}

static int cmp_dirent_name(const void *a, const void *b) {
    return strcmp(*(const char **)a, *(const char **)b);
}

int main(int argc, char *argv[]) {
    if (argc < 3) {
        fprintf(stderr, "Usage: %s <corpus_dir> <index_file>\n", argv[0]);
        return 1;
    }

    const char *corpus_dir = argv[1];
    const char *index_path = argv[2];

    clock_t t0 = clock();

    DIR *dir = opendir(corpus_dir);
    if (!dir) {
        fprintf(stderr, "Cannot open corpus dir: %s\n", corpus_dir);
        return 1;
    }

    StrArray filenames;
    sa_init(&filenames);
    struct dirent *ent;
    while ((ent = readdir(dir)) != NULL) {
        int nlen = su_len(ent->d_name);
        if (nlen < 5) continue;
        if (!su_eq(ent->d_name + nlen - 4, ".txt")) continue;
        sa_push(&filenames, ent->d_name);
    }
    closedir(dir);

    qsort(filenames.data, filenames.len, sizeof(char *), cmp_dirent_name);

    DocArray docs;
    da_init(&docs);
    HashTable ht;
    ht_init(&ht, 1 << 17);

    long long total_text_bytes = 0;

    for (int fi = 0; fi < filenames.len; fi++) {
        char path[1024];
        snprintf(path, sizeof(path), "%s/%s", corpus_dir, filenames.data[fi]);

        FILE *f = fopen(path, "r");
        if (!f) continue;

        char *title = read_line(f);
        char *url = read_line(f);
        char *body = read_body(f);
        fclose(f);

        if (!title || !url || !body) {
            free(title); free(url); free(body);
            continue;
        }

        uint32_t doc_id = (uint32_t)docs.len;
        da_push(&docs, title, url);

        total_text_bytes += su_len(title) + su_len(body);
        index_text(&ht, title, doc_id);
        index_text(&ht, body, doc_id);

        free(title);
        free(url);
        free(body);

        if ((fi + 1) % 5000 == 0) {
            fprintf(stderr, "  Indexed %d / %d docs...\n", fi + 1, filenames.len);
        }
    }

    fprintf(stderr, "Docs: %d, Terms in HT: %d\n", docs.len, ht.count);

    TermArray terms;
    ta_init(&terms);
    for (int i = 0; i < ht.cap; i++) {
        if (!ht.slots[i].occupied) continue;
        u32_sort(&ht.slots[i].postings);
        u32_unique(&ht.slots[i].postings);
        ta_push(&terms, ht.slots[i].key, ht.slots[i].postings);
        ht.slots[i].postings.data = NULL;
        ht.slots[i].postings.len = 0;
    }
    ta_sort(&terms);

    fprintf(stderr, "Sorted %d terms\n", terms.len);

    FILE *out = fopen(index_path, "wb");
    if (!out) {
        fprintf(stderr, "Cannot open output: %s\n", index_path);
        return 1;
    }

    char zero[32];
    memset(zero, 0, 32);
    fwrite(zero, 1, 32, out);

    uint64_t fwd_off = (uint64_t)ftell(out);
    for (int i = 0; i < docs.len; i++) {
        int ulen = su_len(docs.data[i].url);
        int tlen = su_len(docs.data[i].title);
        write_str(out, docs.data[i].url, ulen);
        write_str(out, docs.data[i].title, tlen);
    }

    uint64_t inv_off = (uint64_t)ftell(out);
    long long total_postings = 0;
    for (int i = 0; i < terms.len; i++) {
        int tlen = su_len(terms.data[i].term);
        write_str(out, terms.data[i].term, tlen);
        write_u32(out, (uint32_t)terms.data[i].postings.len);
        fwrite(terms.data[i].postings.data, 4, terms.data[i].postings.len, out);
        total_postings += terms.data[i].postings.len;
    }

    write_header(out, (uint32_t)docs.len, (uint32_t)terms.len, fwd_off, inv_off);
    fclose(out);

    clock_t t1 = clock();
    double elapsed = (double)(t1 - t0) / CLOCKS_PER_SEC;
    long long index_size = 0;
    FILE *check = fopen(index_path, "rb");
    if (check) { fseek(check, 0, SEEK_END); index_size = ftell(check); fclose(check); }

    fprintf(stderr, "\n=== Indexing stats ===\n");
    fprintf(stderr, "Documents:       %d\n", docs.len);
    fprintf(stderr, "Terms:           %d\n", terms.len);
    fprintf(stderr, "Total postings:  %lld\n", total_postings);
    fprintf(stderr, "Text processed:  %.1f MB\n", total_text_bytes / 1048576.0);
    fprintf(stderr, "Index size:      %.1f MB\n", index_size / 1048576.0);
    fprintf(stderr, "Time:            %.2f s\n", elapsed);
    if (docs.len > 0)
        fprintf(stderr, "Speed:           %.0f docs/s\n", docs.len / elapsed);

    da_free(&docs);
    ta_free(&terms);
    ht_free(&ht);
    sa_free(&filenames);

    return 0;
}
