# Nesting depth: the time and memory curves before D1 (M6.1c, 2026-11-13)

The baseline for the depth work (SEC-1-5, `security.md` §5; planned for M6.1d). Library and front end are the
tree at `494414dfd5` (pin `2d6f180e`); nothing of D1 (no `cir.scope` elision) or D2 (non-recursive destruction)
is in it. A later session re-measures with the same kinds and sizes and compares with these tables.

## Method

- **Host and tool.** clang4 (shared; Ubuntu 26.04, 172 cores), the cir-env image (Fedora 43, gcc 15.3.1),
  `build/cir` RelWithDebInfo. `edg-cir --stats --emit=llvm|cir -o /dev/null x.ecil`, under `ulimit -s 256` (KiB;
  the test stack: the work runs on the big-stack worker), `nice -n 10`, one container per kind with a 24 GiB cap,
  at most 10 containers at once, each size run once, 600 s per run (SIGKILL: `TIMEOUT`). A kind stops at its
  first size that does not finish. The runner was a 100-line script around `--stats`; it is not committed.
- **Streams.** `scripts/gen-deep-blocks.py N` (`blocks_empty`: N nested empty blocks, one local innermost, the
  SEC-1-5 shape); `scripts/ecil-stress-gen.py KIND N` for `nested_blocks` (a local in each block), `elseif`,
  `loops`, `switch`, `cxx_blocks` (a destructor local in each block) and `cxx_cond_chain` (N nested `?:` arms each
  with a temporary); and two real front-end streams made by `cpfe-cir` from the C sources of `edg-cir-stress`:
  `real_elseif` (an N-rung `else if` ladder: 3N + 1 brackets, N `IF`s and 2N + 1 `BLOCK`s) and `real_blocks` (N
  nested `{ x++; }`). The real 64,000-rung ladder was not made: the front end alone takes more than 20 minutes
  (530 s for 32,000 rungs).
- **Columns.** `validate` is `--stats` decode plus validate; `emit`, `verify`, `passes` (the CIR-to-CIR passes) and
  `lower` (CIR to LLVM) are the `--stats` stage times. `unacc.` is wall time minus those stages: **module
  destruction, printing, process start and exit; it is not a measured destruction time** (`--stats` stops its
  timers before the module is destroyed; the fixed part is about 0.03 s). `RSS` is the child's `ru_maxrss`.
  `load` is the host load average (one-minute, `/proc/loadavg`) at the start and the end of the run.
- **Integrity note.** The library was rebuilt twice in `build/cir` for the SEC-D2 fixes while some series were still
  running (the validator's vtable-group charge, the constant-leaves budget, the decision-12 scan): none of them is
  on the path of these streams (no virtual bases, no array constants, no bodiless functions), so the curves are
  those of `494414dfd5`; the calibration runs were all made before the first rebuild.

## Calibration against M6.1b, and the host noise

| point | M6.1b | here | miss |
| --- | --- | --- | --- |
| empty blocks, passes, 500/1000/2000/4000 | 0.12/0.99/7.7/59.9 s | 0.124/1.09/8.22/61.87 s | +3 to +10% |
| empty blocks, `--emit=cir`, 5k/10k/20k/40k | 0.4/1.7/8.6/38.8 s | 0.46/1.86/9.13/41.05 s | +6 to +15% |
| real ladder, 1000/2000/4000 rungs | 0.63/4.9/43 s | 0.71/6.03/59.65 s (and 6.13/53.7, 6.08/57.6) | +13%, +23..25%, +25..39% |

**Flag: the real ladder is over the 25% bar at 4,000 rungs, and the host is noisy.** The same 4,000-rung stream
took 59.7, 53.7 and 57.6 s in the calibration, 30.0 to 44.5 s in an old-library/new-library A/B (load 70 to 114),
and 27.6 s in the series (load 8). All of them are CPU-bound (CPU time equals wall time), so the difference is the
speed of the core the process got, up to 2x on this shared host, not waiting. The library of `20c0f60e98` (the
commit M6.1b measured) and HEAD give the same times on the same stream (4,000 rungs: old 30.0 and 43.6 s, HEAD 37.3
and 44.5 s, run alternately), so the library did not move. Treat every time below as plus or minus 50%; the shapes
(the ratio per doubling) are the robust result. Whether the rest of the difference is the host or the stream (the
front end here is built from the tree at `494414dfd5`, M6.1b's from `20c0f60e98`) is left to M6.1d: it measures the
bracket count of the 4,000-rung stream and the minimum and maximum of N runs.

## Shapes

Bracket depth of legitimate code (M6.1b, `a_scope_event::bracket_depth`): C corpus 22, C++ corpus 23. Wall time
ratio per doubling of N (a pure power law N^k gives 2^k: 2 linear, 4 quadratic, 8 cubic):


### Summary: wall time ratio per doubling, and the largest size that finished in 600 s

| series | ratios of wall time at successive sizes | largest finished | stage with most time there | RSS MiB there |
|---|---|---|---|---|
| blocks_empty llvm | 6.1 7.5 7.6 | 8000 (472 s) | cir_passes 472 s | 46 |
| blocks_empty cir | 3.2 4.5 4.5 2.7 | 64000 (106 s) | unaccounted 98 s | 9894 |
| nested_blocks | 2.6 3.7 7.0 6.5 4.2 | 32000 (184 s) | verify 64 s | 196 |
| elseif | 3.7 2.0 8.6 7.0 4.9 | 32000 (326 s) | verify 174 s | 249 |
| loops | 4.2 3.7 4.2 4.6 4.2 | 32000 (321 s) | lower 249 s | 214 |
| switch | 1.0 2.0 2.8 1.0 1.9 2.1 | 64000 (2 s) | lower 1 s | 272 |
| cxx_blocks | 3.5 6.1 5.5 4.4 | 16000 (467 s) | lower 228 s | 204 |
| cxx_cond_chain | 2.6 3.4 6.4 9.0 | 16000 (204 s) | verify 106 s | 317 |
| real_elseif | 4.3 7.4 4.7 4.3 | 16000 (561 s) | lower 224 s | 255 |
| real_blocks | 2.0 3.0 5.4 7.2 4.5 4.0 | 64000 (423 s) | verify 219 s | 359 |

## Tables

### Calibration (blocks_empty, `--emit=llvm`; M6.1b: passes 0.12/0.99/7.7/59.9 s)

| kind | N | emit | rc | wall s | RSS MiB | validate | emit | verify | passes | lower | unacc. | load | note |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| blocks_empty | 500 | llvm | 0 | 0.15 | 38 | 0.01 | 0.00 | 0.00 | 0.12 | 0.00 | 0.02 | 26-26 |  |
| blocks_empty | 1000 | llvm | 0 | 1.16 | 38 | 0.01 | 0.01 | 0.00 | 1.09 | 0.00 | 0.05 | 26-25 |  |
| blocks_empty | 2000 | llvm | 0 | 8.29 | 41 | 0.01 | 0.00 | 0.00 | 8.22 | 0.00 | 0.05 | 25-23 |  |
| blocks_empty | 4000 | llvm | 0 | 61.94 | 42 | 0.01 | 0.01 | 0.00 | 61.87 | 0.00 | 0.05 | 23-13 |  |

### Calibration (blocks_empty, `--emit=cir`; M6.1b: 0.4/1.7/8.6/38.8 s at 5k/10k/20k/40k)

| kind | N | emit | rc | wall s | RSS MiB | validate | emit | verify | passes | lower | unacc. | load | note |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| blocks_empty | 5000 | cir | 0 | 0.46 | 115 | 0.01 | 0.00 | 0.00 | 0.00 | 0.00 | 0.38 | 13-13 |  |
| blocks_empty | 10000 | cir | 0 | 1.86 | 353 | 0.01 | 0.01 | 0.00 | 0.00 | 0.00 | 1.56 | 13-13 |  |
| blocks_empty | 20000 | cir | 0 | 9.13 | 1284 | 0.01 | 0.02 | 0.01 | 0.00 | 0.00 | 7.80 | 13-13 |  |
| blocks_empty | 40000 | cir | 0 | 41.05 | 4978 | 0.02 | 0.03 | 0.02 | 0.00 | 0.00 | 35.51 | 13-12 |  |

### Calibration (real else-if ladder; M6.1b: 0.63/4.9/43 s at 1000/2000/4000)

| kind | N | emit | rc | wall s | RSS MiB | validate | emit | verify | passes | lower | unacc. | load | note |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| real_elseif | 250 | llvm | 0 | 0.10 | 42 | 0.01 | 0.00 | 0.02 | 0.02 | 0.03 | 0.03 | 12-12 |  |
| real_elseif | 1000 | llvm | 0 | 0.71 | 52 | 0.01 | 0.01 | 0.23 | 0.16 | 0.26 | 0.03 | 12-12 |  |
| real_elseif | 2000 | llvm | 0 | 6.03 | 65 | 0.02 | 0.02 | 0.76 | 0.67 | 4.49 | 0.05 | 12-12 |  |
| real_elseif | 4000 | llvm | 0 | 59.65 | 89 | 0.02 | 0.03 | 16.63 | 13.93 | 28.95 | 0.06 | 12-12 |  |
| real_elseif | 2000 | llvm | 0 | 6.13 | 63 | 0.02 | 0.03 | 0.81 | 0.70 | 4.45 | 0.08 | 11-12 |  |
| real_elseif | 4000 | llvm | 0 | 53.66 | 90 | 0.03 | 0.05 | 14.30 | 12.41 | 26.74 | 0.10 | 12-15 |  |
| real_elseif | 2000 | llvm | 0 | 6.08 | 65 | 0.01 | 0.01 | 0.74 | 0.63 | 4.59 | 0.07 | 15-15 |  |
| real_elseif | 4000 | llvm | 0 | 57.60 | 90 | 0.02 | 0.03 | 16.38 | 12.71 | 28.35 | 0.08 | 15-12 |  |

### A/B, same stream, library of `20c0f60e98` (abold) against HEAD (abnew), run alternately

| kind | N | emit | rc | wall s | RSS MiB | validate | emit | verify | passes | lower | unacc. | load | note |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| real_elseif | 2000 | llvm | 0 | 4.27 | 63 | 0.01 | 0.02 | 0.76 | 0.51 | 2.90 | 0.04 | 114-114 |  |
| real_elseif | 4000 | llvm | 0 | 30.03 | 88 | 0.01 | 0.02 | 8.07 | 6.76 | 15.09 | 0.04 | 114-110 |  |
| real_elseif | 2000 | llvm | 0 | 4.37 | 64 | 0.01 | 0.01 | 0.80 | 0.52 | 2.93 | 0.07 | 95-93 |  |
| real_elseif | 4000 | llvm | 0 | 43.61 | 90 | 0.01 | 0.03 | 11.88 | 10.58 | 21.00 | 0.06 | 93-82 |  |
| real_elseif | 2000 | llvm | 0 | 3.71 | 65 | 0.01 | 0.01 | 0.61 | 0.50 | 2.51 | 0.07 | 110-109 |  |
| real_elseif | 4000 | llvm | 0 | 37.28 | 90 | 0.01 | 0.02 | 10.12 | 8.81 | 18.20 | 0.06 | 109-95 |  |
| real_elseif | 2000 | llvm | 0 | 4.47 | 64 | 0.01 | 0.01 | 0.58 | 0.51 | 3.31 | 0.03 | 82-81 |  |
| real_elseif | 4000 | llvm | 0 | 44.54 | 91 | 0.01 | 0.02 | 11.90 | 10.62 | 21.88 | 0.07 | 81-68 |  |

### blocks_empty (SEC-1-5 reproducer), `--emit=llvm`

| kind | N | emit | rc | wall s | RSS MiB | validate | emit | verify | passes | lower | unacc. | load | note |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| blocks_empty | 1000 | llvm | 0 | 1.36 | 40 | 0.01 | 0.00 | 0.00 | 1.31 | 0.00 | 0.03 | 8-8 |  |
| blocks_empty | 2000 | llvm | 0 | 8.23 | 41 | 0.01 | 0.01 | 0.00 | 8.19 | 0.00 | 0.02 | 8-8 |  |
| blocks_empty | 4000 | llvm | 0 | 61.85 | 42 | 0.01 | 0.00 | 0.00 | 61.80 | 0.00 | 0.03 | 8-9 |  |
| blocks_empty | 8000 | llvm | 0 | 472 | 46 | 0.00 | 0.00 | 0.00 | 472 | 0.00 | 0.03 | 9-9 |  |
| blocks_empty | 16000 | llvm | 124 | 600 | 44 | nan | nan | nan | nan | nan | nan | 9-14 | TIMEOUT |
| blocks_empty | 32000 | llvm | | | | | | | | | | | skipped (smaller size did not finish) |
| blocks_empty | 64000 | llvm | | | | | | | | | | | skipped (smaller size did not finish) |

### blocks_empty, `--emit=cir`

| kind | N | emit | rc | wall s | RSS MiB | validate | emit | verify | passes | lower | unacc. | load | note |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| blocks_empty | 5000 | cir | 0 | 0.61 | 115 | 0.01 | 0.01 | 0.01 | 0.00 | 0.00 | 0.49 | 8-8 |  |
| blocks_empty | 10000 | cir | 0 | 1.96 | 351 | 0.01 | 0.01 | 0.01 | 0.00 | 0.00 | 1.57 | 8-8 |  |
| blocks_empty | 20000 | cir | 0 | 8.88 | 1283 | 0.02 | 0.03 | 0.01 | 0.00 | 0.00 | 7.86 | 8-8 |  |
| blocks_empty | 40000 | cir | 0 | 39.89 | 4978 | 0.02 | 0.03 | 0.01 | 0.00 | 0.00 | 35.86 | 8-9 |  |
| blocks_empty | 64000 | cir | 0 | 106 | 9894 | 0.01 | 0.04 | 0.02 | 0.00 | 0.00 | 97.81 | 9-10 |  |

### nested_blocks (ecil-stress-gen: a local in each block)

| kind | N | emit | rc | wall s | RSS MiB | validate | emit | verify | passes | lower | unacc. | load | note |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| nested_blocks | 1000 | llvm | 0 | 0.10 | 44 | 0.01 | 0.01 | 0.02 | 0.01 | 0.03 | 0.02 | 8-8 |  |
| nested_blocks | 2000 | llvm | 0 | 0.26 | 49 | 0.01 | 0.01 | 0.06 | 0.06 | 0.09 | 0.03 | 8-8 |  |
| nested_blocks | 4000 | llvm | 0 | 0.96 | 59 | 0.01 | 0.01 | 0.33 | 0.30 | 0.28 | 0.03 | 8-8 |  |
| nested_blocks | 8000 | llvm | 0 | 6.72 | 78 | 0.01 | 0.02 | 2.05 | 1.95 | 2.60 | 0.07 | 8-8 |  |
| nested_blocks | 16000 | llvm | 0 | 43.70 | 116 | 0.02 | 0.05 | 15.31 | 15.04 | 13.19 | 0.05 | 8-9 |  |
| nested_blocks | 32000 | llvm | 0 | 184 | 196 | 0.03 | 0.09 | 63.90 | 63.78 | 55.76 | 0.08 | 9-10 |  |
| nested_blocks | 64000 | llvm | 124 | 600 | 231 | nan | nan | nan | nan | nan | nan | 10-8 | TIMEOUT |

### elseif (synthetic ladder)

| kind | N | emit | rc | wall s | RSS MiB | validate | emit | verify | passes | lower | unacc. | load | note |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| elseif | 1000 | llvm | 0 | 0.15 | 45 | 0.01 | 0.01 | 0.04 | 0.02 | 0.04 | 0.04 | 8-8 |  |
| elseif | 2000 | llvm | 0 | 0.56 | 51 | 0.01 | 0.01 | 0.15 | 0.10 | 0.23 | 0.04 | 8-8 |  |
| elseif | 4000 | llvm | 0 | 1.11 | 64 | 0.01 | 0.03 | 0.45 | 0.17 | 0.39 | 0.05 | 8-8 |  |
| elseif | 8000 | llvm | 0 | 9.58 | 90 | 0.02 | 0.03 | 2.64 | 0.90 | 5.91 | 0.06 | 8-8 |  |
| elseif | 16000 | llvm | 0 | 66.82 | 142 | 0.03 | 0.05 | 32.86 | 10.74 | 22.99 | 0.10 | 8-9 |  |
| elseif | 32000 | llvm | 0 | 326 | 249 | 0.04 | 0.09 | 174 | 57.94 | 93.46 | 0.14 | 9-13 |  |
| elseif | 64000 | llvm | 124 | 600 | 156 | nan | nan | nan | nan | nan | nan | 13-13 | TIMEOUT |

### loops

| kind | N | emit | rc | wall s | RSS MiB | validate | emit | verify | passes | lower | unacc. | load | note |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| loops | 1000 | llvm | 0 | 0.25 | 44 | 0.01 | 0.00 | 0.02 | 0.01 | 0.15 | 0.06 | 8-8 |  |
| loops | 2000 | llvm | 0 | 1.06 | 49 | 0.01 | 0.01 | 0.07 | 0.04 | 0.87 | 0.05 | 8-8 |  |
| loops | 4000 | llvm | 0 | 3.92 | 60 | 0.01 | 0.01 | 0.21 | 0.07 | 3.57 | 0.02 | 8-8 |  |
| loops | 8000 | llvm | 0 | 16.46 | 81 | 0.01 | 0.02 | 0.93 | 0.26 | 15.14 | 0.07 | 8-8 |  |
| loops | 16000 | llvm | 0 | 75.81 | 122 | 0.02 | 0.03 | 11.31 | 2.89 | 61.45 | 0.06 | 8-10 |  |
| loops | 32000 | llvm | 0 | 321 | 214 | 0.03 | 0.06 | 57.49 | 14.42 | 249 | 0.09 | 10-12 |  |
| loops | 64000 | llvm | 124 | 600 | 217 | nan | nan | nan | nan | nan | nan | 12-13 | TIMEOUT |

### switch

| kind | N | emit | rc | wall s | RSS MiB | validate | emit | verify | passes | lower | unacc. | load | note |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| switch | 1000 | llvm | 0 | 0.10 | 42 | 0.01 | 0.01 | 0.00 | 0.01 | 0.04 | 0.03 | 8-8 |  |
| switch | 2000 | llvm | 0 | 0.10 | 47 | 0.01 | 0.01 | 0.00 | 0.01 | 0.04 | 0.03 | 8-8 |  |
| switch | 4000 | llvm | 0 | 0.20 | 52 | 0.01 | 0.01 | 0.01 | 0.02 | 0.09 | 0.04 | 8-8 |  |
| switch | 8000 | llvm | 0 | 0.56 | 66 | 0.01 | 0.03 | 0.02 | 0.05 | 0.35 | 0.06 | 8-8 |  |
| switch | 16000 | llvm | 0 | 0.56 | 95 | 0.02 | 0.05 | 0.02 | 0.05 | 0.30 | 0.09 | 8-8 |  |
| switch | 32000 | llvm | 0 | 1.06 | 153 | 0.03 | 0.09 | 0.03 | 0.09 | 0.64 | 0.09 | 8-8 |  |
| switch | 64000 | llvm | 0 | 2.21 | 272 | 0.04 | 0.19 | 0.06 | 0.18 | 1.40 | 0.16 | 8-8 |  |

### cxx_blocks

| kind | N | emit | rc | wall s | RSS MiB | validate | emit | verify | passes | lower | unacc. | load | note |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| cxx_blocks | 1000 | llvm | 0 | 0.91 | 48 | 0.00 | 0.00 | 0.10 | 0.11 | 0.62 | 0.06 | 8-8 |  |
| cxx_blocks | 2000 | llvm | 0 | 3.16 | 60 | 0.01 | 0.01 | 0.48 | 0.42 | 2.18 | 0.06 | 8-8 |  |
| cxx_blocks | 4000 | llvm | 0 | 19.22 | 79 | 0.01 | 0.03 | 3.15 | 3.57 | 12.38 | 0.05 | 8-9 |  |
| cxx_blocks | 8000 | llvm | 0 | 105 | 121 | 0.02 | 0.04 | 22.25 | 29.59 | 53.45 | 0.07 | 9-10 |  |
| cxx_blocks | 16000 | llvm | 0 | 467 | 204 | 0.03 | 0.07 | 99.65 | 139 | 228 | 0.11 | 10-9 |  |
| cxx_blocks | 32000 | llvm | 124 | 600 | 103 | nan | nan | nan | nan | nan | nan | 9-8 | TIMEOUT |
| cxx_blocks | 64000 | llvm | | | | | | | | | | | skipped (smaller size did not finish) |

### cxx_cond_chain

| kind | N | emit | rc | wall s | RSS MiB | validate | emit | verify | passes | lower | unacc. | load | note |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| cxx_cond_chain | 1000 | llvm | 0 | 0.41 | 55 | 0.01 | 0.01 | 0.08 | 0.05 | 0.17 | 0.05 | 8-8 |  |
| cxx_cond_chain | 2000 | llvm | 0 | 1.06 | 71 | 0.01 | 0.05 | 0.45 | 0.15 | 0.32 | 0.04 | 8-8 |  |
| cxx_cond_chain | 4000 | llvm | 0 | 3.57 | 107 | 0.02 | 0.04 | 1.30 | 0.60 | 1.50 | 0.06 | 8-8 |  |
| cxx_cond_chain | 8000 | llvm | 0 | 22.83 | 177 | 0.03 | 0.09 | 8.72 | 3.46 | 10.34 | 0.10 | 8-9 |  |
| cxx_cond_chain | 16000 | llvm | 0 | 204 | 317 | 0.04 | 0.19 | 106 | 42.61 | 55.26 | 0.21 | 9-10 |  |
| cxx_cond_chain | 32000 | llvm | 124 | 600 | 164 | nan | nan | nan | nan | nan | nan | 10-8 | TIMEOUT |
| cxx_cond_chain | 64000 | llvm | | | | | | | | | | | skipped (smaller size did not finish) |

### real front-end else-if ladder (3N+1 brackets)

| kind | N | emit | rc | wall s | RSS MiB | validate | emit | verify | passes | lower | unacc. | load | note |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| real_elseif | 1000 | llvm | 0 | 0.86 | 52 | 0.01 | 0.01 | 0.18 | 0.20 | 0.40 | 0.03 | 8-8 |  |
| real_elseif | 2000 | llvm | 0 | 3.72 | 64 | 0.01 | 0.01 | 0.72 | 0.62 | 2.32 | 0.02 | 8-8 |  |
| real_elseif | 4000 | llvm | 0 | 27.59 | 92 | 0.02 | 0.03 | 8.14 | 6.51 | 12.80 | 0.07 | 8-9 |  |
| real_elseif | 8000 | llvm | 0 | 130 | 147 | 0.03 | 0.05 | 41.84 | 34.26 | 53.85 | 0.09 | 9-10 |  |
| real_elseif | 16000 | llvm | 0 | 561 | 255 | 0.03 | 0.08 | 182 | 155 | 224 | 0.12 | 10-8 |  |
| real_elseif | 32000 | llvm | 124 | 600 | 143 | nan | nan | nan | nan | nan | nan | 8-2 | TIMEOUT |
| real_elseif | 64000 | llvm | | | | | | | | | | | skipped (smaller size did not finish) |

### real front-end nested blocks

| kind | N | emit | rc | wall s | RSS MiB | validate | emit | verify | passes | lower | unacc. | load | note |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| real_blocks | 1000 | llvm | 0 | 0.10 | 42 | 0.01 | 0.00 | 0.02 | 0.01 | 0.03 | 0.04 | 10-10 |  |
| real_blocks | 2000 | llvm | 0 | 0.20 | 49 | 0.01 | 0.01 | 0.06 | 0.04 | 0.07 | 0.02 | 10-10 |  |
| real_blocks | 4000 | llvm | 0 | 0.60 | 59 | 0.01 | 0.02 | 0.21 | 0.12 | 0.21 | 0.03 | 10-10 |  |
| real_blocks | 8000 | llvm | 0 | 3.21 | 78 | 0.01 | 0.02 | 1.35 | 0.70 | 1.03 | 0.07 | 10-10 |  |
| real_blocks | 16000 | llvm | 0 | 23.18 | 118 | 0.02 | 0.03 | 11.73 | 5.58 | 5.71 | 0.07 | 10-10 |  |
| real_blocks | 32000 | llvm | 0 | 105 | 201 | 0.03 | 0.06 | 54.58 | 27.25 | 23.20 | 0.06 | 8-8 |  |
| real_blocks | 64000 | llvm | 0 | 423 | 359 | 0.04 | 0.09 | 219 | 109 | 94.81 | 0.13 | 8-11 |  |


## Where the time goes

- **`blocks_empty`, `--emit=llvm`: cubic, all in the CIR passes.** 99.9% is `CIRCanonicalize`'s
  `applyOpPatternsGreedily`, whose driver calls `findCommonAncestor` on the list of every `cir.scope`
  (`findAncestorOpInRegion` N(N+1)/2 times, each walking the nesting). 8,000 blocks take 472 s and 16,000 do not
  finish in 600 s; nothing else of the pipeline is visible (verify 0.00 s, lower 0.00 s). It is not our code and
  not patchable at the pin; D1 (no `cir.scope` for a block without cleanups) removes its input.
- **`blocks_empty`, `--emit=cir`: quadratic in time and in memory, in module destruction.** The `unacc.` column is
  92% of the wall time at 64,000 (98 of 106 s): `Operation::~Operation` re-walks the subtree at every level
  (`dropAllReferences`; M6.1b's callgrind: 90%). The memory is quadratic too (115, 351, 1283, 4978 and 9894 MiB
  at 5k, 10k, 20k, 40k, 64k): a deeper stream is bounded by RAM before it is bounded by time. This is D2's
  target.
- **The ladders (`elseif`, `real_elseif`) and the nested blocks that hold locals: verify, passes and lower are
  each quadratic to cubic** (ratios 4 to 9 per doubling), with no single dominant stage: at 16,000 `real_elseif`
  has verify 182 s, passes 155 s, lower 224 s. They are upstream's (the verifier's and the lowering's own
  superlinear costs on deeply nested regions); only the cap bounds them. The front-end ladder costs about 3 times
  more than the synthetic `elseif` of the same N because of its 3 brackets per rung.
- **`loops`: the lowering dominates** (249 of 321 s at 32,000), quadratic (ratios 3.7 to 4.6).
- **`cxx_blocks` and `cxx_cond_chain`** (cleanups and conditional cleanup flags): superlinear in every stage;
  `cxx_cond_chain` verify takes 106 of 204 s at 16,000.
- **`switch` is linear** (2.2 s at 64,000 cases, RSS 272 MiB): its nesting depth is 1.
- **`real_blocks` (a front-end block nest without locals) is much cheaper than `blocks_empty`**: 16,000 deep in
  23 s, 64,000 in 423 s (verify 219 s, passes 109 s, lower 95 s; passes is quadratic here, not cubic). Why the
  front end's blocks do not hit the cubic pass was not investigated (D1's spike should look at what the writer's
  block stream becomes in CIR before the passes). So the SEC-1-5 reproducer is a hand-made stream; valid source
  reaches the quadratic stages through ladders and cleanups.
- **Validation and emission are not the cost:** decode plus validate is under 0.05 s and emit under 0.2 s at every
  size here (the M6.1b walks are linear).
- **Memory:** every `--emit=llvm` run stays under 360 MiB (the largest: `real_blocks` 64,000, 359 MiB); only
  `--emit=cir` of nested empty scopes is memory-bound (above).

## What a depth cap has to bound (for M6.1d)

Each kind stops at a different depth within 600 s on this host (plus or minus 50%): `blocks_empty` between 4,000
and 8,000 deep (cubic), `cxx_blocks` between 16,000 (467 s) and 32,000, `cxx_cond_chain` between 16,000 (204 s)
and 32,000, `real_elseif` between 8,000 (130 s) and 16,000 rungs (24,000 to 48,000 brackets, 561 s), `nested_blocks`,
`elseif` and `loops` between 32,000 (184 to 326 s) and 64,000, `real_blocks` finishes at 64,000 (423 s) and
`switch` at any size here. A cap of 16,384 brackets, M6.1b's candidate, would leave `cxx_blocks` at 467 s, `loops`
at 76 s, `elseif` at 67 s and `nested_blocks` at 44 s on this host, and `blocks_empty` over 600 s: no cap alone
bounds the time of every kind, which is why D1 (no empty scope) and the other fixes come first. The writer's 20,000
rung ladder is 60,001 brackets deep (`real_elseif` 20,000 would take about 15 minutes by these curves).


---

# After D1, C, the array lowering and D2 (M6.1d, 2026-11-28)

The same kinds re-measured on the M6.1d library, for comparison with the tables above. What changed: no `cir.scope`
for an empty block (D1, route A: an empty scope is erased at its `BLOCK_END`); a sentinel function, private
and first in the module, with a dead constant, load, select, ternary and switch (route C, its final form: it ends
the ancestor climb of `CIRCanonicalize` and of `CIRSimplify` from the first listed op of the module, wherever
the nests are, function bodies and global initializers alike; it is removed after the passes); `cir.array.ctor` and `cir.array.dtor` lowered before the pipeline by moving their bodies instead of cloning
them (`array_lower.cpp`); non-recursive module destruction (D2, `erase_tree.cpp`); a work estimate that turns
CIRSimplify off for a module above 2e9 units at -O2 (the guard); the validator counts a `THROW` as a bracket and every active cleanup too (SEC-D3-3: the counted depth is open
brackets + open THROWs + active cleanups, K1).
The default `max_depth` is 4,096 (`ECIL_MAX_DEPTH_DEFAULT`; decision 63).

## Method

- **Host and builds.** clang4 as above, `ulimit -s 256`, nice 10, 24 GiB, one container per job pinned to one idle
  physical core (two hardware threads), `--network none`, 600 s kill (X). The -O0 table is frozen build c (D1, C, array
  lowering, P1, P2, P-16); the -O2 table is frozen build d (c plus the guard); the `real_*` rows are frozen c (-O0) and
  f (-O2), and every cap row is a final build (f: D2, the THROW counting and the load sentinel; g to j: the sentinel
  function, the cleanup counting, the switch/ternary/select sentinel ops; no cap row changed with them except where a row says so). Binaries are copies; the
  timings in the cap rows are five pinned runs, minimum to maximum. The two size ladders are one run per cell
  (`depth-curves.py`, the committed runner, `scripts/depth-curves.py`).
- **Kinds.** `ecil-stress-gen.py` kinds (`blocks_empty` is `gen-deep-blocks.py`'s shape), and the real front-end
  streams `real_*`; the `+pack` suffix is a 200 KB stream of independent copies of the same nest function.
- **Columns.** As before, `--stats` stage times; `obj` instead of `llvm` because the whole back end is the cost.

## Effect of each change

| change | before | after |
|---|---|---|
| D1 `blocks_empty` (SEC-1-5), `--emit=obj` -O0 | 4,000 deep 61.8 s; 8,000 and up cubic (472 s) | 4,000 deep 0.05 s; 262,144 deep 0.36 s, RSS 210 MiB |
| D1 `real_blocks` (front-end nest) | 8,000 deep 2.96..3.36 s | 2.81..3.51 s: unchanged (the writer's blocks were never empty scopes) |
| D1 `nested_blocks` (a local in each) | 8,000 deep 6.11..6.76 s | 6.11..6.16 s: unchanged |
| route C, bottom-op nest (`bottom_op`) | cubic in the CIR passes without the sentinel (P0 spike) | 4,096: 0.40 s; 65,536: 108.7 s (quadratic, ratio 4.0) |
| array lowering, `cxx_array_nest` -O0, 250/500/1,000 deep | 1.14 / 10.0 / 146 s | 0.07 / 0.21 / 0.88 s |
| D2, `--emit=cir`, `for_nest` 16,384 | destroy 57.2 s, RSS 7.8 GiB | destroy 0.3 s |
| D2, `--emit=obj` | never the cost: at most 26 ms | unchanged: at most 0.12 s at a packed cap (`cxx_array_nest`) |

Nothing else moved: `cxx_blocks`, `cxx_cond_chain`, `real_elseif`, `real_blocks` keep their superlinear verify,
passes and lowering stages (ratios 4 to 9 per doubling); those are upstream's, bounded only by the cap.

### After, `--emit=obj` -O0, wall s (one run per cell; X = killed at 600 s, - = not run)

| kind | 2,048 | 4,096 | 8,192 | 16,384 | 32,768 | 65,536 | 131,072 | 262,144 | largest finished |
|---|---|---|---|---|---|---|---|---|---|
| agg_init | 0.46 | 1.81 | 7.73 | 33.41 | 149.96 | X | - | - | 32,768 |
| blocks_empty | 0.06 | 0.05 | 0.05 | 0.05 | 0.05 | 0.10 | 0.15 | 0.36 | 262,144 |
| bottom_op | 0.16 | 0.40 | 1.56 | 6.62 | 27.39 | 108.69 | X | - | 65,536 |
| cxx_array_nest | 3.77 | 19.97 | 119.05 | X | - | - | - | - | 8,192 |
| cxx_blocks | 3.37 | 20.25 | 113.78 | X | - | - | - | - | 8,192 |
| cxx_cond_chain | 0.96 | 4.01 | 24.63 | 220.59 | X | - | - | - | 16,384 |
| do_nest | 0.67 | 2.86 | 12.29 | 53.19 | 232.79 | X | - | - | 32,768 |
| for_nest | 1.86 | 10.13 | 52.32 | 223.57 | X | - | - | - | 16,384 |
| if_nest | 0.26 | 0.71 | 5.02 | 32.91 | 135.68 | X | - | - | 32,768 |
| init_deep | 1.56 | 6.32 | 25.33 | 104.16 | X | - | - | - | 16,384 |
| land | 0.36 | 1.56 | 7.33 | 37.63 | 171.31 | X | - | - | 32,768 |
| mixed | 1.01 | 4.72 | 26.14 | 127.84 | X | - | - | - | 16,384 |
| nested_blocks | 0.31 | 0.86 | 8.79 | 42.95 | 192.69 | X | - | - | 32,768 |
| real_blocks | 0.21 | 0.65 | 3.36 | 23.73 | 110.28 | X | - | - | 32,768 |
| real_cxx_blocks | 7.53 | 36.67 | 195.17 | X | - | - | - | - | 8,192 |
| real_elseif | 3.92 | 30.21 | 147.27 | X | - | - | - | - | 8,192 |
| real_loops | 3.71 | 20.48 | 91.74 | X | - | - | - | - | 8,192 |
| real_try | 4.87 | 20.47 | 120.79 | X | - | - | - | - | 8,192 |
| switch_nest | 1.41 | 6.98 | 28.64 | 130.74 | X | - | - | - | 16,384 |
| ternary | 0.46 | 2.71 | 10.64 | 71.34 | X | - | - | - | 16,384 |
| throws | 9.84 | 44.25 | 207.52 | X | - | - | - | - | 8,192 |

### After, `--emit=obj` -O2, wall s (same; LLVM's own optimizer is part of the time)

| kind | 2,048 | 4,096 | 8,192 | 16,384 | 32,768 | 65,536 | 131,072 | 262,144 | largest finished |
|---|---|---|---|---|---|---|---|---|---|
| agg_init | 0.81 | 3.86 | 16.05 | 70.65 | X | - | - | - | 16,384 |
| blocks_empty | 0.06 | 0.05 | 0.05 | 0.05 | 0.05 | 0.10 | 0.15 | 0.30 | 262,144 |
| bottom_op | 0.16 | 0.45 | 1.81 | 7.02 | 27.30 | 107.60 | X | - | 65,536 |
| cxx_array_nest | X | - | - | - | - | - | - | - | - |
| cxx_blocks | 3.52 | 21.48 | 118.37 | X | - | - | - | - | 8,192 |
| cxx_cond_chain | 6.92 | 55.00 | X | - | - | - | - | - | 4,096 |
| do_nest | 0.66 | 2.86 | 12.19 | 51.19 | 244.35 | X | - | - | 32,768 |
| for_nest | 2.01 | 9.68 | 45.19 | 203.83 | X | - | - | - | 16,384 |
| if_nest | 0.36 | 1.11 | 7.33 | 44.23 | 213.02 | X | - | - | 32,768 |
| init_deep | 1.96 | 7.42 | 26.24 | 108.45 | X | - | - | - | 16,384 |
| land | 1.46 | 6.92 | 31.71 | 185.90 | X | - | - | - | 16,384 |
| mixed | 6.63 | 4.52 | 23.90 | 123.31 | X | - | - | - | 16,384 |
| nested_blocks | 0.27 | 0.85 | 7.67 | 43.51 | 184.43 | X | - | - | 32,768 |
| real_blocks | 0.26 | 0.75 | 4.66 | 31.67 | 136.76 | X | - | - | 32,768 |
| real_cxx_blocks | 7.99 | 41.96 | 249.31 | X | - | - | - | - | 8,192 |
| real_elseif | 4.67 | 36.74 | 224.06 | X | - | - | - | - | 8,192 |
| real_loops | 3.82 | 23.14 | 103.56 | X | - | - | - | - | 8,192 |
| real_try | 5.02 | 21.68 | 180.34 | X | - | - | - | - | 8,192 |
| switch_nest | 1.41 | 6.87 | 28.58 | 132.44 | X | - | - | - | 16,384 |
| ternary | 1.26 | 6.52 | 29.17 | 164.47 | X | - | - | - | 16,384 |
| throws | 32.47 | 209.39 | X | - | - | - | - | - | 4,096 |

Ratios per doubling are 4 to 6 for nearly every kind (quadratic), 7 to 10 only in short ranges (`if_nest`,
`nested_blocks`, `real_elseif`). `cxx_array_nest` and `throws` are the steepest at their cap: 5 to 6 per doubling.

## The cap table: a 200 KB stream of nests at depth 4,096 (5 pinned runs, final build)

The rule of decision 63: a stream of at most 200 KB made of nests at the cap finishes within 300 s. Every kind
passes at 4,096 (counted depth; `tries`, `mixed7` and `throws` at 4,095 plus the catch or THROW bracket). The wall times
are minimum to maximum; the CIR passes are the CIR-to-CIR stage at -O2 (the rest of the -O2 time is LLVM's).

| kind | packed 200 KB: nests x bytes | -O0 wall s | RSS MiB | -O2 wall s | CIR passes -O2 s | destroy ms |
|---|---|---|---|---|---|---|
| blocks_empty | 24 x 8216 | 0.10..0.11 | 48 | 0.10..0.15 | 0.000 | 1 |
| nested_blocks | 2 x 89053 | 1.91..1.96 | 81 | 1.91..2.06 | 0.696 | 8 |
| ternary | 2 x 81202 | 4.36..4.87 | 116 | 11.52..12.63 | 0.487 | 29 |
| land | 7 x 28726 | 10.48..10.88 | 206 | 42.02..45.08 | 1.516 | 103 |
| agg_init | 3 x 32623 | 3.66..4.92 | 79 | 8.67..8.77 | 0.444 | 11 |
| init_deep | 2941 x 25 | 7.72..7.82 | 71 | 8.37..8.57 | 0.009 | 6 |
| cxx_cond_chain | 1 x 215485 | 4.56..4.76 | 149 | 63.91..75.55 | 0.666 | 38 |
| bottom_op | 24 x 8228 | 11.62..11.72 | 180 | 10.87..11.42 | 5.665 | 72 |
| mixed | 6 x 34120 | 28.70..29.56 | 138 | 28.05..30.77 | 2.406 | 49 |
| throws | 4 x 45074 | 184.47..198.90 | 347 | 190.97..193.23 | 4.989 | 95 |
| for_nest | 7 x 28715 | 73.18..77.51 | 191 | 72.02..72.78 | 11.214 | 53 |
| cxx_blocks | 1 x 142204 | 20.79..21.14 | 108 | 21.39..21.74 | 3.523 | 11 |
| do_nest | 7 x 28714 | 22.59..23.65 | 145 | 21.89..24.06 | 1.424 | 46 |
| if_nest | 4 x 57010 | 2.91..2.91 | 102 | 4.96..5.37 | 1.290 | 19 |
| switch_nest | 6 x 32819 | 40.38..42.44 | 159 | 39.87..41.43 | 0.626 | 52 |
| cxx_array_nest | 7 x 28730 | 144.54..155.54 | 355 | X>600 | - | 122 |
| elseif | 2 x 101682 | 2.61..2.81 | 96 | 8.16..8.56 | 0.766 | 9 |
| loops | 4 x 49203 | 15.47..15.63 | 113 | 16.58..16.83 | 1.049 | 11 |
| tries | 7 x 28701 | 12.72..12.97 | 109 | 12.52..12.87 | 2.074 | 14 |
| mixed7 | 3 x 64742 | 35.35..36.61 | 127 | 40.87..47.53 | 7.151 | 32 |
| cleanup_call (the auditor's call form) | 4 x 45098 | 169.62..188.50 | 372 | 196.82..197.22 | 1.054 | - |
| cxx_temps (4,094) | 1 x 133983 | 8.42..10.92 | 91 | 11.82..12.12 | 0.522 | - |
| cxx_cond_seq (4,094) | 1 x 235955 | 216.61..223.79 | 161 | 507.70..566.57 | 195.194 | 28 |

Since SEC-D3-3 the counted depth includes the active cleanups, which doubles that of `cxx_blocks` and `cxx_cond_chain` and
raises `mixed7` by half (cxx_cond_seq, cxx_temps and cleanup_chain gain 1 per level); the rows of those three kinds above were
measured at the n that gave the old count 4,096, so they are streams over today's cap (conservative; at the cap they are
n = 2,048, 2,047 and 2,730 and cheaper). At counted 8,190 the same kinds took (5 pinned runs, -O0): `cxx_blocks` (4,095 x
1) 20.53..24.49 s, `mixed7` (5,460) 47.57..53.58 s, `cxx_cond_chain` (4,095) 3.86..4.41 s, `cleanup_chain` (8,190 locals,
one nest) 78.06..86.83 s; `cxx_cond_seq` (8,191) was killed at 600 s.

Also at 4,096 (200 KB, one stream): `cleanup_chain` (6,050 locals, bracket depth 1) 40.1..43.2 s; single front-end
nests `real_cxx_blocks` 4,094 39.8..41.8 s, `real_try` 2,046 5.6..7.1 s, `real_elseif` 1,365 1.2..1.5 s. The full
table with the single-nest columns, the 8,192 and 16,384 packed rows and the per-stage split is in the session notes
(`.tmp/m6/s5/cir-lib-cap-table.md`).

**8,192 fails.** Packed 200 KB at -O0 on a quiet host (load average 1 to 2, nothing else of the project
running, 5 pinned runs): `throws` 429.7..460.3 s and `cxx_array_nest` 383.0..393.5 s, both above 300 s (the earlier
runs beside other jobs were faster, 370..402 s and 324..353 s, so load was not the cause). At 16,384 `for_nest`
(427..479 s), `cxx_blocks`, `cxx_array_nest` and `throws` fail too. 4,096 is the largest power of two for which
every kind passes, with a margin that is 1.3x on the slowest kind: `cxx_cond_seq` (N sequential conditional operands with
cleanups in one full expression, 4,094 of them in one 236 KB nest) takes 216.6..223.8 s at -O0, then `cleanup_call`
169.6..188.5 s and `throws` 184.5..198.9 s (1.5x to 1.6x). `cxx_cond_seq` is quadratic to cubic in the CIR passes (179.5 s of its
-O0 time; callgrind: `CIRCanonicalize`, ancestor climbs through the nested cleanup scopes) because the emitter nests one
cleanup scope per sequential conditional; the fix (reuse the open conditional scope) is the M6.1e item of
`m6_cond_seq_design.md`.

## What -O2 adds (LLVM-side)

The CIR-side cost at -O2 (the CIR-to-CIR passes) is under 12 s for every kind at the cap except `cxx_cond_seq` (195.2 s
of its 507..567 s, above) and the lowering-heavy `cleanup_call`, `cxx_array_nest` and `throws`, whose CIR-side time is in the
lowering and the CIR printing (`cxx_array_nest`, packed 7 x 28,730 B at 4,095, one run with
`--emit=cir-lowered -O2`: 201.3 s wall, CIR passes 84.4 s, RSS 7.8 GiB because the text of the lowered module is printed; the
CIR-side cost is under the 300 s of the rule). LLVM's own pipeline is the rest: it is
not capped by the library (the user's decision of 2026-11-28: -O2 time does not gate the cap; the cost is
documented). Packed -O2 rows over 60 s at 4,096: `cxx_cond_chain` 63.9..75.6 s, `throws` 191..193 s, `for_nest` 72 s,
`cxx_array_nest` killed at 600 s. Real nested `for` loops with an opaque call in the body, source compiled by
the pinned clang and the same source through the front end and `edg-cir`, -O2, one run:

| nested `for` depth | pinned clang `-O2 -c` | edg-cir `-O2` |
|---|---|---|
| 250 | 4.48 s | 4.02 s |
| 500 | 50.5 s | 46.5 s |
| 1,000 | 783 s | 691 s |

Both grow 11 to 15 times per doubling in LLVM's loop passes, so the residue is LLVM's, and the back end is at or
below clang at every depth. The CIR-to-CIR stage is under 1 s on these shapes (`real_loops` 1,365: 0.2 s).

## Type nesting (not bracket depth)

Nested record types with a zero initializer (a global and a local) and a member-chain store use no brackets (bracket
depth 1), so the cap does not bound them. Measured on the final build, one run, equal at -O0 and -O2:

| nested record types | stream | wall s |
|---|---|---|
| 1,000 | - | 0.06 |
| 2,000 | - | 0.15 |
| 4,000 | - | 0.54 |
| 8,000 | 271 KB | 2.40 |

Superlinear (about 4.4 per doubling) but small: a 200 KB stream holds about 6,000 such types and takes about 1.4 s.
The global-only and the local-only stream at 8,000 types take 2.34 s each. It is not counted against the cap.

## The CIRSimplify guard (what it protects)

At -O2 the library sums, over switch, ternary, select and vector-splat ops, the square of the ops around each
(the work estimate W, printed by `--stats`) and skips CIRSimplify above 2e9. W of the pinned units is 0 to 759; a
packed stream just under the threshold costs 16 to 52 s with the pass on and 2 to 4.6 s with it off (`ternary` at 640:
16.0..16.5 against 2.0..2.3 s; `cxx_cond_chain` at 1,024: 24.4 against 4.4 s). The corpus is byte-identical with the
guard on; 0.2% of the corpus streams skip the pass at -O2 in a module-level run.
