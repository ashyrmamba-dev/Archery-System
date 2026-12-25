#include <limits.h>
#include "dcg.h"

Span max_sub_dc(const int *a, int lo, int hi, long *ops) {
    if (lo == hi) { if (ops) (*ops)++; Span r = { a[lo], lo, lo }; return r; }
    int mid = lo + (hi - lo) / 2;
    Span L = max_sub_dc(a, lo, mid, ops);
    Span R = max_sub_dc(a, mid + 1, hi, ops);
    long s = 0, bl = LONG_MIN, br = LONG_MIN; int il = mid, ir = mid + 1;
    for (int i = mid; i >= lo; i--)      { s += a[i]; if (ops) (*ops)++; if (s > bl) { bl = s; il = i; } }
    s = 0;
    for (int j = mid + 1; j <= hi; j++)  { s += a[j]; if (ops) (*ops)++; if (s > br) { br = s; ir = j; } }
    Span C = { bl + br, il, ir };
    Span best = L;
    if (R.sum > best.sum) best = R;
    if (C.sum > best.sum) best = C;
    return best;
}

Span max_sub_greedy(const int *a, int n, long *ops) {
    Span best = { a[0], 0, 0 };
    long cur = a[0]; int start = 0;
    for (int i = 1; i < n; i++) {
        if (ops) (*ops)++;
        if (cur < 0) { cur = a[i]; start = i; }      /* greedy choice: discard a losing prefix */
        else cur += a[i];
        if (cur > best.sum) { best.sum = cur; best.lo = start; best.hi = i; }
    }
    return best;
}

Span max_sub_brute(const int *a, int n, long *ops) {
    Span best = { a[0], 0, 0 };
    for (int i = 0; i < n; i++) {
        long s = 0;
        for (int j = i; j < n; j++) {
            s += a[j]; if (ops) (*ops)++;
            if (s > best.sum) { best.sum = s; best.lo = i; best.hi = j; }
        }
    }
    return best;
}
