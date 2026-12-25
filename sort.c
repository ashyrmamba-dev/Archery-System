/* sort.c - Insertion, Merge (recursive + iterative), Heap, Quick sort.
 * Every algorithm is instrumented through CmpCtx.                        */
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "sort.h"

const char *sort_name(SortAlgo a) {
    static const char *n[] = {"insertion", "merge-rec", "merge-iter",
                              "heap", "quick-med3", "quick-naive"};
    return n[a];
}

int is_sorted_res(const Reservation *a, int n) {
    for (int i = 1; i < n; i++) if (a[i - 1].when > a[i].when) return 0;
    return 1;
}

/* ---------- Insertion sort: O(n^2) worst/avg, O(n) best ---------- */
static void insertion(Reservation *a, int n, CmpCtx *c) {
    for (int i = 1; i < n; i++) {
        Reservation key = a[i];
        int j = i - 1;
        while (j >= 0 && res_cmp(&a[j], &key, c) > 0) { a[j + 1] = a[j]; c->swp++; j--; }
        a[j + 1] = key; c->swp++;
    }
}

/* ---------- Merge sort: Theta(n log n) all cases, O(n) extra space ---------- */
static void merge(Reservation *a, Reservation *t, int lo, int mid, int hi, CmpCtx *c) { /* [lo,mid) [mid,hi) */
    int i = lo, j = mid, k = lo;
    while (i < mid && j < hi) {
        if (res_cmp(&a[j], &a[i], c) < 0) t[k++] = a[j++]; else t[k++] = a[i++];
        c->swp++;
    }
    while (i < mid) { t[k++] = a[i++]; c->swp++; }
    while (j < hi)  { t[k++] = a[j++]; c->swp++; }
    memcpy(a + lo, t + lo, sizeof(Reservation) * (size_t)(hi - lo));   /* copy-back not counted */
}
static void msort_rec(Reservation *a, Reservation *t, int lo, int hi, CmpCtx *c) {
    if (hi - lo < 2) return;
    int mid = lo + (hi - lo) / 2;
    msort_rec(a, t, lo, mid, c);
    msort_rec(a, t, mid, hi, c);
    merge(a, t, lo, mid, hi, c);
}
static void msort_iter(Reservation *a, Reservation *t, int n, CmpCtx *c) {   /* bottom-up */
    for (int w = 1; w < n; w *= 2)
        for (int lo = 0; lo < n; lo += 2 * w) {
            int mid = lo + w < n ? lo + w : n;
            int hi  = lo + 2 * w < n ? lo + 2 * w : n;
            if (mid < hi) merge(a, t, lo, mid, hi, c);
        }
}

/* ---------- Heap sort: Theta(n log n) all cases, in place ---------- */
static void sift(Reservation *a, int i, int n, CmpCtx *c) {
    for (;;) {
        int l = 2 * i + 1, r = l + 1, m = i;
        if (l < n && res_cmp(&a[l], &a[m], c) > 0) m = l;
        if (r < n && res_cmp(&a[r], &a[m], c) > 0) m = r;
        if (m == i) return;
        res_swap(&a[i], &a[m], c);
        i = m;
    }
}
static void heapsort_res(Reservation *a, int n, CmpCtx *c) {
    for (int i = n / 2 - 1; i >= 0; i--) sift(a, i, n, c);
    for (int end = n - 1; end > 0; end--) { res_swap(&a[0], &a[end], c); sift(a, 0, end, c); }
}

/* ---------- Quick sort: O(n log n) avg, O(n^2) worst ----------
 * med3 = 1 : median-of-three pivot (robust on sorted/reverse input)
 * med3 = 0 : naive last-element pivot (shows the O(n^2) worst case)
 * Recurse on the smaller side, loop on the larger: stack depth O(log n). */
static int partition(Reservation *a, int lo, int hi, CmpCtx *c) {      /* pivot = a[hi] */
    int i = lo;
    for (int j = lo; j < hi; j++)
        if (res_cmp(&a[j], &a[hi], c) < 0) { if (i != j) res_swap(&a[i], &a[j], c); i++; }
    res_swap(&a[i], &a[hi], c);
    return i;
}
static void quick(Reservation *a, int lo, int hi, CmpCtx *c, int med3) {
    while (lo < hi) {
        if (med3) {
            int mid = lo + (hi - lo) / 2;
            if (res_cmp(&a[mid], &a[lo], c) < 0) res_swap(&a[mid], &a[lo], c);
            if (res_cmp(&a[hi],  &a[lo], c) < 0) res_swap(&a[hi],  &a[lo], c);
            if (res_cmp(&a[mid], &a[hi], c) < 0) res_swap(&a[mid], &a[hi], c); /* median -> a[hi] */
        }
        int p = partition(a, lo, hi, c);
        if (p - lo < hi - p) { quick(a, lo, p - 1, c, med3); lo = p + 1; }
        else                 { quick(a, p + 1, hi, c, med3); hi = p - 1; }
    }
}

int sort_res(Reservation *a, int n, SortAlgo algo, CmpCtx *ctx) {
    CmpCtx local; if (!ctx) ctx = &local;
    ctx_reset(ctx);
    int rc = 0;
    clock_t t0 = clock();
    if (n > 1) {
        Reservation *tmp = NULL;
        if (algo == SORT_MERGE_REC || algo == SORT_MERGE_ITER) {
            tmp = malloc(sizeof(Reservation) * (size_t)n);
            if (!tmp) return -1;
        }
        switch (algo) {
            case SORT_INSERTION:   insertion(a, n, ctx); break;
            case SORT_MERGE_REC:   msort_rec(a, tmp, 0, n, ctx); break;
            case SORT_MERGE_ITER:  msort_iter(a, tmp, n, ctx); break;
            case SORT_HEAP:        heapsort_res(a, n, ctx); break;
            case SORT_QUICK:       quick(a, 0, n - 1, ctx, 1); break;
            case SORT_QUICK_NAIVE: quick(a, 0, n - 1, ctx, 0); break;
            default: rc = -1;
        }
        free(tmp);
    }
    ctx->ms = 1000.0 * (double)(clock() - t0) / CLOCKS_PER_SEC;
    return rc;
}
