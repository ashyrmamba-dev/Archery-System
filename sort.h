#ifndef SORT_H
#define SORT_H
#include "record.h"

typedef enum {
    SORT_INSERTION, SORT_MERGE_REC, SORT_MERGE_ITER,
    SORT_HEAP, SORT_QUICK, SORT_QUICK_NAIVE, SORT_COUNT
} SortAlgo;

const char *sort_name(SortAlgo a);
/* Sort a[0..n-1] ascending by id. Fills ctx (cmp, swp, ms) if non-NULL.
 * Returns 0 on success, -1 if memory allocation failed.                  */
int  sort_res(Reservation *a, int n, SortAlgo algo, CmpCtx *ctx);
int  is_sorted_res(const Reservation *a, int n);
#endif
