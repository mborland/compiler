# P-10: conversions of constants to `bfloat16` and `_Float16`

A front-end defect report for `main`. It is not a CIR defect: the values
below are folded by the front end, and the reference `cpfe` prints the
same ones. The CIR register entry is `security.md` §5, P-10 (found by
cir-writer's M6.1c probes, 2026-11-13, on clang4).

Written 2026-11-13. Evidence: clang4; "reference cpfe" is the non-CIR
`cpfe-cp` of the `build/gcc-cir` tree through `eccp --c++23`, linked with
g++; g++ is 15.2.0 with default flags; run time means the same expression
on `volatile` operands. `bf` is `__bf16` (`std::bfloat16_t`).

## Summary

1. **A constant converted to `bfloat16`, or stored in a `bfloat16`
   object, is not rounded to bfloat16.** The front end holds a `bfloat16`
   value as binary32 and never rounds it to 8 significant bits, so an
   expression that converts a constant to `bfloat16`, or reads a
   `constexpr` variable initialized from one, and then leaves the type (a
   cast to an integer or `float`, a comparison) folds from the unrounded
   value. No diagnostic.

   | Expression | g++ (constant) | Front end (constant) | Run time (g++ and CIR) |
   | --- | --- | --- | --- |
   | `(int)(bf)1002` | 1000 | 1002 | 1000 |
   | `(int)(bf)257` | 256 | 257 | 256 |
   | `(int)(bf)1002.0f` | 1000 | 1002 | 1000 |
   | `(float)(bf)1.1f` | 1.1015625 | 1.10000002 | 1.1015625 |
   | `(bf)1.1f == 1.1f` | 0 | 1 | 0 |

   Initialization rounds in g++ too: with `constexpr __bf16 a1 =
   257.0bf16;`, `(float)a1` is 256 in g++ and 257 in the front end, and
   `constexpr __bf16 x = 1.00390625bf16;` makes `x == 1.0bf16` true in g++
   and false in the front end (also in `if constexpr`). Only a `bf16`
   *literal used directly* keeps more precision in g++ as well
   (`257.0bf16 == 256.0bf16` is false in both; `(int)257.0bf16` is 257 in
   both and 256 at run time): the excess-precision rules allow that for a
   literal, not after a cast or an initialization ([expr.pre] and its
   footnote: the cast and assignment operators must still perform their
   conversions).

2. **Narrowing a wider constant to `_Float16` rounds twice.**
   `conv_host_fp_to_float16` (`src/float_pt.c:1008-1030`, the path without
   SoftFloat) converts to binary32 first and then to half, so a value just
   above a half tie can round down: `(_Float16)1.00048828126` and
   `(_Float16)1.00048828126f128` give `0x3c00`; g++ gives `0x3c01`. A
   decimal `f16` literal is read once from the decimal and is right
   (`1.00048828126f16` is `0x3c01`; g++ gives `0x3c00` by default and
   `0x3c01` with `-mavx512fp16`).

## Cause (static reading, `src/float_pt.c` at `494414dfd5`)

- Item 1: `store_host_fp_value` (`:1365-1373`) stores `fk_std_bfloat16`
  through `conv_host_fp_to_float`, a binary32 conversion ("although
  std::bfloat16 is a 16-bit type, it is internally represented as a
  float"); nothing rounds to bfloat16 precision afterwards.
- Item 2: `conv_host_fp_to_float16` calls `conv_host_fp_to_float` and then
  converts the `float` to `EDG_float16_t`.

## Suggested fix

Round to bfloat16 precision (nearest-even; a NaN stays a NaN) when a
value is converted to `fk_std_bfloat16` or initializes a `bfloat16`
object, keeping the binary32 container; a literal used directly may keep
its binary32 value, as in g++. Convert a wider host value to `_Float16`
directly (or with round-to-odd into binary32 first, which makes the second
rounding exact).

## CIR

The CIR writer encodes a `bfloat16` constant by rounding the stored
binary32 to nearest even (M6.1c), which matches g++ for every literal and
exact value probed (21 values, including ties, carries, overflow, NaNs, -0
and subnormals). It cannot see item 1's folded results (they are already
integers or booleans) or item 2's double rounding (the stored half is a
valid value), so both stay silent in CIR as in every configuration.
