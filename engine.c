#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "engine.h"
#include "hash.h"

/* ============================ dates & time ============================ */
int date_to_days(int ymd) {                        /* civil date -> days since 1970-01-01 */
    int y = ymd / 10000, m = (ymd / 100) % 100, d = ymd % 100;
    y -= m <= 2;
    int era = (y >= 0 ? y : y - 399) / 400;
    unsigned yoe = (unsigned)(y - era * 400);
    unsigned doy = (unsigned)((153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1);
    unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + (int)doe - 719468;
}
int days_to_date(int z) {
    z += 719468;
    int era = (z >= 0 ? z : z - 146096) / 146097;
    unsigned doe = (unsigned)(z - era * 146097);
    unsigned yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    int y = (int)yoe + era * 400;
    unsigned doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    unsigned mp = (5 * doy + 2) / 153;
    unsigned d = doy - (153 * mp + 2) / 5 + 1;
    unsigned m = mp < 10 ? mp + 3 : mp - 9;
    y += (m <= 2);
    return y * 10000 + (int)m * 100 + (int)d;
}
long make_now(int ymd, int h, int mi) { return (long)date_to_days(ymd) * 1440L + h * 60 + mi; }
static int  valid_date(int ymd) { return ymd >= 19700101 && days_to_date(date_to_days(ymd)) == ymd; }
static long slot_start(int date, int slot) { return make_now(date, 8 + 2 * slot, 0); }
static long slot_end(int date, int slot)   { return slot_start(date, slot) + 120; }

/* ---- QR payload ---- */
int ref_parse(const char *s) {
    int v = 0;
    if (!s || strncmp(s, "CSU-", 4) != 0) return -1;
    s += 4;
    for (int i = 0; i < 8; i++) { if (s[i] < '0' || s[i] > '9') return -1; v = v * 10 + (s[i] - '0'); }
    return s[8] == '\0' ? v : -1;
}
void ref_format(int ref, char *buf, int n) { snprintf(buf, (size_t)n, "CSU-%08d", ref); }

const char *view_name(ViewStatus v) {
    static const char *t[] = {"Reserved", "Picked up", "Returned", "Overdue", "Missed", "Cancelled"};
    return t[v];
}
const char *book_result_text(BookResult r) {
    static const char *t[] = {"booked", "invalid input", "date is not open for booking", "that slot has already passed",
                              "this bow is already taken for that slot", "you already hold a bow in that slot",
                              "weekly limit reached", "out of memory"};
    return t[r];
}

/* ============================ the Club ============================ */
struct Club {
    int nbows;
    Reservation *s;            /* schedule: kept sorted by `when` (insertion keeps order)  */
    int n, cap, sorted;
    HashChain *byref;          /* QR reference -> reservation, O(1) scan lookup            */
    int *open; int nopen, opencap;   /* sorted list of open dates                          */
    unsigned rng;
};

Club *club_create(int nbows) {
    Club *c = calloc(1, sizeof *c);
    if (!c) return NULL;
    c->nbows = nbows; c->cap = 64; c->sorted = 1; c->rng = 20270101u;
    c->s = malloc(sizeof(Reservation) * (size_t)c->cap);
    c->byref = hc_create(4099);
    if (!c->s || !c->byref) { club_destroy(c); return NULL; }
    return c;
}
void club_destroy(Club *c) {
    if (!c) return;
    hc_destroy(c->byref); free(c->s); free(c->open); free(c);
}
int club_size(const Club *c) { return c->n; }
int club_is_sorted(const Club *c) { return c->sorted; }

/* ---------------- open dates (sorted int array + binary search) ---------------- */
static int date_pos(const Club *c, int d) {            /* lower bound */
    int lo = 0, hi = c->nopen;
    while (lo < hi) { int mid = lo + (hi - lo) / 2; if (c->open[mid] < d) lo = mid + 1; else hi = mid; }
    return lo;
}
int club_is_open(const Club *c, int d) { int p = date_pos(c, d); return p < c->nopen && c->open[p] == d; }
int club_open_date(Club *c, int d) {
    if (!valid_date(d)) return -1;
    if (club_is_open(c, d)) return 0;
    if (c->nopen == c->opencap) {
        int nc = c->opencap ? c->opencap * 2 : 16;
        int *p = realloc(c->open, sizeof(int) * (size_t)nc);
        if (!p) return -1;
        c->open = p; c->opencap = nc;
    }
    int pos = date_pos(c, d);
    memmove(c->open + pos + 1, c->open + pos, sizeof(int) * (size_t)(c->nopen - pos));
    c->open[pos] = d; c->nopen++;
    return 0;
}

/* ---------------- schedule maintenance ---------------- */
static int sched_insert(Club *c, const Reservation *r) {
    if (c->n == c->cap) {
        Reservation *p = realloc(c->s, sizeof(Reservation) * (size_t)c->cap * 2);
        if (!p) return -1;
        c->s = p; c->cap *= 2;
    }
    if (c->sorted) {                                   /* one insertion-sort step: O(log n) search + O(n) shift */
        int pos = lower_bound_when(c->s, c->n, r->when + 1, NULL);
        memmove(c->s + pos + 1, c->s + pos, sizeof(Reservation) * (size_t)(c->n - pos));
        c->s[pos] = *r;
    } else c->s[c->n] = *r;
    c->n++;
    return 0;
}
static Reservation *sched_find(Club *c, const Reservation *r) {      /* the schedule copy of r */
    if (c->sorted) {
        for (int i = lower_bound_when(c->s, c->n, r->when, NULL); i < c->n && c->s[i].when == r->when; i++)
            if (c->s[i].ref == r->ref) return &c->s[i];
        return NULL;
    }
    for (int i = 0; i < c->n; i++) if (c->s[i].ref == r->ref) return &c->s[i];
    return NULL;
}
static void set_state(Club *c, Reservation *r, int status, int credit) {   /* keeps hash + schedule in sync */
    Reservation *sc = sched_find(c, r);
    r->status = status; r->credit = credit;
    if (sc) { sc->status = status; sc->credit = credit; }
}

/* Visit every reservation with lo <= when <= hi. Uses the runtime decision framework:
 * binary search (sorting first if that is cheaper for `q` expected queries) or a linear scan. */
typedef void (*Visit)(Reservation *, void *);
static void range_foreach(Club *c, int lo, int hi, int q, Visit fn, void *arg) {
    if (c->n == 0) return;
    SearchStrategy st = choose_search(c->n, c->sorted, q);
    if (st == SEARCH_BINARY) {
        if (!c->sorted) { sort_res(c->s, c->n, SORT_MERGE_REC, NULL); c->sorted = 1; }
        for (int i = lower_bound_when(c->s, c->n, lo, NULL); i < c->n && c->s[i].when <= hi; i++) fn(&c->s[i], arg);
    } else
        for (int i = 0; i < c->n; i++) if (c->s[i].when >= lo && c->s[i].when <= hi) fn(&c->s[i], arg);
}

typedef struct { int student, bow, taken, busy; } SlotChk;
static void v_slot(Reservation *r, void *a) {
    SlotChk *k = a;
    if (r->status == ST_CANCELLED) return;            /* cancelled bookings free the slot */
    if (r->bow_id == k->bow) k->taken = 1;
    if (r->student_id == k->student) k->busy = 1;
}
typedef struct { int student, count; } WeekChk;
static void v_week(Reservation *r, void *a) {
    WeekChk *k = a;
    if (r->student_id == k->student && !(r->status == ST_CANCELLED && r->credit)) k->count++;
}

int club_week_count(Club *c, int student, int date) {
    int days = date_to_days(date);
    int monday = days - (days + 3) % 7;                /* 1970-01-01 was a Thursday */
    WeekChk k = { student, 0 };
    range_foreach(c, days_to_date(monday) * 10, days_to_date(monday + 6) * 10 + 9, 1, v_week, &k);
    return k.count;
}

BookResult club_book(Club *c, int student, const char *name, int bow, int date, int slot, long now, int *ref_out) {
    if (bow < 1 || bow > c->nbows || slot < 0 || slot >= SLOTS_PER_DAY || !valid_date(date)) return BOOK_ERR_INPUT;
    if (!club_is_open(c, date)) return BOOK_ERR_DATE_CLOSED;
    if (slot_end(date, slot) <= now) return BOOK_ERR_PAST;
    int when = date * 10 + slot;
    SlotChk sk = { student, bow, 0, 0 };
    range_foreach(c, when, when, 1, v_slot, &sk);
    if (sk.busy)  return BOOK_ERR_STUDENT_BUSY;
    if (sk.taken) return BOOK_ERR_BOW_TAKEN;
    if (club_week_count(c, student, date) >= WEEKLY_LIMIT) return BOOK_ERR_WEEKLY_LIMIT;

    Reservation r; memset(&r, 0, sizeof r);
    do r.ref = 10000000 + (int)(rng_next(&c->rng) % 90000000u); while (hc_find(c->byref, r.ref, NULL));
    r.student_id = student; r.bow_id = bow; r.when = when; r.status = ST_RESERVED;
    if (name) snprintf(r.name, sizeof r.name, "%s", name);
    if (sched_insert(c, &r) != 0) return BOOK_ERR_NOMEM;
    hc_insert(c->byref, &r, NULL);
    if (ref_out) *ref_out = r.ref;
    return BOOK_OK;
}

int club_cancel(Club *c, int ref, int by_officer, long now) {
    Reservation *r = hc_find(c->byref, ref, NULL);
    if (!r) return -1;
    if (r->status != ST_RESERVED) return -2;
    long start = slot_start(r->when / 10, r->when % 10);
    int credit = by_officer || (start - now >= (long)CREDIT_HOURS * 60);
    set_state(c, r, ST_CANCELLED, credit);
    return credit;
}

ScanResult club_scan_pickup(Club *c, int ref, long now) {
    Reservation *r = hc_find(c->byref, ref, NULL);
    if (!r) return SCAN_NOT_FOUND;
    if (r->status == ST_CANCELLED) return SCAN_CANCELLED;
    if (date_to_days(r->when / 10) != (int)(now / 1440)) return SCAN_WRONG_DAY;   /* pass only works on the booked day */
    if (r->status != ST_RESERVED) return SCAN_BAD_STATE;
    set_state(c, r, ST_PICKED_UP, 0);
    return SCAN_OK;
}
ScanResult club_scan_return(Club *c, int ref, long now) {
    (void)now;
    Reservation *r = hc_find(c->byref, ref, NULL);
    if (!r) return SCAN_NOT_FOUND;
    if (r->status == ST_CANCELLED) return SCAN_CANCELLED;
    if (r->status != ST_PICKED_UP) return SCAN_BAD_STATE;
    set_state(c, r, ST_RETURNED, 0);
    return SCAN_OK;
}
int club_get(Club *c, int ref, Reservation *out) {
    const Reservation *r = hc_find(c->byref, ref, NULL);
    if (!r) return 0;
    if (out) *out = *r;
    return 1;
}
ViewStatus club_view_status(const Reservation *r, long now) {
    if (r->status == ST_CANCELLED) return VIEW_CANCELLED;
    if (r->status == ST_RETURNED)  return VIEW_RETURNED;
    int late = now > slot_end(r->when / 10, r->when % 10) + GRACE_MINUTES;
    if (r->status == ST_PICKED_UP) return late ? VIEW_OVERDUE : VIEW_PICKED_UP;
    return late ? VIEW_MISSED : VIEW_RESERVED;
}

/* ---------------- queries ---------------- */
typedef struct { Reservation *out; int max, n; } Collect;
static void v_collect(Reservation *r, void *a) { Collect *k = a; if (k->n < k->max) k->out[k->n] = *r; k->n++; }

int club_at_slot(Club *c, int date, int slot, Reservation *out, int max, int q, CmpCtx *ctx, SearchStrategy *used) {
    int when = date * 10 + slot;
    SearchStrategy st = choose_search(c->n, c->sorted, q);
    if (used) *used = st;
    if (ctx) ctx_reset(ctx);
    Collect k = { out, max, 0 };
    if (st == SEARCH_BINARY && !c->sorted) { sort_res(c->s, c->n, SORT_MERGE_REC, NULL); c->sorted = 1; }
    if (st == SEARCH_BINARY) {
        for (int i = lower_bound_when(c->s, c->n, when, ctx); i < c->n && c->s[i].when == when; i++) v_collect(&c->s[i], &k);
    } else
        for (int i = 0; i < c->n; i++) { if (ctx) ctx->cmp++; if (c->s[i].when == when) v_collect(&c->s[i], &k); }
    return k.n;
}

typedef struct { int base, nd; int *out; } Demand;
static void v_demand(Reservation *r, void *a) {
    Demand *k = a;
    int d = date_to_days(r->when / 10) - k->base;
    if (r->status != ST_CANCELLED && d >= 0 && d < k->nd) k->out[d]++;
}
int club_demand_series(Club *c, int from, int nd, int *out) {
    for (int i = 0; i < nd; i++) out[i] = 0;
    int base = date_to_days(from);
    Demand k = { base, nd, out };
    range_foreach(c, from * 10, days_to_date(base + nd - 1) * 10 + 9, 1, v_demand, &k);
    return nd;
}

int club_import(Club *c, const Reservation *arr, int n) {
    int added = 0;
    for (int i = 0; i < n; i++) {
        if (hc_find(c->byref, arr[i].ref, NULL)) continue;              /* duplicate ref */
        c->sorted = 0;                                                  /* append without ordering */
        if (sched_insert(c, &arr[i]) != 0) break;
        hc_insert(c->byref, &arr[i], NULL);
        added++;
    }
    c->sorted = is_sorted_res(c->s, c->n);
    return added;
}

/* ============================ test data ============================ */
unsigned rng_next(unsigned *s) { *s = *s * 1664525u + 1013904223u; return *s >> 8; }

#define BASE_DAYS_DATE 20270104     /* a Monday */
int when_of_rank(int r) { return days_to_date(date_to_days(BASE_DAYS_DATE) + r / SLOTS_PER_DAY) * 10 + r % SLOTS_PER_DAY; }

void gen_res(Reservation *a, int n, DataDist d, unsigned seed) {
    if (n <= 0) return;
    unsigned st = seed ? seed : 1;
    int *rk = malloc(sizeof(int) * (size_t)n);
    if (!rk) abort();
    for (int i = 0; i < n; i++) rk[i] = (d == DIST_REVERSE) ? n - 1 - i : i;
    if (d == DIST_RANDOM)
        for (int i = n - 1; i > 0; i--) {
            int j = (int)(rng_next(&st) % (unsigned)(i + 1));
            int t = rk[i]; rk[i] = rk[j]; rk[j] = t;
        }
    for (int i = 0; i < n; i++) {
        int r = rk[i];
        memset(&a[i], 0, sizeof a[i]);
        a[i].when = when_of_rank(r);
        a[i].ref = 10000000 + (int)(((long)r * 7919L) % 90000000L);     /* injective in r */
        a[i].student_id = 20230000 + r % 997;
        a[i].bow_id = 1 + r % 12;
        a[i].status = ST_RESERVED;
        snprintf(a[i].name, sizeof a[i].name, "Member %d", r % 997);
    }
    free(rk);
}
