//type:rp
//options:--c++23 --g++ --gnu_version=150000:--c++23 --g++ --gnu_version=150000 -O2
//use_system_includes: true
//require:BACK_END_TYPE 3
// std::bfloat16_t constants reach the library as the round-to-nearest-even
// bfloat16 of the binary32 the FE holds: decimal literals, exact ties,
// carries into the exponent, overflow to infinity, NaNs (one with a payload
// only in its low 16 bits), -0 and subnormals, static initializers, members
// and std::numeric_limits.  Every expected value is the bit pattern g++ 15
// (default flags) gives.  Not here: hexadecimal bf16 literals (P-9, diagnosed:
// see cxx23-extended-floating-types-negative) and bf16 narrowed from a wider
// constant (the FE rounds twice).
#include <limits>
#include <stdfloat>

extern "C" int printf(const char *, ...);
extern "C" int puts(const char *);

using bf = std::bfloat16_t;

static int failures;

static void check(const char *what, bf v, unsigned expected)
{
  unsigned short bits;

  __builtin_memcpy(&bits, &v, 2);
  if (bits != expected) {
    printf("FAIL %s: %04x, expected %04x\n", what, (unsigned)bits, expected);
    ++failures;
  }
}

static bf s_tie = 257.0bf16;
static bf s_int = (bf)1002;
static bf s_carry = 0.99999994bf16;
static const bf s_array[3] = { 1.5bf16, -2.5bf16, 1.1bf16 };
struct holder { bf b; float f; };
static holder s_holder = { 3.0bf16, 1.5f };
bf g_nan_payload = (bf)__builtin_nansf("1");

static bf return_one_point_one() { return 1.1bf16; }

static void run()
{
  check("1.5", 1.5bf16, 0x3fc0);
  check("1.1", 1.1bf16, 0x3f8d);
  check("exact tie 257", 257.0bf16, 0x4380);
  check("exact tie 1.00390625", 1.00390625bf16, 0x3f80);
  check("exact tie 1.01171875", 1.01171875bf16, 0x3f82);
  check("int tie 1002", (bf)1002, 0x447a);
  check("carry into the exponent", 0.99999994bf16, 0x3f80);
  check("carry to 2", 1.99999988bf16, 0x4000);
  check("overflow", 3.4e38bf16, 0x7f80);
  check("overflow negative", -3.4e38bf16, 0xff80);
  check("overflow at the tie", 3.39617752923046e38bf16, 0x7f80);
  check("below the tie", 3.39617e38bf16, 0x7f7f);
  check("nan", (bf)__builtin_nanf(""), 0x7fc0);
  check("nan with a payload", (bf)__builtin_nanf("1"), 0x7fc0);
  check("signaling nan, payload in the low 16 bits",
        (bf)__builtin_nansf("1"), 0x7fc0);
  check("-0", -0.0bf16, 0x8000);
  check("subnormal", 1.0e-39bf16, 0x000b);
  check("min subnormal", 9.18354962e-41bf16, 0x0001);
  check("subnormal tie to zero", 4.59177481e-41bf16, 0x0000);
  check("static tie", s_tie, 0x4380);
  check("static int", s_int, 0x447a);
  check("static carry", s_carry, 0x3f80);
  check("array 0", s_array[0], 0x3fc0);
  check("array 1", s_array[1], 0xc020);
  check("array 2", s_array[2], 0x3f8d);
  check("member", s_holder.b, 0x4040);
  check("global nan payload", g_nan_payload, 0x7fc0);
  check("returned", return_one_point_one(), 0x3f8d);
  check("numeric_limits::max", std::numeric_limits<bf>::max(), 0x7f7f);
  check("numeric_limits::min", std::numeric_limits<bf>::min(), 0x0080);
  check("numeric_limits::lowest", std::numeric_limits<bf>::lowest(), 0xff7f);
  check("numeric_limits::epsilon", std::numeric_limits<bf>::epsilon(), 0x3c00);
  check("numeric_limits::denorm_min", std::numeric_limits<bf>::denorm_min(),
        0x0001);
  check("numeric_limits::round_error", std::numeric_limits<bf>::round_error(),
        0x3f00);
}

int main()
{
  run();
  if (failures == 0) puts("writer-cxx-bfloat16-bits ok");
  return failures != 0;
}
