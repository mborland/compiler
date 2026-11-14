# P-9: hexadecimal floating literals of three extended types are stored wrong

A front-end defect report for `main`. It is not a CIR defect: the static
assertions below fail in the front end itself, and the reference `cpfe`
prints the same wrong values. The CIR register entry is `security.md` §5,
P-9 (found by cir-writer's M6.1c items W0 and F1, 2026-11-13, on clang4).

Written 2026-11-13. Reproducer: `P-9-hex-float-f32-bf16-literals.cpp`
(beside this file; `--c++23`). With the defect the `hex f32` and `hex bf16`
assertions fail (2 errors). `-DP9_RUN` makes it a run test: the reference
`cpfe` prints `x32=0 xb=0` and exits 1; g++ 15 `-std=c++23` prints
`x32=1.5 xb=1.5` and exits 0.

## Summary

```cpp
static_assert(0x1.8p0f32 == 1.5f32);     // fails: the literal is 0
static_assert(0x1.8p0bf16 == 1.5bf16);   // fails: the literal is 0
_Float16 h = 0x1.ffcp-15f16;             // 0x0200; g++ gives 0x0400
```

1. A hexadecimal floating literal whose suffix makes it `std::float32_t`
   (`f32`, `F32`) or `std::bfloat16_t` (`bf16`, `BF16`) gets the value 0,
   with no diagnostic.
2. A hexadecimal `_Float16` literal that rounds up from the largest
   subnormal to the smallest normal value is stored as `0x0200` (a
   subnormal), not `0x0400`. `0x1.ff8p-15f16` (exactly the largest
   subnormal, `0x03ff`) is right.

The same literals with `f16` (other values), `f64`, `f128`, `f32x`, `f64x`,
`f` or `L` are correct, as are the decimal controls `1.5f32` and `1.5bf16`.

## Evidence

All on clang4 (host value type `__float128`, `HOST_HAS_FLOAT16_TYPE` 1).
"Reference cpfe" is the non-CIR `cpfe-cp` of the `build/gcc-cir` tree run
through `eccp --c++23`; g++ is 15.2.0 with default flags.

- **Item 1:** the reproducer's two assertions fail with the reference cpfe
  (lines 11 and 12; the controls compile); `-DP9_RUN` prints
  `x32=0 xb=0` and exits 1. The uppercase suffixes `F32` and `BF16` fail
  the same way.
- **Item 2:** the reference cpfe and `cpfe-cir` both store `0x0200`.
- **CIR:** before M6.1c, `_Float32 x = 0x1.8p0f32;` was sent as
  `C_FLOAT f32:0x00000000`. Since M6.1c the CIR writer recognizes item 1's
  stored form (below) and diagnoses a constant of those types that reaches
  it. A use the front end folds first (`(float)0x1.8p0bf16` is 0.0f) and
  item 2 (a valid-looking half) are still silent.

## Cause of item 1 (static reading, `src/float_pt.c` at `494414dfd5`)

`store_hex_fp_value` (`:2461-2579`) picks the storage format by kind:
binary16, then `kind == fk_float` as binary32, then `kind_is_binary64`,
then the x87 format, then a binary128 branch taken for any
`is_extended_flt_kind(kind)`. `fk_std_float32` and `fk_std_bfloat16` are
extended kinds but not `fk_float`, so they reach the binary128 branch, and
16 bytes of binary128 are stored. `fetch_host_fp_value` then reads the
first 4 bytes as a `float`; for 1.5 those bytes are zero. On a host whose
`a_host_fp_value` is not 16 bytes the same literals would reach
`unexpected_condition_str("store_hex_fp_value: bad long double size")`
(not run).

The cause of item 2 was not traced; the binary16 branch (`:2504-2510`)
packs the mantissa and the biased exponent separately, so a carry out of
the subnormal mantissa may not reach the exponent.

## Suggested fix

Treat `fk_std_float32` and `fk_std_bfloat16` as binary32 in
`store_hex_fp_value`, as `fk_float` is and as `store_host_fp_value`
already does (`:1365-1366`; a `bfloat16` value is held as binary32), and
propagate a rounding carry from the subnormal range in the binary16
branch. The
reproducer can become a regression test: the static assertions as a
compile test, `-DP9_RUN` as a run test, plus a `0x1.ffcp-15f16` check.

## Related

P-10 (`P-10-bfloat16-and-half-constant-conversions.md`): conversions of
constants to `bfloat16` are not rounded, and narrowing to `_Float16`
rounds twice.
