//type:rp
//options:--c23 --gcc --gnu_version=150000:--c23 --gcc --gnu_version=150000 -O2
//use_system_includes: true
//require:BACK_END_TYPE 3
/* IEEE half and quad constants reach the library with their exact bits:
   literals, folded conversions, static initializers (scalars, arrays, struct
   members) and local initializers are compared with the bit patterns g++ 15
   gives them.  bfloat16 is not here (still diagnosed), nor are the FE's own
   rounding defects (hex-float f32 and bf16 literals, a hex half literal at a
   subnormal tie, half folded from a wider constant). */
extern int printf(const char *, ...);
extern int puts(const char *);

static int failures;

static void check16(const char *what, _Float16 v, unsigned expected)
{
  unsigned short bits;

  __builtin_memcpy(&bits, &v, 2);
  if (bits != expected) {
    printf("FAIL %s: %04x, expected %04x\n", what, (unsigned)bits, expected);
    ++failures;
  }
}

static void check128(const char *what, _Float128 v, unsigned long long hi,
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

static _Float16 s_half = 0.1f16;
static _Float16 s_half_neg = -2.5f16;
static const _Float16 s_halves[4] = { 1.5f16, 0x1p-14f16, 0x1p-24f16,
                                      65504.0f16 };
static _Float128 s_quad = 1.0f128 / 3;
static _Float128 s_quads[3] = {
  0.1f128, 3.14159265358979323846264338327950288f128, -2.5f128 };
struct pair { _Float16 h; _Float128 q; };
static struct pair s_pair = { 1.5f16, 0x1.8p0f128 };
_Float16 g_half = 0x1p-15f16;
_Float128 g_quad = 0x1p-16494f128;

static _Float16 return_half(void) { return 0.1f16; }
static _Float128 return_quad(void) { return 1.0f128 / 3; }

static void run(void)
{
  _Float16 l_half = 65504.0f16;
  _Float128 l_quad = 0x1.fffffffffffffffffffffffffff0p+16383f128;

  check16("1.5", 1.5f16, 0x3e00);
  check16("min normal", 0x1p-14f16, 0x0400);
  check16("min subnormal", 0x1p-24f16, 0x0001);
  check16("max subnormal", 0x1.ff8p-15f16, 0x03ff);
  check16("max", 65504.0f16, 0x7bff);
  check16("0.1", 0.1f16, 0x2e66);
  check16("-2.5", -2.5f16, 0xc100);
  check16("-0.0", -0.0f16, 0x8000);
  check16("float 1/3 converted", (_Float16)(1.0f / 3), 0x3555);
  check16("int converted", (_Float16)3, 0x4200);
  check16("tie to even", (_Float16)1.00048828125f, 0x3c00);
  check16("nan", (_Float16)__builtin_nanf(""), 0x7e00);
  check16("inf at run time", (_Float16)__builtin_inff(), 0x7c00);
  check16("static", s_half, 0x2e66);
  check16("static negative", s_half_neg, 0xc100);
  check16("array 0", s_halves[0], 0x3e00);
  check16("array 1", s_halves[1], 0x0400);
  check16("array 2", s_halves[2], 0x0001);
  check16("array 3", s_halves[3], 0x7bff);
  check16("member", s_pair.h, 0x3e00);
  check16("global", g_half, 0x0200);
  check16("local", l_half, 0x7bff);
  check16("returned", return_half(), 0x2e66);

  check128("1/3", 1.0f128 / 3, 0x3ffd555555555555ull, 0x5555555555555555ull);
  check128("1", 1.0f128, 0x3fff000000000000ull, 0);
  check128("0.1", 0.1f128, 0x3ffb999999999999ull, 0x999999999999999aull);
  check128("-2.5", -2.5f128, 0xc000400000000000ull, 0);
  check128("pi", 3.14159265358979323846264338327950288f128,
           0x4000921fb54442d1ull, 0x8469898cc51701b8ull);
  check128("min subnormal", 0x1p-16494f128, 0, 1);
  check128("max", 0x1.ffffffffffffffffffffffffffffp+16383f128,
           0x7ffeffffffffffffull, 0xffffffffffffffffull);
  check128("long double widened", (_Float128)0.1L, 0x3ffb999999999999ull,
           0x999a000000000000ull);
  check128("static", s_quad, 0x3ffd555555555555ull, 0x5555555555555555ull);
  check128("array 0", s_quads[0], 0x3ffb999999999999ull,
           0x999999999999999aull);
  check128("array 1", s_quads[1], 0x4000921fb54442d1ull,
           0x8469898cc51701b8ull);
  check128("array 2", s_quads[2], 0xc000400000000000ull, 0);
  check128("member", s_pair.q, 0x3fff800000000000ull, 0);
  check128("global", g_quad, 0, 1);
  check128("local", l_quad, 0x7ffeffffffffffffull, 0xfffffffffffffff0ull);
  check128("returned", return_quad(), 0x3ffd555555555555ull,
           0x5555555555555555ull);
}

int main(void)
{
  run();
  if (failures == 0) puts("writer-c-float-bits ok");
  return failures != 0;
}
