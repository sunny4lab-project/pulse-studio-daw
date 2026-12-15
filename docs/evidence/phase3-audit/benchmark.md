# Phase 3 audit benchmarks (Linux VM, 4 vCPU, synthetic device; simulated only)

A = `dc3f2a7` (audited Phase 3), B = `913f9af` (audit). `bench/ab.sh` runs A and B interleaved, 8 s each; `bench/summ.py` makes the tables. Raw JSON and summaries are under `bench/`.

## Unpaced A/B, 5 scenarios × 3 runs (`bench/bench-final`)

| Scenario | Callback mean us (median of 3) | p99 us | p99.9 us | Max us | Misses (3 runs) | Process CPU % | End RSS KiB | Late helper blocks |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| 48 ch / 32, plain | 115.1 → 112.2 | 218.0 → 222.5 | 690.2 → 611.6 | 1990 → 2979 | 33 → 39 | 22.66 → 21.71 | 17100 → 17296 | 0 → 0 |
| 48 ch / 64, 1 insert, Broadcast mix, 4 IEM | 306.2 → 347.8 | 469.9 → 483.2 | 727.1 → 814.8 | 2113 → 3152 | 10 → 11 | 27.90 → 31.71 | 17404 → 17780 | 0 → 0 |
| 128 ch / 256, Broadcast mix | 2223.1 → 1990.2 | 3884.6 → 2997.1 | 5054.0 → 5691.4 | 5517 → 9089 | 5 → 7 | 54.26 → 48.46 | 18628 → 18992 | 0 → 0 |
| 16 ch / 64, 1 crash-safe insert each | 462.8 → 423.4 | 966.4 → 760.2 | 1590.3 → 960.3 | 4898 → 2647 | 21 → 16 | 33.33 → 30.68 | 19876 → 20168 | 978 → 2044 |
| 32 ch / 128, AI, Broadcast mix | 353.7 → 453.4 | 660.1 → 680.5 | 1672.7 → 1097.6 | 2549 → 1921 | 2 → 1 | 16.32 → 21.03 | 18064 → 18052 | 0 → 0 |

Recheck of s2 and s5 with B run first (`bench/bench-recheck`):

| Scenario | Callback mean us (median of 3) | p99 us | p99.9 us | Max us | Misses (3 runs) | Process CPU % | End RSS KiB | Late helper blocks |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| 48 ch / 64, 1 insert, Broadcast mix, 4 IEM | 295.1 → 251.9 | 521.7 → 476.1 | 1830.7 → 808.6 | 3089 → 2081 | 20 → 9 | 26.75 → 22.99 | 17364 → 17680 | 0 → 0 |
| 32 ch / 128, AI, Broadcast mix | 337.8 → 451.0 | 558.6 → 572.4 | 765.3 → 678.0 | 1444 → 1122 | 2 → 0 | 15.78 → 20.90 | 17936 → 18312 | 0 → 0 |

s2 reverses when the order is reversed, so it is VM noise. s5 (AI + Broadcast mix) is slower on B in both orders.
Isolation runs (`bench/bench-s5x`, 32 ch / 128, % of deadline): AI only A 10.6 / 9.2 / 9.1, B 10.1 / 10.0 / 8.7 (no difference);
Broadcast mix only A 11.3 / 15.6 / 13.9, B 17.5 / 14.5 / 15.2 (overlapping, wide spread). The 128-channel Broadcast mix
(s3) is faster on B. The audit adds no work to these paths except one clock read per callback (the stage profile is off
unless `--profile`). **Not resolved in simulation**: repeat on the show PC (HARDWARE_ACCEPTANCE §16.6).

## Paced crash-safe scenario, 4 runs each (`bench/bench-s4c`)

`--benchmark --seconds=8 --channels=16 --block=64 --plugins=1 --sandbox --paced --probe` (B with `--profile`).

| | Deadline misses | Late (dry) helper blocks | Mean % of deadline |
| --- | --- | --- | --- |
| A `dc3f2a7` | 50 / 27 / 29 / 23 (129) | 1773 / 1755 / 1511 / 924 (5963) | 45.3 / 49.5 / 44.9 / 44.3 |
| B `913f9af` | 15 / 29 / 20 / 26 (90) | 5759 / 1808 / 3671 / 4441 (15679) | 43.9 / 38.8 / 41.5 / 44.6 |

A first P3A-12 variant (25 % floor, uncapped peak) gave 110 → 62 misses but late blocks of 9415-18121 per run; it was
rejected. Before P3A-12, the profile showed 100 % of misses waiting on helpers (about 0.9-1.0 ms of the 1.33 ms block),
with `channels` as the dominant stage; the worst callbacks (about 9 ms) were VM pre-emption.
