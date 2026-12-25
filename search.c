#include <math.h>
#include "search.h"
#include "sort.h"

int linear_search(const Reservation *a, int n, int key, CmpCtx *c) {
    for (int i = 0; i < n; i++) {
        if (c) c->cmp++;
        if (a[i].when == key) return i;
    }
    return -1;
}

/* lower-bound style: finds the first element >= key, then checks equality. */
int binary_search_iter(const Reservation *a, int n, int key, CmpCtx *c) {
    int lo = 0, hi = n;
    while (lo < hi) {
        int mid = lo + (hi - lo) / 2;
        if (c) c->cmp++;
        if (a[mid].when < key) lo = mid + 1; else hi = mid;
    }
    if (lo < n) { if (c) c->cmp++; if (a[lo].when == key) return lo; }
    return -1;
}

static int bs_rec(const Reservation *a, int lo, int hi, int key, CmpCtx *c) {   /* [lo,hi) */
    if (lo >= hi) return lo;
    int mid = lo + (hi - lo) / 2;
    if (c) c->cmp++;
    if (a[mid].when < key) return bs_rec(a, mid + 1, hi, key, c);
    return bs_rec(a, lo, mid, key, c);
}
int binary_search_rec(const Reservation *a, int n, int key, CmpCtx *c) {
    int p = bs_rec(a, 0, n, key, c);
    if (p < n) { if (c) c->cmp++; if (a[p].when == key) return p; }
    return -1;
}

int lower_bound_when(const Reservation *a, int n, int key, CmpCtx *c) {
    int lo = 0, hi = n;
    while (lo < hi) {
        int mid = lo + (hi - lo) / 2;
        if (c) c->cmp++;
        if (a[mid].when < key) lo = mid + 1; else hi = mid;
    }
    return lo;
}

int binary_search_safe(const Reservation *a, int n, int key, CmpCtx *c) {
    if (!is_sorted_res(a, n)) return SEARCH_ERR_UNSORTED;     /* O(n) guard */
    return binary_search_iter(a, n, key, c);
}

/* Cost model (weighted comparisons):
 *   linear on unsorted data, q queries : q * n/2                      (average)
 *   sort once + binary, q queries      : W*n*log2(n) + q*log2(n)
 * where W = SORT_COST_WEIGHT is measured. Pure counting (W = 1) predicts
 * break-even at q ~ 2*log2(n) ~ 29 for n = 20000; the measured break-even is
 * ~477, i.e. W ~ 17. If data is already sorted the sorting cost is zero, so
 * binary wins once n exceeds SEARCH_SMALL_N (constant-factor crossover).    */
SearchStrategy choose_search(int n, int is_sorted, int q) {
    if (n <= SEARCH_SMALL_N) return SEARCH_LINEAR;
    if (is_sorted) return SEARCH_BINARY;
    double lg = log2((double)n);
    double lin = (double)q * n / 2.0;
    double bin = SORT_COST_WEIGHT * (double)n * lg + (double)q * lg;
    return bin < lin ? SEARCH_BINARY : SEARCH_LINEAR;
}
const char *strategy_name(SearchStrategy s) { return s == SEARCH_LINEAR ? "linear" : "binary"; }
