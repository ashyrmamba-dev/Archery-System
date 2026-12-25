/* bench.c - performance harness. Prints tables and writes results_*.csv */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <time.h>
#include "bench.h"
#include "engine.h"
#include "hash.h"
#include "dcg.h"

static volatile long sink;
static double now_ms(void) { return 1000.0 * (double)clock() / CLOCKS_PER_SEC; }
static void *xmalloc(size_t n) { void *p = malloc(n ? n : 1); if (!p) { perror("malloc"); exit(1); } return p; }

/* ====================== SORTING ====================== */
#define NS 5
static const int    SZ[NS] = {1000, 2000, 4000, 8000, 16000};
static const char  *DN[3]  = {"random", "sorted", "reverse"};
static long   Rc[SORT_COUNT][3][NS], Rm[SORT_COUNT][3][NS];
static double Rt[SORT_COUNT][3][NS];

void bench_sorts(void) {
    const int REPS = 3;
    FILE *csv = fopen("results_sort.csv", "w");
    if (csv) fprintf(csv, "algo,dist,n,comparisons,moves,ms\n");
    for (int d = 0; d < 3; d++)
        for (int s = 0; s < NS; s++) {
            int n = SZ[s];
            Reservation *base = xmalloc(sizeof(Reservation) * n), *w = xmalloc(sizeof(Reservation) * n);
            gen_res(base, n, (DataDist)d, 12345);
            for (int a = 0; a < SORT_COUNT; a++) {
                double tot = 0; CmpCtx c = {0};
                for (int r = 0; r < REPS; r++) {
                    memcpy(w, base, sizeof(Reservation) * n);
                    sort_res(w, n, (SortAlgo)a, &c);
                    tot += c.ms;
                    if (!is_sorted_res(w, n)) printf("ERROR: %s failed to sort!\n", sort_name((SortAlgo)a));
                }
                Rc[a][d][s] = c.cmp; Rm[a][d][s] = c.swp; Rt[a][d][s] = tot / REPS;
                if (csv) fprintf(csv, "%s,%s,%d,%ld,%ld,%.4f\n", sort_name((SortAlgo)a), DN[d], n, c.cmp, c.swp, tot / REPS);
            }
            free(base); free(w);
        }
    if (csv) fclose(csv);

    for (int d = 0; d < 3; d++) {
        printf("\n[SORT] input = %s   (time in ms, avg of %d runs)\n", DN[d], REPS);
        printf("%-12s", "algorithm");
        for (int s = 0; s < NS; s++) printf("%9d", SZ[s]);
        printf("   | cmp@16000   moves@16000\n");
        for (int a = 0; a < SORT_COUNT; a++) {
            printf("%-12s", sort_name((SortAlgo)a));
            for (int s = 0; s < NS; s++) printf("%9.3f", Rt[a][d][s]);
            printf("   | %-11ld %ld\n", Rc[a][d][NS - 1], Rm[a][d][NS - 1]);
        }
    }
    printf("\n[SORT] doubling test: comparisons(16000)/comparisons(8000)\n");
    printf("       theory: n^2 -> 4.00 | n log n -> %.2f | n -> 2.00\n", 2.0 * log2(16000) / log2(8000));
    printf("%-12s%10s%10s%10s\n", "algorithm", "random", "sorted", "reverse");
    for (int a = 0; a < SORT_COUNT; a++) {
        printf("%-12s", sort_name((SortAlgo)a));
        for (int d = 0; d < 3; d++) printf("%10.2f", (double)Rc[a][d][NS - 1] / (double)Rc[a][d][NS - 2]);
        printf("\n");
    }
    printf("(results_sort.csv written)\n");
}

/* ====================== SEARCHING ====================== */
typedef int (*SearchFn)(const Reservation *, int, int, CmpCtx *);

static double time_search(SearchFn f, const Reservation *a, const int *keys, int n, long Q) {
    double t = now_ms();
    for (long j = 0; j < Q; j++) sink += f(a, n, keys[(j * 7919L) % n], NULL);
    return (now_ms() - t) * 1e6 / (double)Q;                 /* ns per query */
}
static double avg_cmp(SearchFn f, const Reservation *a, const int *keys, int n, long Q) {
    CmpCtx c = {0};
    for (long j = 0; j < Q; j++) sink += f(a, n, keys[(j * 7919L) % n], &c);
    return (double)c.cmp / (double)Q;
}

void bench_search(void) {
    static const int NN[] = {4, 8, 16, 32, 64, 128, 1000, 10000, 100000};
    const int K = (int)(sizeof NN / sizeof NN[0]);
    FILE *csv = fopen("results_search.csv", "w");
    if (csv) fprintf(csv, "n,cmp_linear,cmp_binary,ns_linear,ns_binary_iter,ns_binary_rec\n");
    printf("\n[SEARCH] successful lookups by slot key on sorted schedule (avg over queries)\n");
    printf("%8s | %10s %10s | %10s %10s %10s | %s\n", "n", "cmp lin", "cmp bin", "ns lin", "ns bin-it", "ns bin-rec", "faster");
    int cross = -1; int bin_wins_from[16]; (void)bin_wins_from;
    int last_lin_win = 0;
    for (int i = 0; i < K; i++) {
        int n = NN[i];
        Reservation *a = xmalloc(sizeof(Reservation) * n);
        gen_res(a, n, DIST_SORTED, 1);
        int *keys = xmalloc(sizeof(int) * n);
        for (int r = 0; r < n; r++) keys[r] = when_of_rank(r);
        long Q = 40000000L / n; if (Q > 400000) Q = 400000; if (Q < 200) Q = 200;
        double cl = avg_cmp(linear_search, a, keys, n, Q > 5000 ? 5000 : Q);
        double cb = avg_cmp(binary_search_iter, a, keys, n, Q > 5000 ? 5000 : Q);
        double tl = time_search(linear_search, a, keys, n, Q);
        double ti = time_search(binary_search_iter, a, keys, n, Q);
        double tr = time_search(binary_search_rec, a, keys, n, Q);
        int binwins = ti < tl;
        if (!binwins) last_lin_win = i;
        printf("%8d | %10.1f %10.1f | %10.1f %10.1f %10.1f | %s\n", n, cl, cb, tl, ti, tr, binwins ? "binary" : "linear");
        if (csv) fprintf(csv, "%d,%.2f,%.2f,%.2f,%.2f,%.2f\n", n, cl, cb, tl, ti, tr);
        free(a); free(keys);
    }
    if (csv) fclose(csv);
    cross = (last_lin_win + 1 < K) ? NN[last_lin_win + 1] : -1;
    printf("=> measured crossover: binary is faster from n = %d upward (SEARCH_SMALL_N = %d)\n", cross, SEARCH_SMALL_N);

    /* Unsorted data: is it worth sorting first? */
    int n = 20000;
    Reservation *a = xmalloc(sizeof(Reservation) * n), *w = xmalloc(sizeof(Reservation) * n);
    gen_res(a, n, DIST_RANDOM, 99);
    int *keys = xmalloc(sizeof(int) * n);
    for (int r = 0; r < n; r++) keys[r] = when_of_rank(r);
    double t = now_ms();
    for (int j = 0; j < 500; j++) sink += linear_search(a, n, keys[(j * 7919L) % n], NULL);
    double ns_lin = (now_ms() - t) * 1e6 / 500.0;
    double ms_sort = 0;
    for (int r = 0; r < 5; r++) { memcpy(w, a, sizeof(Reservation) * n); CmpCtx c; sort_res(w, n, SORT_MERGE_REC, &c); ms_sort += c.ms; }
    ms_sort /= 5;
    double ns_bin = time_search(binary_search_iter, w, keys, n, 200000);
    printf("\n[SEARCH] unsorted data, n=%d: linear query = %.0f ns, merge sort = %.3f ms, binary query = %.0f ns\n", n, ns_lin, ms_sort, ns_bin);
    printf("%8s | %14s %18s | %s\n", "queries", "linear total ms", "sort+binary total ms", "cheaper");
    static const int QS[] = {1, 5, 10, 25, 50, 100, 500, 1000};
    for (int i = 0; i < 8; i++) {
        double tl = QS[i] * ns_lin / 1e6, tb = ms_sort + QS[i] * ns_bin / 1e6;
        printf("%8d | %14.3f %18.3f | %s\n", QS[i], tl, tb, tb < tl ? "sort + binary" : "linear");
    }
    double q_emp = ms_sort * 1e6 / (ns_lin - ns_bin);
    double lg = log2((double)n), q_th = n * lg / (n / 2.0 - lg);
    int q_dec = 1; while (choose_search(n, 0, q_dec) != SEARCH_BINARY) q_dec++;
    printf("=> break-even queries: measured %.1f | pure comparison-count theory (W=1) %.1f | choose_search() with W=%.0f switches at q = %d\n", q_emp, q_th, SORT_COST_WEIGHT, q_dec);
    free(a); free(w); free(keys);
}

/* ====================== HASHING ====================== */
static int mkkey(long i) { return (int)(((unsigned)i * 2654435761u) & 0x7fffffffu); }  /* injective */

void bench_hash(void) {
    const size_t M = 10007;                   /* prime table size */
    static const double AL[] = {0.25, 0.50, 0.75, 0.90};
    FILE *csv = fopen("results_hash.csv", "w");
    if (csv) fprintf(csv, "alpha,method,insert_probes,succ_probes,succ_theory,unsucc_probes,unsucc_theory,ms\n");
    printf("\n[HASH] table size M=%zu; probes = nodes/slots examined per operation\n", M);
    printf("%5s %-9s | %8s | %8s %8s | %8s %8s | %8s\n", "alpha", "method", "insert", "succ", "(theory)", "unsucc", "(theory)", "ms");
    for (int ai = 0; ai < 4; ai++) {
        long n = (long)(AL[ai] * (double)M);
        double a = AL[ai];
        for (int method = 0; method < 2; method++) {
            HashChain *hc = method == 0 ? hc_create(M) : NULL;
            HashOpen  *ho = method == 1 ? ho_create(M) : NULL;
            HashStats si = {0}, ss = {0}, su = {0};
            Reservation b; memset(&b, 0, sizeof b);
            double t0 = now_ms();
            for (long i = 1; i <= n; i++) { b.ref = mkkey(i); if (method == 0) hc_insert(hc, &b, &si); else ho_insert(ho, &b, &si); }
            for (long i = 1; i <= n; i++) sink += (method == 0 ? hc_find(hc, mkkey(i), &ss) : ho_find(ho, mkkey(i), &ss)) != NULL;
            for (long i = n + 1; i <= 2 * n; i++) sink += (method == 0 ? hc_find(hc, mkkey(i), &su) : ho_find(ho, mkkey(i), &su)) != NULL;
            double ms = now_ms() - t0;
            double st = method == 0 ? 1 + a / 2 : 0.5 * (1 + 1 / (1 - a));
            double ut = method == 0 ? a : 0.5 * (1 + 1 / ((1 - a) * (1 - a)));
            double pi = (double)si.probes / si.ops, ps = (double)ss.probes / ss.ops, pu = (double)su.probes / su.ops;
            printf("%5.2f %-9s | %8.2f | %8.2f %8.2f | %8.2f %8.2f | %8.3f\n", a, method == 0 ? "chaining" : "probing", pi, ps, st, pu, ut, ms);
            if (csv) fprintf(csv, "%.2f,%s,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f\n", a, method == 0 ? "chaining" : "probing", pi, ps, st, pu, ut, ms);
            hc_destroy(hc); ho_destroy(ho);
        }
    }
    if (csv) fclose(csv);

    /* Tombstone effect: fill to 0.75, delete every even key, probe for absent keys. */
    HashOpen *ho = ho_create(M);
    long n = (long)(0.75 * (double)M);
    Reservation b; memset(&b, 0, sizeof b);
    for (long i = 1; i <= n; i++) { b.ref = mkkey(i); ho_insert(ho, &b, NULL); }
    for (long i = 2; i <= n; i += 2) ho_delete(ho, mkkey(i), NULL);
    HashStats su = {0}, ss = {0};
    for (long i = n + 1; i <= 2 * n; i++) sink += ho_find(ho, mkkey(i), &su) != NULL;
    long found = 0;
    for (long i = 1; i <= n; i += 2) found += ho_find(ho, mkkey(i), &ss) != NULL;
    double live = ho_load(ho), occupied = live + (double)ho_tombstones(ho) / (double)M;
    printf("\n[HASH] tombstone effect (probing, 50%% of keys deleted from alpha=0.75):\n");
    printf("  live load %.3f, live+tombstone load %.3f, survivors still found: %ld/%ld\n", live, occupied, found, (n + 1) / 2);
    printf("  unsuccessful probes measured %.2f | theory at live load %.2f | theory at occupied load %.2f\n",
           (double)su.probes / su.ops, 0.5 * (1 + 1 / ((1 - live) * (1 - live))), 0.5 * (1 + 1 / ((1 - occupied) * (1 - occupied))));
    ho_destroy(ho);
    printf("(results_hash.csv written)\n");
}

/* ====================== DIVIDE & CONQUER vs GREEDY ====================== */
void bench_dcg(void) {
    static const int NN[] = {1000, 10000, 100000, 1000000};
    FILE *csv = fopen("results_dcg.csv", "w");
    if (csv) fprintf(csv, "n,ops_dc,ops_greedy,ops_brute,ms_dc,ms_greedy,ms_brute\n");
    printf("\n[D&C vs GREEDY] max-sum contiguous run (peak-demand stretch); values in [-10,10]\n");
    printf("%8s | %12s %12s %14s | %9s %9s %9s | %s\n", "n", "ops D&C", "ops greedy", "ops brute", "ms D&C", "ms greedy", "ms brute", "same optimum?");
    for (int k = 0; k < 4; k++) {
        int n = NN[k];
        int *a = xmalloc(sizeof(int) * n);
        unsigned st = 2024;
        for (int i = 0; i < n; i++) a[i] = (int)(rng_next(&st) % 21) - 10;
        int reps = (int)(4000000L / n); if (reps < 1) reps = 1;
        long od = 0, og = 0, ob = 0; Span sd, sg, sb = {0, 0, 0};
        double t = now_ms(); for (int r = 0; r < reps; r++) { od = 0; sd = max_sub_dc(a, 0, n - 1, &od); } double td = (now_ms() - t) / reps;
        t = now_ms();        for (int r = 0; r < reps; r++) { og = 0; sg = max_sub_greedy(a, n, &og); }    double tg = (now_ms() - t) / reps;
        double tb = -1;
        if (n <= 100000) { t = now_ms(); sb = max_sub_brute(a, n, &ob); tb = now_ms() - t; }
        int same = sd.sum == sg.sum && (tb < 0 || sb.sum == sd.sum);
        if (tb >= 0) printf("%8d | %12ld %12ld %14ld | %9.4f %9.4f %9.3f | %s (sum=%ld)\n", n, od, og, ob, td, tg, tb, same ? "yes" : "NO", sd.sum);
        else         printf("%8d | %12ld %12ld %14s | %9.4f %9.4f %9s | %s (sum=%ld)\n", n, od, og, "(skipped)", td, tg, "-", same ? "yes" : "NO", sd.sum);
        if (csv) fprintf(csv, "%d,%ld,%ld,%ld,%.5f,%.5f,%.4f\n", n, od, og, ob, td, tg, tb);
        free(a);
    }
    if (csv) fclose(csv);
    printf("(results_dcg.csv written)\n");
}
