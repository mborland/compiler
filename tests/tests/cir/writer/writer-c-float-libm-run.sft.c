//type:rp
//options:--c23 --gcc --gnu_version=150000 --no_warnings:--c23 --gcc --gnu_version=150000 --no_warnings -O2
//use_system_includes: true
//require:BACK_END_TYPE 3
/* The suffixed libm builtins run (M6.2, L1).  Each f16 function that the
   writer computes in float is compared, for all 65536 half-precision values,
   with the same function computed in double and rounded to half (exact for the
   functions that are exact in float; for sqrt double rounding is innocuous
   with 53 bits): the bit patterns must be equal, except that any NaN equals
   any NaN.  The f128, f64x, f32x, f32 and f64 forms are checked on values
   with exact answers. */
#include <stdio.h>
#include <string.h>

typedef union { _Float16 h; unsigned short u; } half_bits;

static int same(_Float16 a, _Float16 b)
{
  half_bits x, y;

  x.h = a;
  y.h = b;
  return (a != a && b != b) || x.u == y.u;
}

#define CHECK1(name, expr_h, expr_d)                                    \
  static int check_##name(void)                                         \
  {                                                                     \
    int bad = 0;                                                        \
    unsigned int i;                                                     \
    for (i = 0; i < 65536; i++) {                                       \
      half_bits v;                                                      \
      volatile _Float16 vol;                                            \
      _Float16 x, got, want;                                            \
      v.u = (unsigned short)i;                                          \
      vol = v.h;                                                        \
      x = vol;                                                          \
      got = (expr_h);                                                   \
      want = (_Float16)(expr_d);                                        \
      if (!same(got, want)) bad++;                                      \
    }                                                                   \
    return bad;                                                         \
  }

CHECK1(fabs, __builtin_fabsf16(x), __builtin_fabs((double)x))
CHECK1(sqrt, __builtin_sqrtf16(x), __builtin_sqrt((double)x))
CHECK1(floor, __builtin_floorf16(x), __builtin_floor((double)x))
CHECK1(ceil, __builtin_ceilf16(x), __builtin_ceil((double)x))
CHECK1(trunc, __builtin_truncf16(x), __builtin_trunc((double)x))
CHECK1(round, __builtin_roundf16(x), __builtin_round((double)x))
CHECK1(roundeven, __builtin_roundevenf16(x), __builtin_roundeven((double)x))
CHECK1(rint, __builtin_rintf16(x), __builtin_rint((double)x))
CHECK1(nearbyint, __builtin_nearbyintf16(x), __builtin_nearbyint((double)x))

#define CHECK2(name, expr_h, expr_d)                                    \
  static int check_##name(void)                                         \
  {                                                                     \
    int bad = 0;                                                        \
    unsigned int i;                                                     \
    for (i = 0; i < 65536; i += 7) {                                    \
      unsigned int j;                                                   \
      for (j = 0; j < 65536; j += 61) {                                 \
        half_bits v, w;                                                 \
        volatile _Float16 vx, vy;                                       \
        _Float16 x, y, got, want;                                       \
        v.u = (unsigned short)i;                                        \
        w.u = (unsigned short)j;                                        \
        vx = v.h;                                                       \
        vy = w.h;                                                       \
        x = vx;                                                         \
        y = vy;                                                         \
        got = (expr_h);                                                 \
        want = (_Float16)(expr_d);                                      \
        if (!same(got, want)) bad++;                                    \
      }                                                                 \
    }                                                                   \
    return bad;                                                         \
  }

CHECK2(copysign, __builtin_copysignf16(x, y),
       __builtin_copysign((double)x, (double)y))
CHECK2(fmax, __builtin_fmaxf16(x, y), __builtin_fmax((double)x, (double)y))
CHECK2(fmin, __builtin_fminf16(x, y), __builtin_fmin((double)x, (double)y))

/* abs and copysign of a half are bit operations: the result has the pattern of
   the operand without its sign, or with the sign of the other, signaling NaNs
   included (a conversion to float would quiet them).  Patterns are compared,
   not values. */
static int check_bits(void)
{
  int bad = 0;
  unsigned int i;

  for (i = 0; i < 65536; i += 1) {
    half_bits v, a, c, w;
    volatile _Float16 vx, vy;
    unsigned int j = (i * 40503u + 12345u) & 0xFFFFu;

    v.u = (unsigned short)i;
    w.u = (unsigned short)j;
    vx = v.h;
    vy = w.h;
    a.h = __builtin_fabsf16(vx);
    c.h = __builtin_copysignf16(vx, vy);
    if (a.u != (unsigned short)(i & 0x7FFFu)) bad++;
    if (c.u != (unsigned short)((i & 0x7FFFu) | (j & 0x8000u))) bad++;
  }
  return bad;
}

int main(void)
{
  volatile _Float128 q = 4.0f128;
  volatile _Float128 nq = -2.5f128;
  volatile _Float64x x = 7.75f64x;
  volatile _Float32x y = -3.25f32x;
  volatile _Float64 d = 2.0f64;
  volatile _Float32 s = 9.0f32;
  _Float128 frac;
  int e = 0;

  printf("half fabs %d sqrt %d floor %d ceil %d trunc %d\n", check_fabs(),
         check_sqrt(), check_floor(), check_ceil(), check_trunc());
  printf("half round %d roundeven %d rint %d nearbyint %d\n", check_round(),
         check_roundeven(), check_rint(), check_nearbyint());
  printf("half copysign %d fmax %d fmin %d\n", check_copysign(), check_fmax(),
         check_fmin());
  printf("half bit patterns %d\n", check_bits());
  printf("f128 sqrt %d fabs %d\n", __builtin_sqrtf128(q) == 2.0f128,
         __builtin_fabsf128(nq) == 2.5f128);
  frac = __builtin_frexpf128(q, &e);
  printf("f128 frexp %d %d\n", frac == 0.5f128, e);
  printf("f128 fma %d\n", __builtin_fmaf128(q, q, 1.0f128) == 17.0f128);
  printf("f64x floor %d ceil %d\n", __builtin_floorf64x(x) == 7.0f64x,
         __builtin_ceilf64x(x) == 8.0f64x);
  printf("f32x fabs %d\n", __builtin_fabsf32x(y) == 3.25f32x);
  printf("f64 pow %d lrint %ld\n", __builtin_powf64(d, d) == 4.0f64,
         __builtin_lrintf64(d));
  printf("f32 sqrt %d\n", __builtin_sqrtf32(s) == 3.0f32);
  return 0;
}
