#ifndef HASH_H
#define HASH_H
#include <stddef.h>
#include "record.h"

typedef struct { long probes; long ops; } HashStats;   /* probes = nodes/slots examined */

/* ---- Separate chaining ---- */
typedef struct HashChain HashChain;
HashChain  *hc_create(size_t buckets);
void        hc_destroy(HashChain *h);
int         hc_insert(HashChain *h, const Reservation *b, HashStats *s);  /* 1 ok, 0 duplicate */
Reservation *hc_find(HashChain *h, int key, HashStats *s);
int         hc_delete(HashChain *h, int key, HashStats *s);        /* 1 deleted, 0 absent */
size_t      hc_size(const HashChain *h);
double      hc_load(const HashChain *h);

/* ---- Open addressing, linear probing, tombstones ---- */
typedef struct HashOpen HashOpen;
HashOpen   *ho_create(size_t slots);
void        ho_destroy(HashOpen *h);
int         ho_insert(HashOpen *h, const Reservation *b, HashStats *s);   /* 1 ok, 0 dup, -1 full */
const Reservation *ho_find(HashOpen *h, int key, HashStats *s);
int         ho_delete(HashOpen *h, int key, HashStats *s);
size_t      ho_size(const HashOpen *h);
size_t      ho_tombstones(const HashOpen *h);
double      ho_load(const HashOpen *h);
#endif
