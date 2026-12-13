# Measurement log

Hardware: see `hardware.txt` (Apple M4 Pro, 8 P-cores in 2 clusters of 4 sharing L2 + 4 E-cores,
128-byte cache lines, macOS 15.7.3, Apple clang 17). No thread pinning available.

Method (unless noted): Release build, `scripts/bench.sh` = 3 separate process runs ×
10 repetitions, 0.5 s warm-up. Numbers are the median of each run; "range" is min–max across
runs. Throughput = items/s, one item = one int pushed by the producer and popped by the consumer.
Raw data: `csv/`.

Caveat: throughput medians differ between process runs by up to ~2x (thread placement on
clusters / E-cores), while cv inside one run is 2–10%. Compare ranges, not single numbers.

## Summary

| Date | Commit | Variant | Single-thread put+pop | Tput 64 | Tput 256 | Tput 1024 | Tput 4096 |
|---|---|---|---|---|---|---|---|
| 2026-12-07 | bdfec3f | `SPSC_buffer` int, seq_cst, impl in .cpp | 4.11 ns | – | – | – | – |
| 2026-12-07 | be961ed | same, impl moved to header (inline) | 2.52 ns | 24.0 M | – | 26–53 M | – |
| 2026-12-08 | b7cd47c-dirty | `BaselineQueue<int>`, seq_cst | 2.94–2.98 ns | 18.4–18.6 M | 21.0–21.7 M | 22.0–24.8 M | 24.7–30.2 M |
| 2026-12-08 | b7cd47c-dirty | `BaselineQueue<int>` (same run as padded) | 2.90–2.93 ns | 19.2–21.0 M | 20.3–22.2 M | 23.9–27.0 M | 26.6–31.6 M |
| 2026-12-08 | b7cd47c-dirty | `PaddedQueue<int>`, alignas(128) on both indices, seq_cst | 2.90–2.91 ns | 17.7–18.1 M | 16.8–17.8 M | 16.9–17.9 M | 18.0 M |

## Entries

### 2026-12-07 · bdfec3f · first measurement
Single-thread put+pop 4.11 ns (243 M/s). `put`/`pop` defined in `src/spsc_buffer.cpp`.

### 2026-12-07 · be961ed · implementation moved into the header
Single-thread 4.11 → 2.52 ns (−39%), cv ≈ 1%.
Reason: the benchmark and the queue were separate translation units, so the calls could not be
inlined. In the header the compiler inlines put/pop into the loop, keeps the vector pointer and
size in registers and drops the call overhead.

Throughput (median, items/s), first runs: 64: 24.0 M, 1024: 33.3 M, 65536: 67.1 M.
Later runs of the same code gave 1024: 26 M and 53 M → large run-to-run variance.

### 2026-12-07 · 1055607 · L1D cache counters (Instruments, Throughput/1024)
| Counter | Value |
|---|---|
| INST_LDST | 3 863 756 159 |
| L1D_CACHE_MISS_LD | 1 073 794 043 |
| L1D_CACHE_MISS_ST | 96 162 546 |
| FIXED_CYCLES | 32 211 866 002 |

L1D miss rate = (LD + ST misses) / INST_LDST ≈ 30% → hit rate ≈ 70%. About 27 cycles per miss.
Load misses dominate (11× store misses): each push reads `tail` and each pop reads `head`
right after the other core wrote it. `head`, `tail` and the vector's pointer/size share one
cache line (false sharing). Spinning on a full/empty queue adds more misses.

### 2026-12-08 · b7cd47c-dirty · `BaselineQueue<int>`, still seq_cst
Template version with `try_push(const T&)` / `try_pop(T&)`, all atomics default seq_cst,
no padding, no cached indices. CSV: `csv/20261208-143304_baseline-seqcst_run*.csv`.

| Benchmark | Run 1 | Run 2 | Run 3 | Range | Max cv |
|---|---|---|---|---|---|
| Single-thread put+pop | 2.94 ns | 2.94 ns | 2.98 ns | 336–341 M/s | 0.8% |
| Throughput 64 | 18.6 M | 18.4 M | 18.5 M | 18.4–18.6 M | 5.8% |
| Throughput 256 | 21.0 M | 21.5 M | 21.7 M | 21.0–21.7 M | 7.3% |
| Throughput 1024 | 22.0 M | 24.8 M | 24.3 M | 22.0–24.8 M | 8.9% |
| Throughput 4096 | 24.7 M | 30.2 M | 29.7 M | 24.7–30.2 M | 9.0% |

Notes:
- Single-thread 2.52 → 2.94 ns vs the old `SPSC_buffer`. Not attributable to the queue yet:
  the benchmark changed too (`DoNotOptimize` now gets an lvalue `out` instead of a temporary
  `optional`, which may force a store each iteration). Open question; check the assembly.
- Throughput grows with capacity: a small queue is full/empty more often, so the threads
  touch the same lines and spin more.
- An earlier ad-hoc run of the same code (not via the script) gave 1024: 21.1 / 35.6 / 34.9 M
  and 4096: 24.9 / 42.4 / 40.1 M — again shows the run-to-run spread.
- This is the seq_cst reference point. Next: acquire/release in the same benchmark.

### 2026-12-08 · b7cd47c-dirty · baseline vs padded (same process)
`PaddedQueue` = baseline + `alignas(128)` on `push_point` and `pop_point` (each index on its own
128-byte line, vector pointer/size on a third line). Everything else identical, still seq_cst.
Benchmarks are templated, both variants run in one process. CSV:
`csv/20261208-144939_baseline-vs-padded_run*.csv`.

| Benchmark | Baseline range | Padded range |
|---|---|---|
| Single-thread put+pop | 2.90–2.93 ns | 2.90–2.91 ns |
| Throughput 64 | 19.2–21.0 M | 17.7–18.1 M |
| Throughput 256 | 20.3–22.2 M | 16.8–17.8 M |
| Throughput 1024 | 23.9–27.0 M | 16.9–17.9 M |
| Throughput 4096 | 26.6–31.6 M | 18.0–18.0 M |

Control: each variant run alone (filter), 1 run: padded 18.4 / 18.0 / 18.2 / 18.3 M,
baseline 18.9 / 20.2 / 29.6 / 37.6 M. So not an ordering effect.

Result: **padding alone makes throughput worse** (up to −40% at 4096), ranges do not overlap.
Padded throughput is flat (~18 M) across capacities; baseline grows with capacity.
Single-thread unchanged (expected: no cross-core traffic there).

Hypothesis (not yet confirmed by counters): without cached indices every push reads
`pop_point` and every pop reads `push_point`, so both indices are truly shared, not falsely.
- Baseline: both indices on one line. One line transfer serves both the read of the other
  index and the write of the own index.
- Padded: two contended lines. Each op misses on the other thread's line (read) and also has to
  regain exclusive ownership of its own line, which the other thread just read (write) →
  roughly twice the coherence transactions per item, independent of capacity → flat ~18 M.
Padding should only pay off once cached indices stop the per-op reads of the other index.

To check: Instruments L1D misses per item for both variants (Throughput/1024); expect more
misses per item for padded. Then cached indices on top of padding.

---

## 2026-12-10 — Throughput after padded.hpp changes (b7cd47c-dirty)

State of code at measurement time:
- `baseline.hpp`: unchanged (seq_cst, no padding).
- `padded.hpp`: `alignas(64)` (was 128), push side: own load acquire, store release;
  `pop_point` load in push and all of `try_pop` still seq_cst.
- `cached.hpp`: no caching yet; `alignas(hardware_destructive_interference_size)` = 64, all seq_cst.

`scripts/bench.sh padded64-acqrel-push 5 BM_Throughput`, CSV:
`csv/20261210-142519_padded64-acqrel-push_run*.csv` (medians per run, M items/s).

| Capacity | Baseline | Padded (64, acq/rel push) | Cached (= padded-64, seq_cst) |
|---|---|---|---|
| 64   | 15.8–19.6 | 38.9–50.5 | 39.0–50.8 |
| 256  | 17.9–21.8 | 37.6–53.8 | 39.1–52.9 |
| 1024 | 20.3–24.6 | 37.4–57.0 | 45.8–53.0 |
| 4096 | 25.4–30.4 | 41.8–55.9 | 45.0–57.6 |

- Padded is now ~2–2.5x **faster** than baseline (on 2026-12-08 padded-128 seq_cst was slower, ~18 M).
- Two parameters changed at once (alignment 128→64 and push-side ordering), so the cause is not
  isolated. Cached (64, all seq_cst) matches padded → points at alignment, not ordering. Not confirmed.
- On a 128-byte line, `alignas(64)` does not guarantee separate lines: the object is only
  64-aligned (observed address % 128 = 64), so the layout depends on where the object lands.

### A/A test (accidental): identical code, ~20–30% apart
A scratch benchmark meant to compare padded-64 vs padded-128 actually compiled two **identical**
copies (padded.hpp had been switched to `hardware_destructive_interference_size` = 64 before the
copy was made). Same process, 5 runs, medians (M items/s):

| | copy 1 (registered first) | copy 2 (registered second) |
|---|---|---|
| /64   | 52.6 44.7 53.1 54.9 56.5 | 38.1 44.1 47.0 45.7 40.8 |
| /1024 | 61.3 63.2 71.6 68.0 54.0 | 43.7 43.4 51.2 50.8 43.6 |

The first-registered copy was faster in 9 of 10 cases. The cause is unknown (run order:
frequency/thermal, code alignment of the separate template instantiation, or thread placement).
**Consequence:** differences between variants of up to ~30% within one process are not
trustworthy. Fix before further comparisons: `--benchmark_enable_random_interleaving=true`
(or rotate registration order) and repeat the A/A test until the copies agree.

---

## 2026-12-10 — CachedQueue: alignas(128) vs alignas(64), randomized order

Code: current `cached.hpp` (cached indices implemented, acquire/release, 4 fields each
`alignas(128)`), uncommitted. Scratch benchmark with three copies in one process:
C128a and C128b (identical, A/A control) and C64 (same code, `alignas(64)`).
`--benchmark_enable_random_interleaving=true`, 10 reps × 5 runs, medians per run (M items/s).
sizeof/alignof: C128 = 640/128, C64 = 320/64. Correctness: TSan stress (caps 1, 2, 3, 64, 1000,
2M items with sequence numbers): no loss/dup/reorder, no TSan reports.

| Variant | /64 | /1024 |
|---|---|---|
| C128a | 134 136 120 121 186 (med 134) | 195 202 195 201 216 (med 201) |
| C128b (A/A) | 135 136 111 120 176 (med 135) | 196 193 198 201 212 (med 198) |
| C64 | 122 122 105 119 174 (med 122) | 140 133 109 119 192 (med 133) |

- With random interleaving the A/A copies agree within ~3% → order bias removed.
- **128 is faster than 64 in every run**: about +10% at /64 and about +50% at /1024.
- Why (layout, offsets in C64: cached_push 64, push 128, cached_pop 192, pop 256): with only
  64-byte alignment, pairs of fields share a 128-byte line, which pair depends on the object's
  address. In the bad case, `cached_pop_point` (producer reads every push) shares a line with
  `pop_point` (consumer writes every pop), and the same holds for the other pair → false sharing
  on every operation. Not yet confirmed by counters.
- Cached indices: ~130–200 M items/s vs ~40–55 M for padded (2026-12-10 run above, different
  process; same-process comparison still to do).

---

## 2026-12-10 — False-sharing granularity on M4 Pro (microbenchmark)

Question: is 64 or 128 bytes the distance at which two cores stop interfering?
Two threads, each does `fetch_add(1, relaxed)` 50M times on its own atomic; atomics placed
`dist` bytes apart in a 4096-aligned buffer. No pinning. 3 reps (ns per op):

| distance | rep 0 | rep 1 | rep 2 |
|---|---|---|---|
| 8 B   | 7.76 | 6.52 | 6.80 |
| 64 B  | 1.74 | 1.77 | 1.74 |
| 128 B | 1.63 | 1.69 | 1.66 |
| 256 B | 1.61 | 1.67 | 1.71 |

(Same test with plain relaxed stores: 8 B 0.38–0.51, 64/128/256 B 0.23–0.25 ns. Stores
coalesce in the store buffer, so this version understates the effect.)

Result: **false sharing ends at 64 bytes**, with a small residual of about 5% at 64 vs 128.
So the coherence granule seen between these two cores is 64 B, although `hw.cachelinesize`
reports 128 (likely the L2 line). This **corrects the earlier assumption** in this log that
`alignas(64)` puts both indices into one contended line. `hardware_destructive_interference_size`
= 64 is consistent with this test.
Open: the threads were probably on the same P-cluster; cross-cluster transfers may use the
128-byte L2 line. Cannot be controlled without pinning (QoS steering is a possible test).
The C128 vs C64 difference measured above (+50% at /1024) is therefore not explained by false
sharing at 64 B; candidates: L2 128-byte line or adjacent-line prefetch, field layout.

---

## 2026-12-10 — Instruments counters: padded (alignas 128) vs padded_64

Fixed-work probe `build/spsc_counters_<v>` (200M items, capacity 1024, checksum ok), one
recording each (CPU Counters, whole process = both threads). Both variants all seq_cst, no caching.
Layout in the probe: padded_64 object at address % 128 = 64 → `push_point` and `pop_point` in one
128-byte line, vector in another; padded (128) → data, push, pop in three separate lines.

| Metric | padded (128) | padded_64 |
|---|---|---|
| Total cycles | 98.6e9 | 49.3e9 |
| INST_LDST | 13.14e9 | 6.71e9 |
| L1D_CACHE_MISS_LD | 7.06e9 | 2.69e9 |
| L1D_CACHE_MISS_ST | 0.28e6 | 92.5e6 |
| cycles / item | 493 | 247 |
| loads+stores / item | 65.7 | 33.5 |
| load misses / item | 35.3 | 13.5 |
| load miss rate | 53.7% | 40.2% |
| store misses / item | ~0 | 0.46 |
| wall time (single earlier run) | 11.4 s | 4.5 s |

- padded (128) has **2.6x more load misses per item** and 2x the cycles → consistent with the
  true-sharing hypothesis: without cached indices both indices are read by both threads every
  op, so splitting them into two lines doubles the coherence traffic.
- INST_LDST is **not** equal (prediction was wrong): the slower variant fails more
  `try_push`/`try_pop` calls and spins, and every failed attempt also executes loads. So
  absolute counts include spin; compare miss *rates* and cycles/item, not raw INST_LDST.
- Store misses appear only in padded_64 (0.46/item): the two threads write into the two 64-byte
  halves of one 128-byte line. Not explained yet.
- Single recording per variant: repeat 2–3x before using in the report.

---

## 2026-12-13 — Final run for the intermediate presentation (commit 2e38bbc)

`scripts/bench.sh final-presentation 5` (now with `--benchmark_enable_random_interleaving`),
CSV: `csv/20261213-125423_final-presentation_run*.csv`, plot: `plots/throughput_vs_capacity.{svg,png}`
(`scripts/plot_throughput.py`). Runs 1–4 on battery, run 5 on AC power (charger plugged in mid-run).
Note: a first attempt hung: commit aad8af9 had the full-check in `PaddedQueue::try_push`
commented out → producer overwrote unread slots, consumer lost ~25% of items and spun forever.
Fixed in 2e38bbc. The benchmark does not verify data yet (TODO: checksum + SkipWithError).

Throughput, M items/s: median of 5 run-medians (min–max across runs).

| Variant | 64 | 256 | 1024 | 4096 |
|---|---|---|---|---|
| baseline (no padding, seq_cst) | 26.1 (25–29) | 31.1 (30–32) | 49.4 (44–50) | 73.6 (68–77) |
| padded 128 (seq_cst) | 18.3 (18–18) | 18.3 (18–18) | 18.6 (19–19) | 18.7 (19–19) |
| padded 64 (seq_cst) | 18.9 (19–19) | 18.3 (18–18) | 18.2 (17–18) | 18.3 (18–19) |
| padded 128 + acq/rel | 25.3 (25–26) | 26.6 (26–27) | 27.2 (26–27) | 26.6 (26–27) |
| cached 128 + acq/rel | 232 (228–232) | 239 (236–239) | 241 (235–241) | 70.3 (68–78) |

Single-thread push+pop (ns): baseline 2.90–2.93, padded 2.90–2.92, cached 2.48–2.52.

Run-to-run spread is now small (most variants within ±3%), unlike earlier runs without random
interleaving.

Findings:
- **Padding alone hurts**: padded (18 M, flat) < baseline (26–74 M). Consistent with the counter
  result (2026-12-10): without cached indices both indices are truly shared, padding puts them on
  two contended lines.
- **padded 64 = padded 128 in this benchmark** (in `cache_probe` padded_64 was 2.5x faster). The
  queue lives on the stack at a fixed address; here it apparently lands at address % 128 = 0, so
  push_point and pop_point are on separate 128-byte lines as with alignas(128). Layout with
  alignas(64) depends on the object address: not verified for this binary.
- **acq/rel vs seq_cst on padded 128: +40–45%** (18 → 25–27 M), stable across all runs. This
  corrects the earlier single-run observation (padded_order slower), which was order bias.
  Mechanism (hypothesis): seq_cst load = `ldar` waits for the preceding `stlr` to complete, acquire
  load = `ldapr` does not; misses stay, stall time drops. To check with counters
  (`spsc_counters_padded_order`): expect similar L1D misses/item, fewer cycles/item.
- **Cached indices: ~9–13x padded, ~5–9x baseline** at capacities 64–1024 (232–241 M).
- **Cached drops to ~70 M at 4096**, while baseline grows with capacity. Not explained.
  Candidates: data ring (16 KB + vector) no longer staying hot / prefetch behaviour when producer
  and consumer are far apart in the ring, or more cache refreshes. Next: Instruments counters at
  capacity 1024 vs 4096 for cached.
- Single-thread: cached (relaxed own-index loads, acquire only on refresh) 2.5 ns vs 2.9 ns.
