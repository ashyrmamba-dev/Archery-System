#ifndef SEARCH_H
#define SEARCH_H
#include "record.h"

#define SEARCH_ERR_UNSORTED (-2)
/* Below this size linear search wins on real hardware (see bench_search). */
#define SEARCH_SMALL_N 16
/* Empirically calibrated (bench_search): one comparison inside a sort costs about
 * this many times a comparison inside a linear scan (record copying, branch
 * misprediction). Re-run `./ite14 search` on a new machine and adjust.      */
#define SORT_COST_WEIGHT 17.0

typedef enum { SEARCH_LINEAR, SEARCH_BINARY } SearchStrategy;

/* key = the `when` value. All return index of FIRST occurrence of key, or -1 if absent. */
int linear_search(const Reservation *a, int n, int key, CmpCtx *c);          /* O(n)     */
int binary_search_iter(const Reservation *a, int n, int key, CmpCtx *c);     /* O(log n) */
int binary_search_rec (const Reservation *a, int n, int key, CmpCtx *c);     /* O(log n) */
/* Index of the first element with when >= key (n if none). Used for range queries
 * such as "every reservation in slot X" or "in this week".                   */
int lower_bound_when(const Reservation *a, int n, int key, CmpCtx *c);
/* Guarded binary search: returns SEARCH_ERR_UNSORTED if array is not sorted. */
int binary_search_safe(const Reservation *a, int n, int key, CmpCtx *c);

/* Decision framework: given size, sortedness and the number of queries
 * expected, pick the cheaper strategy.                                    */
SearchStrategy choose_search(int n, int is_sorted, int expected_queries);
const char *strategy_name(SearchStrategy s);
#endif
