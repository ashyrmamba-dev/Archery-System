#ifndef BENCH_H
#define BENCH_H
void bench_sorts(void);    /* Criterion 2 : instrumented sorts, 3 distributions        */
void bench_search(void);   /* Criterion 1 : linear vs binary, break-even analysis      */
void bench_hash(void);     /* Criterion 3 : load-factor evaluation, chaining vs probing */
void bench_dcg(void);      /* Criterion 4 : D&C vs greedy vs brute force               */
#endif
