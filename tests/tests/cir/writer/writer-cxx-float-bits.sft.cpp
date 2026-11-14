//type:rp
//options:--c++23 --g++ --gnu_version=150000:--c++23 --g++ --gnu_version=150000 -O2
//use_system_includes: true
//require:BACK_END_TYPE 3
// IEEE half and quad constants reach the library with their exact bits in
// C++23: literals, constexpr variables, static initializers, template
// arguments' values and std::numeric_limits<_Float16 / _Float128 / the
// std::float16_t and std::float128_t aliases> are compared with the bit
// patterns g++ 15 gives them.  bfloat16 is not here (still diagnosed), nor are
// the FE's own rounding defects (hex-float f32 and bf16 literals, a hex half
// literal at a subnormal tie, half folded from a wider constant).
#include <limits>
#include <stdfloat>

extern "C" int printf(const char *, ...);
extern "C" int puts(const char *);

static int failures;

template <class T> static void check16(const char *what, T v,
                                       unsigned expected)
{
  unsigned short bits;

  __builtin_memcpy(&bits, &v, 2);
  if (bits != expected) {
    printf("FAIL %s: %04x, expected %04x\n", what, (unsigned)bits, expected);
    ++failures;
  }
}

template <class T> static void check128(const char *what, T v,
                                        unsigned long long hi,
                                        unsigned long long lo)
{
  unsigned long long w[2];

  __builtin_memcpy(w, &v, 16);
  if (w[0] != lo || w[1] != hi) {
    printf("FAIL %s: %016llx%016llx, expected %016llx%016llx\n", what, w[1],
           w[0], hi, lo);
    ++failures;
  }
}

constexpr _Float16 k_half = 0.1f16;
constexpr _Float128 k_quad = 1.0f128 / 3;
static std::float16_t s_half = 1.5f16;
static std::float128_t s_quad = 0.1f128;
static const std::float16_t s_halves[] = { 1.5f16, -2.5f16, 65504.0f16 };
struct holder { _Float16 h; __float128 q; };
static holder s_holder = { 0x1p-24f16, 1.0q / 3 };

template <_Float16 V> struct half_value {
  static _Float16 get() { return V; }
};

static void run()
{
  check16("constexpr", k_half, 0x2e66);
  check16("static", s_half, 0x3e00);
  check16("array 1", s_halves[1], 0xc100);
  check16("array 2", s_halves[2], 0x7bff);
  check16("member", s_holder.h, 0x0001);
  check16("template argument", half_value<0.1f16>::get(), 0x2e66);
  check16("float16_t", std::float16_t(1.5f16), 0x3e00);
  check16("converted", (_Float16)(1.0f / 3), 0x3555);
  check16("tie to even", (_Float16)1.00048828125f, 0x3c00);
  check16("numeric_limits<_Float16>::max",
          std::numeric_limits<_Float16>::max(), 0x7bff);
  check16("numeric_limits<_Float16>::min",
          std::numeric_limits<_Float16>::min(), 0x0400);
  check16("numeric_limits<_Float16>::lowest",
          std::numeric_limits<_Float16>::lowest(), 0xfbff);
  check16("numeric_limits<_Float16>::epsilon",
          std::numeric_limits<_Float16>::epsilon(), 0x1400);
  check16("numeric_limits<_Float16>::denorm_min",
          std::numeric_limits<_Float16>::denorm_min(), 0x0001);
  check16("numeric_limits<_Float16>::round_error",
          std::numeric_limits<_Float16>::round_error(), 0x3800);
  check16("numeric_limits<float16_t>::max",
          std::numeric_limits<std::float16_t>::max(), 0x7bff);

  check128("constexpr", k_quad, 0x3ffd555555555555ull, 0x5555555555555555ull);
  check128("static", s_quad, 0x3ffb999999999999ull, 0x999999999999999aull);
  check128("member", s_holder.q, 0x3ffd555555555555ull, 0x5555555555555555ull);
  check128("float128_t", std::float128_t(2.5f128), 0x4000400000000000ull, 0);
  check128("widened double", (_Float128)0.1, 0x3ffb999999999999ull,
           0xa000000000000000ull);
  check128("numeric_limits<_Float128>::max",
           std::numeric_limits<_Float128>::max(), 0x7ffeffffffffffffull,
           0xffffffffffffffffull);
  check128("numeric_limits<_Float128>::min",
           std::numeric_limits<_Float128>::min(), 0x0001000000000000ull, 0);
  check128("numeric_limits<_Float128>::lowest",
           std::numeric_limits<_Float128>::lowest(), 0xfffeffffffffffffull,
           0xffffffffffffffffull);
  check128("numeric_limits<_Float128>::epsilon",
           std::numeric_limits<_Float128>::epsilon(), 0x3f8f000000000000ull,
           0);
  check128("numeric_limits<_Float128>::denorm_min",
           std::numeric_limits<_Float128>::denorm_min(), 0, 1);
  check128("numeric_limits<float128_t>::max",
           std::numeric_limits<std::float128_t>::max(), 0x7ffeffffffffffffull,
           0xffffffffffffffffull);
}

int main()
{
  run();
  if (failures == 0) puts("writer-cxx-float-bits ok");
  return failures != 0;
}
