/* main.c - driver: self-tests, club demo, then benchmarks.
 * Usage: ./ite14 [test|demo|search|sort|hash|dcg|all]                    */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "engine.h"
#include "hash.h"
#include "dcg.h"
#include "bench.h"

static int g_pass = 0, g_fail = 0;
#define CHECK(cond, msg) do { if (cond) g_pass++; else { g_fail++; printf("  FAIL: %s (line %d)\n", msg, __LINE__); } } while (0)

static Reservation mk(int when, int ref) { Reservation r; memset(&r, 0, sizeof r); r.when = when; r.ref = ref; return r; }

/* ------------------------------------------------------------------ */
static void test_search(void) {
    Reservation e[1] = {{0}}; Reservation one[1] = { mk(50, 1) };
    Reservation dup[5] = { mk(10, 1), mk(20, 2), mk(20, 3), mk(20, 4), mk(30, 5) };
    Reservation uns[4] = { mk(30, 1), mk(10, 2), mk(20, 3), mk(0, 4) };
    CHECK(linear_search(e, 0, 1, NULL) == -1 && binary_search_iter(e, 0, 1, NULL) == -1 &&
          binary_search_rec(e, 0, 1, NULL) == -1, "empty array -> -1");
    CHECK(linear_search(one, 1, 50, NULL) == 0 && binary_search_iter(one, 1, 50, NULL) == 0 &&
          binary_search_rec(one, 1, 50, NULL) == 0, "single element found");
    CHECK(binary_search_iter(one, 1, 40, NULL) == -1 && binary_search_iter(one, 1, 60, NULL) == -1, "single element missing");
    CHECK(linear_search(dup, 5, 20, NULL) == 1 && binary_search_iter(dup, 5, 20, NULL) == 1 &&
          binary_search_rec(dup, 5, 20, NULL) == 1, "duplicate slot keys -> first occurrence");
    CHECK(binary_search_iter(dup, 5, 0, NULL) == -1 && binary_search_iter(dup, 5, 40, NULL) == -1, "missing below/above range");
    CHECK(binary_search_safe(uns, 4, 20, NULL) == SEARCH_ERR_UNSORTED, "binary on unsorted rejected");
    CHECK(binary_search_safe(dup, 5, 30, NULL) == 4, "safe binary on sorted works");
    CHECK(lower_bound_when(dup, 5, 20, NULL) == 1 && lower_bound_when(dup, 5, 25, NULL) == 4 &&
          lower_bound_when(dup, 5, 5, NULL) == 0 && lower_bound_when(dup, 5, 99, NULL) == 5 &&
          lower_bound_when(e, 0, 1, NULL) == 0, "lower_bound_when");
    CHECK(choose_search(8, 1, 1) == SEARCH_LINEAR, "decision: tiny n -> linear");
    CHECK(choose_search(1000, 1, 1) == SEARCH_BINARY, "decision: sorted large -> binary");
    CHECK(choose_search(1000, 0, 1) == SEARCH_LINEAR, "decision: unsorted, 1 query -> linear");
    CHECK(choose_search(1000, 0, 1000) == SEARCH_BINARY, "decision: unsorted, many queries -> binary");
}

static void test_sorts(void) {
    static const int ns[] = {0, 1, 2, 17, 1000};
    for (int a = 0; a < SORT_COUNT; a++)
        for (int k = 0; k < 5; k++)
            for (int d = 0; d < 4; d++) {
                int n = ns[k];
                Reservation *x = malloc(sizeof(Reservation) * (n ? n : 1));
                if (d < 3) gen_res(x, n, (DataDist)d, 7);
                else { gen_res(x, n, DIST_RANDOM, 7); for (int i = 0; i < n; i++) x[i].when %= 10; }  /* heavy duplicates */
                long before = 0; for (int i = 0; i < n; i++) before += x[i].when + x[i].ref;
                CmpCtx c; int rc = sort_res(x, n, (SortAlgo)a, &c);
                long after = 0; for (int i = 0; i < n; i++) after += x[i].when + x[i].ref;
                char msg[96]; snprintf(msg, sizeof msg, "%s n=%d dist=%d", sort_name((SortAlgo)a), n, d);
                CHECK(rc == 0 && is_sorted_res(x, n) && before == after, msg);
                free(x);
            }
}

static void test_hash(void) {
    for (int method = 0; method < 2; method++) {
        HashChain *hc = hc_create(211); HashOpen *ho = ho_create(211);
        int ok = 1;
        for (int i = 1; i <= 150; i++) { Reservation b = mk(0, i * 3); ok &= method ? ho_insert(ho, &b, NULL) == 1 : hc_insert(hc, &b, NULL) == 1; }
        CHECK(ok, "insert 150 refs");
        Reservation d = mk(0, 30);
        CHECK((method ? ho_insert(ho, &d, NULL) : hc_insert(hc, &d, NULL)) == 0, "duplicate insert rejected");
        for (int i = 1; i <= 150; i += 2) ok &= method ? ho_delete(ho, i * 3, NULL) : hc_delete(hc, i * 3, NULL);
        CHECK(ok, "delete odd-indexed refs");
        int surv = 1, gone = 1;
        for (int i = 1; i <= 150; i++) {
            int present = (method ? (const void *)ho_find(ho, i * 3, NULL) : (const void *)hc_find(hc, i * 3, NULL)) != NULL;
            if (i % 2 == 0) surv &= present; else gone &= !present;
        }
        CHECK(surv, "survivors still found after deletes (chains/probe sequences intact)");
        CHECK(gone, "deleted refs not found");
        CHECK((method ? ho_delete(ho, 9999, NULL) : hc_delete(hc, 9999, NULL)) == 0, "delete of absent ref returns 0");
        Reservation r = mk(0, 3);
        CHECK((method ? ho_insert(ho, &r, NULL) : hc_insert(hc, &r, NULL)) == 1 &&
              (method ? (const void *)ho_find(ho, 3, NULL) : (const void *)hc_find(hc, 3, NULL)) != NULL, "re-insert after delete (tombstone reuse)");
        hc_destroy(hc); ho_destroy(ho);
    }
    HashOpen *h = ho_create(7); int full = 0;
    for (int i = 1; i <= 8; i++) { Reservation b = mk(0, i); if (ho_insert(h, &b, NULL) == -1) full = 1; }
    CHECK(full && ho_size(h) == 7, "open addressing reports table full");
    ho_destroy(h);
}

static void test_dcg(void) {
    unsigned st = 5; int ok = 1;
    for (int t = 0; t < 300; t++) {
        int n = 1 + (int)(rng_next(&st) % 200), a[200];
        int neg = t % 10 == 0;
        for (int i = 0; i < n; i++) a[i] = neg ? -1 - (int)(rng_next(&st) % 10) : (int)(rng_next(&st) % 21) - 10;
        long s1 = max_sub_dc(a, 0, n - 1, NULL).sum, s2 = max_sub_greedy(a, n, NULL).sum, s3 = max_sub_brute(a, n, NULL).sum;
        if (s1 != s3 || s2 != s3) ok = 0;
    }
    CHECK(ok, "D&C == greedy == brute force on 300 random arrays");
}

/* Dates used below: 2027-01-04 is a Monday. */
static void test_club_rules(void) {
    Club *c = club_create(5);
    long now = make_now(20270103, 9, 0);                       /* Sunday 9:00 */
    int ref = 0, ref2 = 0, ref3 = 0;
    CHECK(club_open_date(c, 20270230) == -1, "invalid date rejected");
    CHECK(date_to_days(20270104) == date_to_days(20270103) + 1 && days_to_date(date_to_days(20280229)) == 20280229, "date arithmetic (incl. leap day)");
    CHECK(club_book(c, 111, "Ana", 1, 20270105, 1, now, &ref) == BOOK_ERR_DATE_CLOSED, "closed date rejected");
    for (int d = 20270104; d <= 20270110; d++) club_open_date(c, d);
    for (int d = 20270111; d <= 20270117; d++) club_open_date(c, d);
    CHECK(club_is_open(c, 20270106) && !club_is_open(c, 20270118), "open-date lookup");
    CHECK(club_book(c, 111, "Ana", 9, 20270105, 1, now, &ref) == BOOK_ERR_INPUT, "bad bow id rejected");
    CHECK(club_book(c, 111, "Ana", 1, 20270105, 5, now, &ref) == BOOK_ERR_INPUT, "bad slot rejected");
    CHECK(club_book(c, 111, "Ana", 1, 20270105, 1, now, &ref) == BOOK_OK && ref >= 10000000, "valid booking");
    CHECK(club_book(c, 222, "Ben", 1, 20270105, 1, now, NULL) == BOOK_ERR_BOW_TAKEN, "same bow, same slot -> taken");
    CHECK(club_book(c, 111, "Ana", 2, 20270105, 1, now, NULL) == BOOK_ERR_STUDENT_BUSY, "one bow per student per slot");
    CHECK(club_book(c, 222, "Ben", 2, 20270105, 1, now, NULL) == BOOK_OK, "other student, other bow, same slot OK");
    CHECK(club_book(c, 111, "Ana", 1, 20270106, 0, now, &ref2) == BOOK_OK, "second booking in week");
    CHECK(club_week_count(c, 111, 20270107) == 2, "weekly count = 2");
    CHECK(club_book(c, 111, "Ana", 1, 20270107, 0, now, NULL) == BOOK_ERR_WEEKLY_LIMIT, "3rd booking in same Mon-Sun week blocked");
    CHECK(club_book(c, 111, "Ana", 1, 20270111, 0, now, &ref3) == BOOK_OK, "next week is a fresh allowance (Sunday/Monday boundary)");
    CHECK(club_book(c, 111, "Ana", 1, 20270110, 0, now, NULL) == BOOK_ERR_WEEKLY_LIMIT, "Sunday belongs to the previous week");
    CHECK(club_book(c, 333, "Cy", 1, 20270105, 0, make_now(20270105, 10, 0), NULL) == BOOK_ERR_PAST, "slot already ended -> past");

    /* cancellation credit: >= 24h ahead restores it, later does not */
    CHECK(club_cancel(c, ref2, 0, make_now(20270105, 7, 0)) == 1, "cancel >= 24h before -> credit restored");
    CHECK(club_week_count(c, 111, 20270107) == 1, "restored credit frees the weekly allowance");
    CHECK(club_book(c, 111, "Ana", 3, 20270107, 0, now, NULL) == BOOK_OK, "can book again after credit restored");
    CHECK(club_cancel(c, ref2, 0, now) == -2, "cannot cancel twice");
    CHECK(club_cancel(c, 99999999, 0, now) == -1, "unknown ref");
    CHECK(club_cancel(c, ref, 0, make_now(20270105, 8, 0)) == 0, "cancel < 24h before -> credit NOT restored");
    CHECK(club_week_count(c, 111, 20270105) == 2, "late cancel still counts toward limit");
    CHECK(club_book(c, 444, "Di", 1, 20270105, 1, now, NULL) == BOOK_OK, "cancelled booking frees the bow for others");
    int r5 = 0;
    club_book(c, 555, "Eli", 4, 20270108, 2, now, &r5);
    CHECK(club_cancel(c, r5, 1, make_now(20270108, 12, 0)) == 1, "officer cancel always restores credit");
    club_destroy(c);
}

static void test_club_scan(void) {
    Club *c = club_create(3);
    for (int d = 20270104; d <= 20270110; d++) club_open_date(c, d);
    int ref = 0;
    club_book(c, 111, "Ana", 1, 20270105, 1, make_now(20270103, 9, 0), &ref);     /* Tue 10:00-12:00 */
    char qr[16], bad[16] = "CSU-12AB5678";
    ref_format(ref, qr, sizeof qr);
    CHECK(ref_parse(qr) == ref && ref_parse(bad) == -1 && ref_parse("XYZ-12345678") == -1 && ref_parse("CSU-123") == -1, "QR payload round trip / validation");
    CHECK(club_scan_pickup(c, 12345678, make_now(20270105, 10, 0)) == SCAN_NOT_FOUND, "unknown QR");
    CHECK(club_scan_pickup(c, ref, make_now(20270104, 10, 0)) == SCAN_WRONG_DAY, "pass only works on the booked day");
    CHECK(club_scan_return(c, ref, make_now(20270105, 10, 0)) == SCAN_BAD_STATE, "cannot return before pickup");
    CHECK(club_scan_pickup(c, ref, make_now(20270105, 10, 5)) == SCAN_OK, "pickup on the day");
    CHECK(club_scan_pickup(c, ref, make_now(20270105, 10, 6)) == SCAN_BAD_STATE, "double pickup blocked");
    Reservation r; club_get(c, ref, &r);
    CHECK(r.status == ST_PICKED_UP && club_view_status(&r, make_now(20270105, 11, 0)) == VIEW_PICKED_UP, "status Picked up");
    CHECK(club_view_status(&r, make_now(20270105, 12, 29)) == VIEW_PICKED_UP, "still fine inside grace period");
    CHECK(club_view_status(&r, make_now(20270105, 12, 31)) == VIEW_OVERDUE, "picked up + 30 min after slot -> Overdue");
    CHECK(club_scan_return(c, ref, make_now(20270105, 13, 0)) == SCAN_OK, "return scan");
    club_get(c, ref, &r);
    CHECK(club_view_status(&r, make_now(20270106, 9, 0)) == VIEW_RETURNED, "status Returned");
    /* schedule copy stays in sync with hash copy */
    Reservation at[8]; int k = club_at_slot(c, 20270105, 1, at, 8, 1, NULL, NULL);
    CHECK(k == 1 && at[0].status == ST_RETURNED, "schedule copy synced after state changes");
    int ref2 = 0; club_book(c, 222, "Ben", 2, 20270106, 0, make_now(20270103, 9, 0), &ref2);
    club_get(c, ref2, &r);
    CHECK(club_view_status(&r, make_now(20270106, 10, 31)) == VIEW_MISSED, "never picked up -> Missed");
    club_cancel(c, ref2, 0, make_now(20270103, 9, 0));
    CHECK(club_scan_pickup(c, ref2, make_now(20270106, 8, 5)) == SCAN_CANCELLED, "cancelled pass rejected");
    club_destroy(c);
}

static void test_club_queries(void) {
    Club *c = club_create(12);
    Reservation *hist = malloc(sizeof(Reservation) * 500);
    gen_res(hist, 500, DIST_RANDOM, 21);                     /* unsorted bulk import */
    CHECK(club_import(c, hist, 500) == 500 && !club_is_sorted(c), "bulk import of unsorted history");
    CHECK(club_import(c, hist, 10) == 0, "duplicate refs not re-imported");
    Reservation at[16]; SearchStrategy u; CmpCtx cx;
    int w = when_of_rank(123);
    int k = club_at_slot(c, w / 10, w % 10, at, 16, 1, &cx, &u);
    CHECK(k == 1 && at[0].when == w && u == SEARCH_LINEAR && !club_is_sorted(c), "1 query on unsorted data -> linear scan, no sort");
    k = club_at_slot(c, w / 10, w % 10, at, 16, 5000, &cx, &u);
    CHECK(k == 1 && u == SEARCH_BINARY && club_is_sorted(c), "many queries -> catalog sorts itself, then binary");
    CHECK(cx.cmp <= 12, "binary slot lookup uses ~log2(n) comparisons");
    CHECK(club_at_slot(c, 20301231, 0, at, 16, 1, NULL, NULL) == 0, "empty slot -> 0 results");
    int ref = at[0].ref ? 0 : 0; (void)ref;
    Reservation got; CHECK(club_get(c, hist[7].ref, &got) && got.when == hist[7].when, "O(1) hash lookup after import");
    CHECK(club_book(c, 99, "Zed", 12, 20270901, 0, 0, NULL) == BOOK_ERR_DATE_CLOSED, "booking after import still validates");
    int dem[14];
    club_demand_series(c, 20270104, 14, dem);
    int tot = 0; for (int i = 0; i < 14; i++) tot += dem[i];
    CHECK(tot == 14 * SLOTS_PER_DAY, "demand series counts 5 bookings/day in the generated history");
    free(hist); club_destroy(c);
}

static void run_tests(void) {
    printf("== SELF-TESTS ==\n");
    test_search(); test_sorts(); test_hash(); test_dcg();
    test_club_rules(); test_club_scan(); test_club_queries();
    printf("%d passed, %d failed\n", g_pass, g_fail);
}

/* ------------------------------------------------------------------ */
static void show(const char *who, BookResult r, int ref) {
    char q[16] = "";
    if (r == BOOK_OK) ref_format(ref, q, sizeof q);
    printf("  %-38s -> %s %s\n", who, book_result_text(r), q);
}
/* evaluate the booking FIRST, then read the reference it produced */
static void try_book(Club *c, const char *who, int student, const char *nm, int bow, int date, int slot, long now, int *refvar) {
    int tmp = 0;
    BookResult br = club_book(c, student, nm, bow, date, slot, now, &tmp);
    if (refvar && br == BOOK_OK) *refvar = tmp;
    show(who, br, tmp);
}
#define TRY(who, student, nm, bow, date, slot, now, refvar) try_book(c, who, student, nm, bow, date, slot, now, refvar)
static void run_demo(void) {
    printf("\n== ARCHERY CLUB DEMO ==\n");
    Club *c = club_create(8);
    for (int d = 20270104; d <= 20270117; d++) club_open_date(c, d);
    long sun = make_now(20270103, 9, 0);
    int rA = 0, rB = 0;
    printf("Officer opened Jan 4-17, 2027. Bookings made Sunday Jan 3, 9:00 AM:\n");
    TRY("Ana books bow 1, Tue Jan 5, 10-12", 111, "Ana", 1, 20270105, 1, sun, &rA);
    TRY("Ben books bow 1, same slot", 222, "Ben", 1, 20270105, 1, sun, (int *)NULL);
    TRY("Ana books bow 2, same slot", 111, "Ana", 2, 20270105, 1, sun, (int *)NULL);
    TRY("Ben books bow 2, same slot", 222, "Ben", 2, 20270105, 1, sun, &rB);
    TRY("Ana books bow 1, Wed Jan 6, 8-10", 111, "Ana", 1, 20270106, 0, sun, &rA);
    TRY("Ana books bow 1, Thu Jan 7 (3rd/week)", 111, "Ana", 1, 20270107, 0, sun, (int *)NULL);
    int rc = club_cancel(c, rA, 0, sun);
    printf("  Ana cancels Wed booking 3 days ahead -> credit %s\n", rc == 1 ? "restored" : "NOT restored");
    TRY("Ana books bow 1, Thu Jan 7 (retry)", 111, "Ana", 1, 20270107, 0, sun, &rA);

    long tue = make_now(20270105, 10, 5);
    char qr[16]; ref_format(rB, qr, sizeof qr);
    printf("Tuesday 10:05 - officer scans Ben's pass %s:\n", qr);
    printf("  scan pickup -> %s;  ", club_scan_pickup(c, ref_parse(qr), tue) == SCAN_OK ? "Picked up" : "refused");
    printf("scan Ana's Thursday pass today -> %s\n", club_scan_pickup(c, rA, tue) == SCAN_WRONG_DAY ? "refused (not the booked day)" : "??");
    Reservation r; club_get(c, rB, &r);
    printf("  12:45 PM, bow not yet returned -> %s\n", view_name(club_view_status(&r, make_now(20270105, 12, 45))));
    club_scan_return(c, rB, make_now(20270105, 12, 50)); club_get(c, rB, &r);
    printf("  after return scan            -> %s\n", view_name(club_view_status(&r, make_now(20270105, 13, 0))));

    Reservation at[8]; SearchStrategy u; CmpCtx cx;
    int k = club_at_slot(c, 20270105, 1, at, 8, 1, &cx, &u);
    printf("Who holds a bow Tue 10-12? %d reservation(s) via %s search (%ld comparisons)\n", k, strategy_name(u), cx.cmp);
    club_destroy(c);

    /* peak-demand stretch from a generated season */
    Club *s = club_create(12);
    Reservation *hist = malloc(sizeof(Reservation) * 400);
    gen_res(hist, 400, DIST_RANDOM, 5);
    unsigned st = 77;
    for (int i = 0; i < 400; i++) if (rng_next(&st) % 3 == 0) hist[i].status = ST_CANCELLED;   /* ~1/3 cancelled */
    club_import(s, hist, 400);
    int dem[80]; club_demand_series(s, 20270104, 80, dem);
    int tot = 0; for (int i = 0; i < 80; i++) tot += dem[i];
    int avg = tot / 80, dev[80];
    for (int i = 0; i < 80; i++) dev[i] = dem[i] - avg;
    long o1 = 0, o2 = 0;
    Span a = max_sub_dc(dev, 0, 79, &o1), b = max_sub_greedy(dev, 80, &o2);
    printf("Peak-demand stretch over 80 days: days %d-%d (above-average total %ld). D&C=%ld ops, greedy=%ld ops, agree: %s\n",
           a.lo, a.hi, a.sum, o1, o2, a.sum == b.sum ? "yes" : "NO");
    free(hist); club_destroy(s);
}

int main(int argc, char **argv) {
    const char *mode = argc > 1 ? argv[1] : "all";
    int all = !strcmp(mode, "all");
    if (all || !strcmp(mode, "test"))   run_tests();
    if (all || !strcmp(mode, "demo"))   run_demo();
    if (all || !strcmp(mode, "search")) bench_search();
    if (all || !strcmp(mode, "sort"))   bench_sorts();
    if (all || !strcmp(mode, "hash"))   bench_hash();
    if (all || !strcmp(mode, "dcg"))    bench_dcg();
    if (!all && strcmp(mode, "test") && strcmp(mode, "demo") && strcmp(mode, "search") &&
        strcmp(mode, "sort") && strcmp(mode, "hash") && strcmp(mode, "dcg")) {
        printf("usage: %s [test|demo|search|sort|hash|dcg|all]\n", argv[0]); return 1;
    }
    return g_fail ? 1 : 0;
}
