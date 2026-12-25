#ifndef DCG_H
#define DCG_H
/* Constrained subproblem (library domain):
 *   a[i] = net books lent out on day i (checkouts - returns, may be negative).
 *   Find the contiguous run of days with the largest total net lending
 *   ("busiest stretch").  Solved three ways:
 *     - Divide & Conquer : T(n) = 2T(n/2) + Theta(n) = Theta(n log n)
 *     - Greedy (Kadane)  : drop the running prefix when it turns negative, Theta(n)
 *     - Brute force      : Theta(n^2), used as the correctness oracle           */
typedef struct { long sum; int lo, hi; } Span;
Span max_sub_dc    (const int *a, int lo, int hi, long *ops);   /* inclusive [lo,hi] */
Span max_sub_greedy(const int *a, int n, long *ops);
Span max_sub_brute (const int *a, int n, long *ops);
#endif
