#include <stdlib.h>
#include "hash.h"

#define PROBE(s) do { if (s) (s)->probes++; } while (0)
#define OP(s)    do { if (s) (s)->ops++;    } while (0)

static unsigned hash_key(int key) {          /* integer mixer (avalanche) */
    unsigned h = (unsigned)key;
    h ^= h >> 16; h *= 2246822519u; h ^= h >> 13; h *= 3266489917u; h ^= h >> 16;
    return h;
}

/* ========================= Chaining ========================= */
typedef struct CNode { Reservation b; struct CNode *next; } CNode;
struct HashChain { CNode **bk; size_t m, count; };

HashChain *hc_create(size_t m) {
    HashChain *h = malloc(sizeof *h);
    if (!h) return NULL;
    h->bk = calloc(m, sizeof(CNode *));
    if (!h->bk) { free(h); return NULL; }
    h->m = m; h->count = 0;
    return h;
}
void hc_destroy(HashChain *h) {
    if (!h) return;
    for (size_t i = 0; i < h->m; i++)
        for (CNode *p = h->bk[i]; p; ) { CNode *nx = p->next; free(p); p = nx; }
    free(h->bk); free(h);
}
int hc_insert(HashChain *h, const Reservation *b, HashStats *s) {
    OP(s);
    size_t i = hash_key(b->ref) % h->m;
    for (CNode *p = h->bk[i]; p; p = p->next) { PROBE(s); if (p->b.ref == b->ref) return 0; }
    CNode *n = malloc(sizeof *n);
    if (!n) return 0;
    n->b = *b; n->next = h->bk[i]; h->bk[i] = n; h->count++;
    return 1;
}
Reservation *hc_find(HashChain *h, int key, HashStats *s) {
    OP(s);
    for (CNode *p = h->bk[hash_key(key) % h->m]; p; p = p->next) {
        PROBE(s);
        if (p->b.ref == key) return &p->b;
    }
    return NULL;
}
int hc_delete(HashChain *h, int key, HashStats *s) {     /* re-links predecessor */
    OP(s);
    CNode **pp = &h->bk[hash_key(key) % h->m];
    while (*pp) {
        PROBE(s);
        if ((*pp)->b.ref == key) { CNode *d = *pp; *pp = d->next; free(d); h->count--; return 1; }
        pp = &(*pp)->next;
    }
    return 0;
}
size_t hc_size(const HashChain *h) { return h->count; }
double hc_load(const HashChain *h) { return (double)h->count / (double)h->m; }

/* ================= Open addressing (linear probing) ================= */
enum { SL_EMPTY = 0, SL_FULL, SL_TOMB };
struct HashOpen { Reservation *slot; unsigned char *st; size_t m, count, tombs; };

HashOpen *ho_create(size_t m) {
    HashOpen *h = malloc(sizeof *h);
    if (!h) return NULL;
    h->slot = malloc(m * sizeof(Reservation));
    h->st = calloc(m, 1);
    if (!h->slot || !h->st) { free(h->slot); free(h->st); free(h); return NULL; }
    h->m = m; h->count = 0; h->tombs = 0;
    return h;
}
void ho_destroy(HashOpen *h) { if (h) { free(h->slot); free(h->st); free(h); } }

/* Probe sequence stops at EMPTY; TOMB slots are skipped (they keep chains intact). */
static long ho_locate(HashOpen *h, int key, HashStats *s) {
    size_t i = hash_key(key) % h->m;
    for (size_t k = 0; k < h->m; k++) {
        size_t idx = (i + k) % h->m;
        PROBE(s);
        if (h->st[idx] == SL_EMPTY) return -1;
        if (h->st[idx] == SL_FULL && h->slot[idx].ref == key) return (long)idx;
    }
    return -1;
}
int ho_insert(HashOpen *h, const Reservation *b, HashStats *s) {
    OP(s);
    size_t i = hash_key(b->ref) % h->m;
    long first_tomb = -1;
    for (size_t k = 0; k < h->m; k++) {
        size_t idx = (i + k) % h->m;
        PROBE(s);
        if (h->st[idx] == SL_EMPTY) {
            if (first_tomb >= 0) { idx = (size_t)first_tomb; h->tombs--; }
            h->slot[idx] = *b; h->st[idx] = SL_FULL; h->count++;
            return 1;
        }
        if (h->st[idx] == SL_TOMB) { if (first_tomb < 0) first_tomb = (long)idx; }
        else if (h->slot[idx].ref == b->ref) return 0;             /* duplicate */
    }
    if (first_tomb >= 0) {                                         /* no EMPTY left */
        h->slot[first_tomb] = *b; h->st[first_tomb] = SL_FULL; h->tombs--; h->count++;
        return 1;
    }
    return -1;                                                     /* table full */
}
const Reservation *ho_find(HashOpen *h, int key, HashStats *s) {
    OP(s);
    long i = ho_locate(h, key, s);
    return i < 0 ? NULL : &h->slot[i];
}
int ho_delete(HashOpen *h, int key, HashStats *s) {
    OP(s);
    long i = ho_locate(h, key, s);
    if (i < 0) return 0;
    h->st[i] = SL_TOMB; h->count--; h->tombs++;
    return 1;
}
size_t ho_size(const HashOpen *h) { return h->count; }
size_t ho_tombstones(const HashOpen *h) { return h->tombs; }
double ho_load(const HashOpen *h) { return (double)h->count / (double)h->m; }
