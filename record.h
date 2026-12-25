/* record.h - shared data model and instrumentation context.
 * Domain: CSU Archery Club bow-reservation system.                        */
#ifndef RECORD_H
#define RECORD_H

typedef enum { ST_RESERVED = 0, ST_PICKED_UP, ST_RETURNED, ST_CANCELLED } ResStatus;

/* One bow reservation (a row of the club's reservations table). */
typedef struct {
    int  ref;         /* reference number = QR pass payload "CSU-XXXXXXXX"  (HASH key)   */
    int  student_id;
    int  bow_id;      /* 1..nbows                                                         */
    int  when;        /* YYYYMMDD*10 + slot(0..4)  (SORT / SEARCH key; many bows share it) */
    int  status;      /* ResStatus                                                        */
    int  credit;      /* 1 = cancelled and weekly-limit credit restored                   */
    char name[24];
} Reservation;

/* CmpCtx: instrumentation context passed to every algorithm.
 *   cmp : key comparisons
 *   swp : element moves/swaps (insertion: shifts; merge: writes to temp;
 *         heap/quick: swaps)
 *   ms  : wall-clock time measured with clock()                          */
typedef struct { long cmp; long swp; double ms; } CmpCtx;

static inline void ctx_reset(CmpCtx *c) { c->cmp = 0; c->swp = 0; c->ms = 0.0; }

static inline int res_cmp(const Reservation *a, const Reservation *b, CmpCtx *c) {
    if (c) c->cmp++;
    return (a->when > b->when) - (a->when < b->when);
}
static inline void res_swap(Reservation *a, Reservation *b, CmpCtx *c) {
    Reservation t = *a; *a = *b; *b = t;
    if (c) c->swp++;
}
#endif
