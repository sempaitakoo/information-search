#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>

#include "str_util.h"
#include "dynarray.h"
#include "porter.h"
#include "idx_format.h"

struct SearchDoc {
    char *url;
    char *title;
};

struct SearchTerm {
    char *term;
    uint32_t post_count;
    uint32_t *doc_ids;
};

struct SearchIndex {
    SearchDoc *docs;
    int num_docs;
    SearchTerm *terms;
    int num_terms;
};

int load_index(const char *path, SearchIndex *idx) {
    FILE *f = fopen(path, "rb");
    if (!f) return 0;

    ASTRHeader hdr;
    if (!read_header(f, &hdr)) { fclose(f); return 0; }

    idx->num_docs = (int)hdr.num_docs;
    idx->num_terms = (int)hdr.num_terms;

    idx->docs = (SearchDoc *)malloc(hdr.num_docs * sizeof(SearchDoc));
    fseek(f, (long)hdr.fwd_offset, SEEK_SET);
    for (uint32_t i = 0; i < hdr.num_docs; i++) {
        idx->docs[i].url = read_str(f);
        idx->docs[i].title = read_str(f);
    }

    idx->terms = (SearchTerm *)malloc(hdr.num_terms * sizeof(SearchTerm));
    fseek(f, (long)hdr.inv_offset, SEEK_SET);
    for (uint32_t i = 0; i < hdr.num_terms; i++) {
        idx->terms[i].term = read_str(f);
        idx->terms[i].post_count = read_u32(f);
        idx->terms[i].doc_ids = (uint32_t *)malloc(idx->terms[i].post_count * 4);
        fread(idx->terms[i].doc_ids, 4, idx->terms[i].post_count, f);
    }

    fclose(f);
    return 1;
}

void free_index(SearchIndex *idx) {
    for (int i = 0; i < idx->num_docs; i++) {
        free(idx->docs[i].url);
        free(idx->docs[i].title);
    }
    free(idx->docs);
    for (int i = 0; i < idx->num_terms; i++) {
        free(idx->terms[i].term);
        free(idx->terms[i].doc_ids);
    }
    free(idx->terms);
}

int find_term(SearchIndex *idx, const char *term) {
    int lo = 0, hi = idx->num_terms - 1;
    while (lo <= hi) {
        int mid = lo + (hi - lo) / 2;
        int cmp = su_cmp(idx->terms[mid].term, term);
        if (cmp == 0) return mid;
        if (cmp < 0) lo = mid + 1;
        else hi = mid - 1;
    }
    return -1;
}

U32Array get_postings(SearchIndex *idx, const char *term) {
    int ti = find_term(idx, term);
    if (ti < 0) {
        U32Array empty;
        u32_init(&empty);
        return empty;
    }
    U32Array a;
    a.data = (uint32_t *)malloc(idx->terms[ti].post_count * 4);
    a.len = (int)idx->terms[ti].post_count;
    a.cap = a.len;
    memcpy(a.data, idx->terms[ti].doc_ids, a.len * 4);
    return a;
}

U32Array all_docs(SearchIndex *idx) {
    U32Array a;
    a.len = idx->num_docs;
    a.cap = idx->num_docs;
    a.data = (uint32_t *)malloc(a.len * 4);
    for (int i = 0; i < a.len; i++) a.data[i] = (uint32_t)i;
    return a;
}

enum TokenType {
    TOK_TERM, TOK_AND, TOK_OR, TOK_NOT,
    TOK_LPAREN, TOK_RPAREN, TOK_EOF
};

struct Token {
    TokenType type;
    char text[256];
};

struct Lexer {
    const char *input;
    int pos;
    Token cur;
};

void lex_next(Lexer *lex) {
    const char *s = lex->input;
    int i = lex->pos;

    while (s[i] == ' ' || s[i] == '\t') i++;

    if (s[i] == '\0' || s[i] == '\n' || s[i] == '\r') {
        lex->cur.type = TOK_EOF;
        lex->pos = i;
        return;
    }

    if (s[i] == '(') { lex->cur.type = TOK_LPAREN; lex->pos = i + 1; return; }
    if (s[i] == ')') { lex->cur.type = TOK_RPAREN; lex->pos = i + 1; return; }
    if (s[i] == '!') { lex->cur.type = TOK_NOT; lex->pos = i + 1; return; }

    if (s[i] == '&' && s[i+1] == '&') {
        lex->cur.type = TOK_AND;
        lex->pos = i + 2;
        return;
    }
    if (s[i] == '|' && s[i+1] == '|') {
        lex->cur.type = TOK_OR;
        lex->pos = i + 2;
        return;
    }

    int start = i;
    while (s[i] && s[i] != ' ' && s[i] != '\t' && s[i] != '(' && s[i] != ')' &&
           s[i] != '!' && s[i] != '\n' && s[i] != '\r' &&
           !(s[i] == '&' && s[i+1] == '&') &&
           !(s[i] == '|' && s[i+1] == '|')) {
        i++;
    }

    int len = i - start;
    if (len > 254) len = 254;
    for (int k = 0; k < len; k++) lex->cur.text[k] = su_tolower_ch(s[start + k]);
    lex->cur.text[len] = '\0';

    porter_stem(lex->cur.text, len);

    lex->cur.type = TOK_TERM;
    lex->pos = i;
}

struct QueryNode {
    enum { ND_TERM, ND_AND, ND_OR, ND_NOT } type;
    char term[256];
    QueryNode *left;
    QueryNode *right;
};

QueryNode *new_node() {
    QueryNode *n = (QueryNode *)calloc(1, sizeof(QueryNode));
    return n;
}

void free_node(QueryNode *n) {
    if (!n) return;
    free_node(n->left);
    free_node(n->right);
    free(n);
}

QueryNode *parse_or(Lexer *lex);

QueryNode *parse_atom(Lexer *lex) {
    if (lex->cur.type == TOK_LPAREN) {
        lex_next(lex);
        QueryNode *n = parse_or(lex);
        if (lex->cur.type == TOK_RPAREN) lex_next(lex);
        return n;
    }
    if (lex->cur.type == TOK_TERM) {
        QueryNode *n = new_node();
        n->type = QueryNode::ND_TERM;
        su_copy(n->term, lex->cur.text);
        lex_next(lex);
        return n;
    }
    return NULL;
}

QueryNode *parse_not(Lexer *lex) {
    if (lex->cur.type == TOK_NOT) {
        lex_next(lex);
        QueryNode *child = parse_not(lex);
        QueryNode *n = new_node();
        n->type = QueryNode::ND_NOT;
        n->left = child;
        return n;
    }
    return parse_atom(lex);
}

QueryNode *parse_and(Lexer *lex) {
    QueryNode *left = parse_not(lex);
    while (lex->cur.type == TOK_AND ||
           lex->cur.type == TOK_TERM ||
           lex->cur.type == TOK_NOT ||
           lex->cur.type == TOK_LPAREN) {
        if (lex->cur.type == TOK_AND) lex_next(lex);
        QueryNode *right = parse_not(lex);
        QueryNode *n = new_node();
        n->type = QueryNode::ND_AND;
        n->left = left;
        n->right = right;
        left = n;
    }
    return left;
}

QueryNode *parse_or(Lexer *lex) {
    QueryNode *left = parse_and(lex);
    while (lex->cur.type == TOK_OR) {
        lex_next(lex);
        QueryNode *right = parse_and(lex);
        QueryNode *n = new_node();
        n->type = QueryNode::ND_OR;
        n->left = left;
        n->right = right;
        left = n;
    }
    return left;
}

U32Array evaluate(QueryNode *node, SearchIndex *idx) {
    if (!node) {
        U32Array empty;
        u32_init(&empty);
        return empty;
    }

    if (node->type == QueryNode::ND_TERM) {
        return get_postings(idx, node->term);
    }

    if (node->type == QueryNode::ND_AND) {
        U32Array a = evaluate(node->left, idx);
        U32Array b = evaluate(node->right, idx);
        U32Array result = u32_intersect(&a, &b);
        u32_free(&a);
        u32_free(&b);
        return result;
    }

    if (node->type == QueryNode::ND_OR) {
        U32Array a = evaluate(node->left, idx);
        U32Array b = evaluate(node->right, idx);
        U32Array result = u32_union(&a, &b);
        u32_free(&a);
        u32_free(&b);
        return result;
    }

    if (node->type == QueryNode::ND_NOT) {
        U32Array a = evaluate(node->left, idx);
        U32Array everything = all_docs(idx);
        U32Array result = u32_diff(&everything, &a);
        u32_free(&a);
        u32_free(&everything);
        return result;
    }

    U32Array empty;
    u32_init(&empty);
    return empty;
}

void print_results_plain(SearchIndex *idx, U32Array *results, int limit) {
    int n = results->len < limit ? results->len : limit;
    printf("Results: %d\n", results->len);
    for (int i = 0; i < n; i++) {
        uint32_t did = results->data[i];
        printf("%d\t%s\t%s\n", did, idx->docs[did].title, idx->docs[did].url);
    }
}

void print_results_json(SearchIndex *idx, U32Array *results, const char *query, double ms) {
    printf("{\"query\":\"");
    for (int i = 0; query[i] && query[i] != '\n'; i++) {
        if (query[i] == '"' || query[i] == '\\') printf("\\");
        printf("%c", query[i]);
    }
    printf("\",\"count\":%d,\"time_ms\":%.1f,\"results\":[", results->len, ms);
    int n = results->len < 500 ? results->len : 500;
    for (int i = 0; i < n; i++) {
        uint32_t did = results->data[i];
        if (i > 0) printf(",");
        printf("{\"id\":%u,\"title\":\"", did);
        const char *t = idx->docs[did].title;
        for (int k = 0; t[k]; k++) {
            if (t[k] == '"' || t[k] == '\\') printf("\\");
            printf("%c", t[k]);
        }
        printf("\",\"url\":\"");
        const char *u = idx->docs[did].url;
        for (int k = 0; u[k]; k++) {
            if (u[k] == '"' || u[k] == '\\') printf("\\");
            printf("%c", u[k]);
        }
        printf("\"}");
    }
    printf("]}\n");
}

int main(int argc, char *argv[]) {
    if (argc < 2) {
        fprintf(stderr, "Usage: %s <index_file> [--json]\n", argv[0]);
        return 1;
    }

    const char *index_path = argv[1];
    int json_mode = 0;
    for (int i = 2; i < argc; i++) {
        if (su_eq(argv[i], "--json")) json_mode = 1;
    }

    SearchIndex idx;
    if (!load_index(index_path, &idx)) {
        fprintf(stderr, "Failed to load index: %s\n", index_path);
        return 1;
    }
    fprintf(stderr, "Loaded index: %d docs, %d terms\n", idx.num_docs, idx.num_terms);

    char line[4096];
    while (fgets(line, sizeof(line), stdin)) {
        int llen = su_len(line);
        while (llen > 0 && (line[llen-1] == '\n' || line[llen-1] == '\r')) {
            line[--llen] = '\0';
        }
        if (llen == 0) continue;

        clock_t t0 = clock();

        Lexer lex;
        lex.input = line;
        lex.pos = 0;
        lex_next(&lex);

        QueryNode *root = parse_or(&lex);
        U32Array results = evaluate(root, &idx);
        free_node(root);

        clock_t t1 = clock();
        double ms = (double)(t1 - t0) / CLOCKS_PER_SEC * 1000.0;

        if (json_mode) {
            print_results_json(&idx, &results, line, ms);
        } else {
            printf("Query: %s\n", line);
            printf("Time: %.1f ms\n", ms);
            print_results_plain(&idx, &results, 50);
            printf("\n");
        }

        u32_free(&results);
        fflush(stdout);
    }

    free_index(&idx);
    return 0;
}
