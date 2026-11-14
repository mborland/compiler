# P-11 to P-13: three more constant conversions the front end folds wrong

A front-end defect report for `main`, found by cir-writer during M6.1c
(F4 and the S1 triage, 2026-11-13, on clang4). The CIR register entries
are `security.md` §5, P-11, P-12 and P-13. Related: P-9 (hex literals)
and P-10 (bfloat16 rounding, half double rounding).

"Reference cpfe" is the non-CIR `cpfe-cp` of the `build/gcc-cir` tree
through `eccp`; g++ is 15.2.0 with default flags. Line numbers are
`src/float_pt.c` at `494414dfd5`.

## P-11: an infinite or out-of-range constant converted to `_Float16` is 0

```c
volatile _Float16 inf = __builtin_inf();    /* 0, warning "does not fit" */
volatile _Float16 big = 1.0e10;             /* 0, warning "does not fit" */
_Float16 h = __builtin_inff();              /* 0, no warning */
```

IEEE conversion gives infinity in all three. `conv_host_fp_to_float16`
(`:1013-1020`, with `HOST_HAS_FLOAT16_TYPE`) sets the error flag for any
magnitude above 65504, infinity included, and the caller then uses 0.

- **Witnesses:** the imported GNU C tests `float16-tg`, `float16-tg-2`
  and `float16-tg-3` fail at run time under CIR at their first check
  (`__builtin_isfinite (inf) != 0`, `__builtin_isinf_sign (inf) != 1`,
  `__builtin_fpclassify (..., inf) != 1`).
- **Configurations:** the IL holds 0. The reference C configuration fails
  the same three tests at run time (`tests/expectations/edg_x86_64/`
  `imported.log`); only the reference C++ back end prints the right values,
  because it re-emits the initializer for the host compiler.

## P-12: a large floating constant converted to `__int128` is wrong

```cpp
__int128 i = (__int128)0x1p126f;   /* wrong bits (float: 0x3fffffea29...) */
```

Folding a `float`, `double`, `long double` or `bfloat16` constant of
2^126 to `__int128` gives a wrong value; the reference cpfe gives the same
value. Witness: the imported GNU C++ test `ext-floating14` fails at check
83 (`cvt<__int128, bfloat16_t>` of 2^126). The cause was not traced.

## P-13: a constant conversion quiets a signaling NaN

`(_Float32)__builtin_nansf("")` is folded to `0x7fe00000` (quiet), while
`__builtin_nansf("")` itself is stored as `0x7fa00000`; g++'s folded value
was not recorded. Proposed severity Low: IEEE 754 makes a format-changing
conversion quiet a signaling NaN, but this conversion is between two types
of the same format. The CIR writer now sends
the front end's bytes for a signaling NaN it is given (M6.1c), so the
builtin itself is right; only the folded conversion quiets it.

## Suggested fixes

- **P-11:** treat an infinite source as infinity, and an overflow as
  infinity of the right sign (round-to-nearest), not as an error. The
  "does not fit" warning should stay only where the language asks for one.
- **P-12:** compare the folding of float to 128-bit integers with the
  64-bit path, near 2^63 to 2^127.
- **P-13:** keep the bits when the source and target formats are the same.

Each witness can become a regression test (the imported tests already
exist; P-13 needs a static check of the bits).
