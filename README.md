# ITE 14 Course Project — CSU Archery Club Bow-Reservation Engine
Search, Sort, Hash & Algorithmic Reasoning in C

**Domain:** the CSU Archery Club's bow-reservation system. The club already runs a web/installable app
(student sign-in, booking, officer QR check-out/check-in). This project is the **C engine behind that system**:
its data model and booking rules re-implemented in C, plus the algorithms and measurements required by ITE 14.
The existing web app is the *front end* and is credited to its author (Bernadez);
the C code, algorithm implementations, instrumentation, benchmarks and analysis in this repository are the course work, developed with AI assistance (Claude); disclose this according to your course's policy.

## Build and run
```
make            # builds ./ite14  (gcc -std=c11 -Wall -Wextra -O2, zero warnings)
./ite14 all     # 196 self-tests + demo + all benchmarks (~3 s)
./ite14 test | demo | search | sort | hash | dcg
make asan       # AddressSanitizer + UBSan build  ->  ./ite14_asan test   (memory-safety check)
```
Benchmarks write `results_sort.csv`, `results_search.csv`, `results_hash.csv`, `results_dcg.csv` (for report figures).
`results_log.txt` is a saved full run.

## Where each required topic appears in the club system
| ITE 14 topic | Club feature | File / function |
|---|---|---|
| **Hashing + collisions** | Officer scans a QR pass → find the reservation instantly by reference `CSU-XXXXXXXX` | `hash.c` (chaining index used by `engine.c`; probing + tombstones benchmarked) |
| **Binary search** | "Who holds a bow in Tue 10–12?", weekly-limit check over a Mon–Sun range, open-date check | `search.c: binary_search_*`, `lower_bound_when` |
| **Linear search** | Small or unsorted data (e.g. freshly imported history) | `search.c: linear_search` |
| **Decision framework** | Engine picks linear vs binary (sorting first only when worthwhile) | `search.c: choose_search`, used in `engine.c` |
| **Sorting (4 algos)** | Keeping the schedule ordered by time slot; sorting imported history | `sort.c` (insertion, merge rec+iter, heap, quick med-3 + naive) |
| **Divide & Conquer vs Greedy** | Peak-demand stretch: consecutive days with the highest above-average bookings | `dcg.c` |
| **Abstraction / information hiding** | `Club` is opaque; callers cannot touch the schedule array, hash index or date list | `engine.h` / `engine.c` |

## Club rules ported to C (from the web app's README)
| Rule in the web app | C implementation |
|---|---|
| 5 two-hour slots, 8 AM–6 PM | `SLOTS_PER_DAY`, `slot_start/slot_end` |
| Students book only dates an officer opened | `club_open_date`, `club_is_open` (sorted list + binary search) |
| Max 2 bookings per Mon–Sun week, by the booked date | `club_week_count` (range query), `WEEKLY_LIMIT` |
| One bow per student per slot; a bow can't be double-booked | `club_book` → `BOOK_ERR_STUDENT_BUSY / BOW_TAKEN` |
| Cancelled bookings still count, unless cancelled ≥ 24 h ahead (officer cancels always restore) | `club_cancel`, `CREDIT_HOURS`, `credit` flag |
| Slot already ended → not bookable | `BOOK_ERR_PAST` |
| QR pass valid only on the booked day; not if cancelled | `club_scan_pickup` → `SCAN_WRONG_DAY / SCAN_CANCELLED` |
| Picked up → Returned; Overdue / Missed 30 min after slot end | `club_scan_return`, `club_view_status`, `GRACE_MINUTES` |
| Reference format `CSU-XXXXXXXX` | `ref_format`, `ref_parse` |

**Not ported (out of scope for the algorithms course, still handled by the web app):** passwords/sign-in, waiting list and
notifications, merch, announcements, equipment condition/maintenance, activity log, CSV reports, the user interface.

## Files
| File | Purpose | Rubric criterion |
|---|---|---|
| `record.h` | `Reservation` record, `CmpCtx` instrumentation (comparisons, moves, ms) | all |
| `engine.h / engine.c` | Opaque `Club`: booking rules, QR scan, queries, date math, data generator | 6 (+ context for 1–4) |
| `search.h / search.c` | Linear, binary (iterative/recursive), guarded binary, `lower_bound_when`, `choose_search` | 1 |
| `sort.h / sort.c` | Insertion, merge (rec/iter), heap, quick (median-of-3 and naive) | 2 |
| `hash.h / hash.c` | Chaining; open addressing + tombstones; probe counters | 3 |
| `dcg.h / dcg.c` | Peak-demand stretch: D&C vs greedy vs brute force | 4 |
| `bench.h / bench.c` | Benchmarks, theory-vs-measured tables, CSV output | 2, 3, 5 |
| `main.c` | Self-tests, demo, benchmark driver | all |

## Roles (replace with your names)
| Role | Member | Owns |
|---|---|---|
| A – Search Architect | _Mamba_ | `search.c`, `choose_search`, `bench_search`, break-even analysis |
| B – Sort & Measure Engineer | _Del Rosario_ | `sort.c`, `CmpCtx`, `bench_sorts`, doubling test |
| C – Hash & Integration Lead | _Bernadez_ | `hash.c`, `engine.c/h`, `main.c`, `bench_hash`, CO/PO narrative |
| D – D&C and Greedy Analyst | _Galope_ | `dcg.c`, `bench_dcg`, paradigm justification |

The member who built the web app is the natural **Role C** (he knows the booking rules the engine must reproduce), but
every member must be able to explain and run *their* module in the defense.

## Key design decisions
* **Two keys, two structures.** Reservations are *sorted/searched* by `when` (= `YYYYMMDD*10 + slot`; many bows share a slot, so
  duplicate keys are normal and binary search returns the first occurrence) and *hashed* by `ref` (unique QR reference).
* **Schedule kept sorted by insertion** (O(log n) locate + O(n) shift), so every range query (slot, week, demand) is binary search.
* **Runtime decision framework:** tiny `n` → linear; sorted → binary; unsorted → compare `q·n/2` with `W·n·log₂n + q·log₂n`,
  `W = SORT_COST_WEIGHT = 17`, calibrated from measurement (pure comparison counting predicts break-even q≈29, measured ≈480).
  After a bulk import (unsorted), 1 lookup scans linearly; thousands of lookups make the engine sort first (tested).
* **Hash and schedule stay in sync:** state changes (pickup/return/cancel) update both copies (`set_state`).
* **D&C vs greedy:** both optimal; D&C T(n)=2T(n/2)+Θ(n)=Θ(n log n), greedy Θ(n); brute force Θ(n²) is the test oracle.
* **`quick-naive`** is kept on purpose to show the Θ(n²) worst case against `quick-med3`.

## Notes on measurements
`clock()` timing on the machine that ran the project; absolute ms differ per machine, but operation counts, growth ratios and
probe counts reproduce. `-O2` may turn tail-recursive binary search into a loop, so recursive vs iterative timings are close
(compile with `-O0` to see call overhead). Re-run `./ite14 search` on your machine and adjust `SORT_COST_WEIGHT` / `SEARCH_SMALL_N`.
