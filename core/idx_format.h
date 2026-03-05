#ifndef IDX_FORMAT_H
#define IDX_FORMAT_H

#include <cstdio>
#include <cstdint>
#include <cstdlib>
#include <cstring>

struct ASTRHeader {
    char magic[4];
    uint32_t version;
    uint32_t num_docs;
    uint32_t num_terms;
    uint64_t fwd_offset;
    uint64_t inv_offset;
};

inline void write_u16(FILE *f, uint16_t v) { fwrite(&v, 2, 1, f); }
inline void write_u32(FILE *f, uint32_t v) { fwrite(&v, 4, 1, f); }
inline void write_u64(FILE *f, uint64_t v) { fwrite(&v, 8, 1, f); }

inline uint16_t read_u16(FILE *f) { uint16_t v = 0; fread(&v, 2, 1, f); return v; }
inline uint32_t read_u32(FILE *f) { uint32_t v = 0; fread(&v, 4, 1, f); return v; }
inline uint64_t read_u64(FILE *f) { uint64_t v = 0; fread(&v, 8, 1, f); return v; }

inline void write_str(FILE *f, const char *s, int len) {
    write_u16(f, (uint16_t)len);
    fwrite(s, 1, len, f);
}

inline char *read_str(FILE *f) {
    uint16_t len = read_u16(f);
    char *s = (char *)malloc(len + 1);
    fread(s, 1, len, f);
    s[len] = '\0';
    return s;
}

inline void write_header(FILE *f, uint32_t num_docs, uint32_t num_terms,
                          uint64_t fwd_off, uint64_t inv_off) {
    fseek(f, 0, SEEK_SET);
    fwrite("ASTR", 1, 4, f);
    write_u32(f, 1);
    write_u32(f, num_docs);
    write_u32(f, num_terms);
    write_u64(f, fwd_off);
    write_u64(f, inv_off);
}

inline int read_header(FILE *f, ASTRHeader *hdr) {
    fseek(f, 0, SEEK_SET);
    fread(hdr->magic, 1, 4, f);
    if (hdr->magic[0] != 'A' || hdr->magic[1] != 'S' ||
        hdr->magic[2] != 'T' || hdr->magic[3] != 'R') return 0;
    hdr->version = read_u32(f);
    hdr->num_docs = read_u32(f);
    hdr->num_terms = read_u32(f);
    hdr->fwd_offset = read_u64(f);
    hdr->inv_offset = read_u64(f);
    return 1;
}

#endif
