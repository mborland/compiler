//type:rp
//options:--g++ --c++23:--g++ --c++23 -O2
//use_system_includes: true
//require:BACK_END_TYPE 3
// The suffixed libm builtins (M6.2, L1): std::sqrt, fabs, floor, frexp, ldexp,
// fma, copysign, lround and llrint of std::float128_t (plain calls of glibc's
// sqrtf128 and the others), nan("1") with its payload, the f32, f32x, f64 and
// f64x forms called by name, and the half-precision functions, which the back
// end computes in float: sqrt against a table, fmax and fmin with a NaN and
// signed zeros.  Self-checking at -O0 and -O2.
#include <cmath>
#include <cstdint>
#include <cstring>
#include <stdfloat>

static bool near(double got, double want, double tol)
{
  double d = got - want;
  return (d < 0 ? -d : d) <= tol;
}

static int quad(void)
{
  int f = 0;
  std::float128_t nine = 9.0f128;
  std::float128_t two = 2.0f128;
  int e = 0;
  std::float128_t m = std::frexp(8.0f128, &e);

  if (std::sqrt(nine) != 3.0f128) f |= 1;
  if (std::fabs(-two) != two) f |= 2;
  if (std::floor(2.75f128) != 2.0f128) f |= 4;
  if (m != 0.5f128 || e != 4) f |= 8;
  if (std::ldexp(3.0f128, 4) != 48.0f128) f |= 16;
  if (std::fma(2.0f128, 3.0f128, 1.0f128) != 7.0f128) f |= 32;
  if (std::copysign(3.0f128, -1.0f128) != -3.0f128) f |= 64;
  if (std::lround(2.5f128) != 3) f |= 128;       /* halves away from zero */
  if (std::llrint(2.5f128) != 2) f |= 256;       /* to even in the default mode */
  if (std::llrint(3.5f128) != 4) f |= 512;
  return f;
}

static int by_name(void)
{
  int f = 0;
  _Float64x fl = __builtin_floorf64x(2.75f64x);
  _Float32x at = __builtin_atan2f32x(1.0f32x, 1.0f32x);
  _Float32 s = __builtin_sinf32(1.5707964f32);
  _Float64 p = __builtin_powf64(2.0f64, 10.0f64);

  if (fl != 2.0f64x) f |= 1;
  if (!near(at, 0.7853981633974483, 1e-12)) f |= 2;
  if (!near(s, 1.0, 1e-6)) f |= 4;
  if (p != 1024.0f64) f |= 8;
  return f;
}

static int payload_nan(void)
{
  int f = 0;
  double d = __builtin_nan("1");
  std::uint64_t bits = 0;
  std::float128_t q = __builtin_nanf128("1");

  std::memcpy(&bits, &d, sizeof bits);
  if (!__builtin_isnan(d)) f |= 1;
  if ((bits & 0x7ff8000000000000ull) != 0x7ff8000000000000ull ||
      (bits & 0x0007ffffffffffffull) != 1)
    f |= 2;                                      /* a quiet NaN, payload 1 */
  if (!__builtin_isnan(q)) f |= 4;
  return f;
}

static int half(void)
{
  int f = 0;
  /* sqrt of a half: the table is the correctly rounded value. */
  static const double inputs[] = {0.0, 1.0, 2.0, 3.0, 4.0, 0.25, 6.25, 100.0,
                                  65504.0, 5.9604644775390625e-08};
  for (unsigned k = 0; k < sizeof inputs / sizeof inputs[0]; ++k) {
    std::float16_t x = (std::float16_t)inputs[k];
    std::float16_t want = (std::float16_t)std::sqrt((double)x);
    if (std::sqrt(x) != want) f |= 1;
  }
  if (std::sqrt((std::float16_t)2.0) != (std::float16_t)1.4140625) f |= 2;

  std::float16_t nan = (std::float16_t)std::nan("");
  std::float16_t one = 1.0f16;
  std::float16_t pz = 0.0f16;
  std::float16_t nz = -0.0f16;

  if (std::fmax(nan, one) != one || std::fmax(one, nan) != one) f |= 4;
  if (std::fmin(nan, one) != one || std::fmin(one, nan) != one) f |= 8;
  if (!std::isnan(std::fmax(nan, nan)) || !std::isnan(std::fmin(nan, nan)))
    f |= 16;
  if (std::fmax(nz, pz) != pz || std::fmin(nz, pz) != pz) f |= 32;  /* == 0 */
  if (!std::signbit(std::fmax(nz, nz)) || std::signbit(std::fmax(pz, pz)))
    f |= 64;
  if (!std::signbit(std::fmin(nz, nz)) || std::signbit(std::fmin(pz, pz)))
    f |= 128;
  return f;
}

int main()
{
  int failures = 0;

  if (quad() != 0) failures |= 1;
  if (by_name() != 0) failures |= 2;
  if (payload_nan() != 0) failures |= 4;
  if (half() != 0) failures |= 8;
  return failures;
}
