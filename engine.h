/* engine.h - OPAQUE club boundary.
 * Clients (main.c) never see the Club's internals (sorted schedule array,
 * hash index of QR references, open-date list): they use only these calls.
 * Business rules are ported from the club's web app (README.txt):
 *   5 two-hour slots/day (8AM-6PM) | officers open dates | one bow per student
 *   per slot | a bow can be held by one student per slot | max 2 bookings per
 *   Mon-Sun week | cancel >= 24h ahead restores the credit | QR pass valid only
 *   on the booked day | Overdue/Missed after a 30-minute grace period.       */
#ifndef ENGINE_H
#define ENGINE_H
#include "record.h"
#include "sort.h"
#include "search.h"

#define SLOTS_PER_DAY 5
#define WEEKLY_LIMIT  2
#define GRACE_MINUTES 30
#define CREDIT_HOURS  24

typedef enum { BOOK_OK = 0, BOOK_ERR_INPUT, BOOK_ERR_DATE_CLOSED, BOOK_ERR_PAST,
               BOOK_ERR_BOW_TAKEN, BOOK_ERR_STUDENT_BUSY, BOOK_ERR_WEEKLY_LIMIT,
               BOOK_ERR_NOMEM } BookResult;
typedef enum { SCAN_OK = 0, SCAN_NOT_FOUND, SCAN_WRONG_DAY, SCAN_CANCELLED, SCAN_BAD_STATE } ScanResult;
typedef enum { VIEW_RESERVED, VIEW_PICKED_UP, VIEW_RETURNED, VIEW_OVERDUE, VIEW_MISSED, VIEW_CANCELLED } ViewStatus;

typedef struct Club Club;

Club *club_create(int nbows);
void  club_destroy(Club *c);
int   club_size(const Club *c);
int   club_is_sorted(const Club *c);

/* ---- officer: open dates ---- */
int   club_open_date(Club *c, int yyyymmdd);            /* 0 ok, -1 invalid date */
int   club_is_open(const Club *c, int yyyymmdd);        /* binary search on sorted list */

/* ---- booking life cycle ---- */
BookResult club_book(Club *c, int student_id, const char *name, int bow_id,
                     int date, int slot, long now_min, int *ref_out);
/* -1 unknown ref, -2 not cancellable, 0 cancelled (no credit), 1 cancelled + credit restored */
int   club_cancel(Club *c, int ref, int by_officer, long now_min);
ScanResult club_scan_pickup(Club *c, int ref, long now_min);   /* officer scans QR at pickup  */
ScanResult club_scan_return(Club *c, int ref, long now_min);   /* officer scans QR at return  */
int   club_get(Club *c, int ref, Reservation *out);            /* O(1) hash lookup; 1 found   */
ViewStatus club_view_status(const Reservation *r, long now_min);

/* ---- queries (use binary search on the sorted schedule) ---- */
int   club_week_count(Club *c, int student_id, int date);      /* bookings counting toward the limit */
/* Reservations in one slot. expected_queries feeds the search decision framework. */
int   club_at_slot(Club *c, int date, int slot, Reservation *out, int max,
                   int expected_queries, CmpCtx *ctx, SearchStrategy *used);
int   club_demand_series(Club *c, int date_from, int ndays, int *out);  /* bookings per day */
/* Bulk import of historical reservations (may be unsorted). Returns number imported. */
int   club_import(Club *c, const Reservation *arr, int n);

/* ---- helpers: dates, time, QR payload ---- */
int   date_to_days(int yyyymmdd);                 /* days since 1970-01-01 */
int   days_to_date(int days);
long  make_now(int yyyymmdd, int hour, int minute);   /* minutes since epoch */
int   ref_parse(const char *qr_text);             /* "CSU-12345678" -> 12345678, or -1 */
void  ref_format(int ref, char *buf, int buflen);
const char *view_name(ViewStatus v);
const char *book_result_text(BookResult r);

/* ---- deterministic test-data generation ---- */
typedef enum { DIST_RANDOM, DIST_SORTED, DIST_REVERSE } DataDist;
unsigned rng_next(unsigned *state);
int      when_of_rank(int rank);                  /* rank r -> unique when value */
void     gen_res(Reservation *a, int n, DataDist d, unsigned seed);
#endif
