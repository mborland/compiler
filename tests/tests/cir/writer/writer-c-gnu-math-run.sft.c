//type:rp
//options:--gcc --gnu_version=150000:--gcc --gnu_version=150000 -O2
//use_system_includes: true
//require:BACK_END_TYPE 3
/* The GNU math builtins that are a libm call, or BUILTIN is_fp_class or
   signbit, run (M6.2, X1); the output is compared with gcc's at -O0 and -O2.
   Values come through volatile variables so that nothing is folded.  (The
   plain signbit, signbitf and signbitl are in writer-c-gnu-math-stream: gcc
   leaves a call of signbitf or signbitl that is not folded.)  gcc also leaves
   a call of pow10, which glibc 2.42 does not export; the output was compared
   with the program built with __builtin_exp10 instead. */
#include <stdio.h>
#include <math.h>

static volatile double dv[] = { 0.0, -0.0, 0.4, 0.5, 1.5, 2.5, -0.4, -0.5,
                                -1.5, -2.5, 1e6 + 0.5, -1e6 - 0.5, 123.999,
                                INFINITY, -INFINITY, NAN };

int main(void)
{
  unsigned i;

  for (i = 0; i < sizeof dv / sizeof dv[0]; i++) {
    double d = dv[i];
    float f = (float)dv[i];
    long double l = (long double)dv[i];

    printf("%2u sign %d %d %d finite %d %d %d\n", i,
           __builtin_signbit(d) != 0, __builtin_signbitf(f) != 0,
           __builtin_signbitl(l) != 0, __builtin_finite(d) != 0,
           __builtin_finitef(f) != 0, __builtin_finitel(l) != 0);
    if (__builtin_finite(d) && d > -1e9 && d < 1e9) {
      printf("   i %d %d %d %d | %d %d %d %d | %d %d\n", __builtin_ifloor(d),
             __builtin_iceil(d), __builtin_irint(d), __builtin_iround(d),
             __builtin_ifloorf(f), __builtin_iceilf(f), __builtin_irintf(f),
             __builtin_iroundf(f), __builtin_ifloorl(l), __builtin_iroundl(l));
      printf("   l %ld %ld %ld %lld | %ld %lld\n", __builtin_lfloor(d),
             __builtin_lceil(d), __builtin_lceilf(f), __builtin_llfloorl(l),
             __builtin_lfloorl(l), __builtin_llceil(d));
    }
  }
  {
    /* NaN, infinities and values out of the range of int and of long: the
       result is unspecified in C, but irint and iround call lrint and lround
       (as gcc does) and the others convert floor or ceil with the hardware
       conversion, so the output is gcc's. */
    static volatile double wild[] = { NAN, INFINITY, -INFINITY, 3e9, -3e9,
                                      2147483647.5, -2147483648.5, 1e20,
                                      -1e20, 9.3e18 };

    for (i = 0; i < sizeof wild / sizeof wild[0]; i++) {
      double d = wild[i];
      float f = (float)wild[i];
      long double l = (long double)wild[i];

      printf("wild %2u i %d %d %d %d | %d %d | %d %d\n", i, __builtin_irint(d),
             __builtin_iround(d), __builtin_irintf(f), __builtin_iroundf(f),
             __builtin_irintl(l), __builtin_iroundl(l), __builtin_ifloor(d),
             __builtin_iceil(d));
      printf("     l %ld %ld %lld %lld\n", __builtin_lfloor(d),
             __builtin_lceil(d), __builtin_llfloor(d), __builtin_llceil(d));
    }
  }
  {
    volatile double e[] = { 0.0, 1.0, 2.0, 3.0, -1.0, 0.5 };

    for (i = 0; i < 6; i++) {
      printf("p10 %.12g %.6g %.15Lg\n", __builtin_pow10(e[i]),
             (double)__builtin_pow10f((float)e[i]),
             __builtin_pow10l((long double)e[i]));
    }
  }
  return 0;
}
