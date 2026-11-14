//type:rp
//options:--c++23 --g++ --gnu_version=150000:--c++23 --g++ --gnu_version=150000 -O2
//use_system_includes: true
//require:BACK_END_TYPE 3
// Infinities and NaNs of the extended floating types reach the library as the
// constants g++ 15 gives them: __builtin_huge_val*, __builtin_inf*,
// __builtin_nan*("") and __builtin_nans*("") with the f16, f32, f64, f128,
// f32x, f64x and q suffixes (the front end folds only the plain, f and l
// forms), std::numeric_limits<>::infinity, quiet_NaN and signaling_NaN, and
// the type-generic classification builtins on them.  A NaN with a payload
// ("1") stays diagnosed (writer-cxx-float-builtin-negative).  The expected
// values are the bit patterns of g++ 15.  Not here: a signaling NaN that the
// front end converts to another floating type before the back end sees it (the
// argument conversion of __builtin_nansf("") to _Float32 and of nans("") to
// _Float64: its constant conversion quiets it), and nansf16b, whose stream
// constant is 0x7fa0 but which prints 0x7fe0 at -O0 (a library question).
#include <limits>
#include <stdfloat>

extern "C" int printf(const char *, ...);
extern "C" int puts(const char *);

typedef unsigned long long u64;

static int failures;

static void check16(const char *what, unsigned short v, unsigned expected)
{
  if (v != expected) {
    printf("FAIL %s: %04x, expected %04x\n", what, (unsigned)v, expected);
    ++failures;
  }
}

static void check32(const char *what, unsigned v, unsigned expected)
{
  if (v != expected) {
    printf("FAIL %s: %08x, expected %08x\n", what, v, expected);
    ++failures;
  }
}

static void check64(const char *what, u64 v, u64 expected)
{
  if (v != expected) {
    printf("FAIL %s: %016llx, expected %016llx\n", what, v, expected);
    ++failures;
  }
}

static void check128(const char *what, __float128 v, u64 hi, u64 lo)
{
  u64 w[2];

  __builtin_memcpy(w, &v, 16);
  if (w[0] != lo || w[1] != hi) {
    printf("FAIL %s: %016llx%016llx, expected %016llx%016llx\n", what, w[1],
           w[0], hi, lo);
    ++failures;
  }
}

static void check80(const char *what, long double v, unsigned exponent,
                    u64 mantissa)
{
  u64 m;
  unsigned short e;

  __builtin_memcpy(&m, &v, 8);
  __builtin_memcpy(&e, (char *)&v + 8, 2);
  if (m != mantissa || e != exponent) {
    printf("FAIL %s: %04x%016llx, expected %04x%016llx\n", what, (unsigned)e,
           m, exponent, mantissa);
    ++failures;
  }
}

template <class T> static unsigned short bits16(T v)
{
  unsigned short b;

  __builtin_memcpy(&b, &v, 2);
  return b;
}

static unsigned bits32(_Float32 v)
{
  unsigned b;

  __builtin_memcpy(&b, &v, 4);
  return b;
}

static unsigned plain32(float v)
{
  unsigned b;

  __builtin_memcpy(&b, &v, 4);
  return b;
}

static u64 plain64(double v)
{
  u64 b;

  __builtin_memcpy(&b, &v, 8);
  return b;
}

static u64 bits64(_Float64 v)
{
  u64 b;

  __builtin_memcpy(&b, &v, 8);
  return b;
}

static void run()
{
  check16("huge_valf16", bits16(__builtin_huge_valf16()), 0x7c00);
  check16("inff16", bits16(__builtin_inff16()), 0x7c00);
  check16("-inff16", bits16(-__builtin_inff16()), 0xfc00);
  check16("nanf16", bits16(__builtin_nanf16("")), 0x7e00);
  check16("nansf16", bits16(__builtin_nansf16("")), 0x7d00);
  check80("nansl", __builtin_nansl(""), 0x7fff, 0xa000000000000000ull);
  check32("nansf as float", plain32(__builtin_nansf("")), 0x7fa00000);
  check64("nans as double", plain64(__builtin_nans("")), 0x7ff4000000000000ull);
  check32("huge_valf32", bits32(__builtin_huge_valf32()), 0x7f800000);
  check32("inff32", bits32(__builtin_inff32()), 0x7f800000);
  check32("-inff32", bits32(-__builtin_inff32()), 0xff800000);
  check32("nanf32", bits32(__builtin_nanf32("")), 0x7fc00000);
  check32("nansf32", bits32(__builtin_nansf32("")), 0x7fa00000);
  check64("huge_valf64", bits64(__builtin_huge_valf64()),
          0x7ff0000000000000ull);
  check64("inff64", bits64(__builtin_inff64()), 0x7ff0000000000000ull);
  check64("nanf64", bits64(__builtin_nanf64("")), 0x7ff8000000000000ull);
  check64("nansf64", bits64(__builtin_nansf64("")), 0x7ff4000000000000ull);
  check64("huge_valf32x", bits64(__builtin_huge_valf32x()),
          0x7ff0000000000000ull);
  check64("nansf32x", bits64(__builtin_nansf32x("")), 0x7ff4000000000000ull);
  check128("huge_valf128", __builtin_huge_valf128(), 0x7fff000000000000ull, 0);
  check128("inff128", __builtin_inff128(), 0x7fff000000000000ull, 0);
  check128("-inff128", -__builtin_inff128(), 0xffff000000000000ull, 0);
  check128("nanf128", __builtin_nanf128(""), 0x7fff800000000000ull, 0);
  check128("nansf128", __builtin_nansf128(""), 0x7fff400000000000ull, 0);
  check128("huge_valq", __builtin_huge_valq(), 0x7fff000000000000ull, 0);
  check128("infq", __builtin_infq(), 0x7fff000000000000ull, 0);
  check128("nanq", __builtin_nanq(""), 0x7fff800000000000ull, 0);
  check128("nansq", __builtin_nansq(""), 0x7fff400000000000ull, 0);
  check80("huge_valf64x", __builtin_huge_valf64x(), 0x7fff,
          0x8000000000000000ull);
  check80("inff64x", __builtin_inff64x(), 0x7fff, 0x8000000000000000ull);
  check80("nanf64x", __builtin_nanf64x(""), 0x7fff, 0xc000000000000000ull);
  check80("nansf64x", __builtin_nansf64x(""), 0x7fff, 0xa000000000000000ull);

  check16("limits<_Float16>::infinity",
          bits16(std::numeric_limits<_Float16>::infinity()), 0x7c00);
  check16("limits<_Float16>::quiet_NaN",
          bits16(std::numeric_limits<_Float16>::quiet_NaN()), 0x7e00);
  check16("limits<_Float16>::signaling_NaN",
          bits16(std::numeric_limits<_Float16>::signaling_NaN()), 0x7d00);
  check16("limits<bfloat16_t>::infinity",
          bits16(std::numeric_limits<std::bfloat16_t>::infinity()), 0x7f80);
  check16("limits<bfloat16_t>::quiet_NaN",
          bits16(std::numeric_limits<std::bfloat16_t>::quiet_NaN()), 0x7fc0);
  check32("limits<float32_t>::infinity",
          bits32(std::numeric_limits<std::float32_t>::infinity()),
          0x7f800000);
  check64("limits<float64_t>::quiet_NaN",
          bits64(std::numeric_limits<std::float64_t>::quiet_NaN()),
          0x7ff8000000000000ull);
  check128("limits<_Float128>::infinity",
           std::numeric_limits<_Float128>::infinity(), 0x7fff000000000000ull,
           0);
  check128("limits<_Float128>::quiet_NaN",
           std::numeric_limits<_Float128>::quiet_NaN(), 0x7fff800000000000ull,
           0);
  check128("limits<_Float128>::signaling_NaN",
           std::numeric_limits<_Float128>::signaling_NaN(),
           0x7fff400000000000ull, 0);
}

// The type-generic classification builtins, on values the program holds in
// variables.
template <class T> static void classify(const char *name, T inf, T nan, T one,
                                        T zero, T negzero, T sub)
{
  volatile T vinf = inf, vnan = nan, vone = one, vzero = zero;
  volatile T vnegzero = negzero, vsub = sub;
  int bad = 0;

  if (!__builtin_isinf(vinf) || __builtin_isinf(vone) ||
      __builtin_isinf(vnan)) bad |= 1;
  if (!__builtin_isnan(vnan) || __builtin_isnan(vinf) ||
      __builtin_isnan(vone)) bad |= 2;
  if (!__builtin_isfinite(vone) || __builtin_isfinite(vinf) ||
      __builtin_isfinite(vnan)) bad |= 4;
  if (!__builtin_isnormal(vone) || __builtin_isnormal(vzero) ||
      __builtin_isnormal(vinf) || __builtin_isnormal(vsub)) bad |= 8;
  if (__builtin_signbit(vone) || !__builtin_signbit(vnegzero) ||
      !__builtin_signbit(-vinf)) bad |= 16;
  if (__builtin_fpclassify(0, 1, 4, 3, 2, vnan) != 0 ||
      __builtin_fpclassify(0, 1, 4, 3, 2, vinf) != 1 ||
      __builtin_fpclassify(0, 1, 4, 3, 2, vone) != 4 ||
      __builtin_fpclassify(0, 1, 4, 3, 2, vsub) != 3 ||
      __builtin_fpclassify(0, 1, 4, 3, 2, vzero) != 2) bad |= 32;
  if (bad != 0) {
    printf("FAIL classification of %s: %x\n", name, bad);
    ++failures;
  }
}

static void run_classify()
{
  classify<_Float16>("_Float16", __builtin_inff16(), __builtin_nanf16(""),
                     1.5f16, 0.0f16, -0.0f16, 0x1p-20f16);
  classify<std::bfloat16_t>("bfloat16_t",
                    std::numeric_limits<std::bfloat16_t>::infinity(),
                    std::numeric_limits<std::bfloat16_t>::quiet_NaN(),
                    1.5bf16, 0.0bf16, -0.0bf16, 1.0e-40bf16);
  classify<_Float128>("_Float128", __builtin_inff128(), __builtin_nanf128(""),
                      1.5f128, 0.0f128, -0.0f128, 0x1p-16440f128);
  classify<_Float32>("_Float32", __builtin_inff32(), __builtin_nanf32(""),
                     1.5f32, 0.0f32, -0.0f32, 1.0e-40f32);
}

int main()
{
  run();
  run_classify();
  if (failures == 0) puts("writer-cxx-float-special-bits ok");
  return failures != 0;
}
