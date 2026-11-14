// P-9: a hexadecimal floating literal with the f32, F32, bf16 or BF16 suffix
// has the value 0 in the EDG front end (every configuration). See
// P-9-hex-float-f32-bf16-literals.md.
//
// Compile with --c++23. With the defect the first two static_asserts fail
// ("hex f32", "hex bf16"); the others are controls and pass. Without the
// static_asserts (-DP9_RUN) the program prints the stored values and exits 1
// on a wrong result; g++ 15 -std=c++23 prints "x32=1.5 xb=1.5" and exits 0.

#if !defined(P9_RUN)
static_assert(0x1.8p0f32 == 1.5f32, "hex f32");
static_assert(0x1.8p0bf16 == 1.5bf16, "hex bf16");
static_assert(0x1.8p0f16 == 1.5f16, "hex f16 (control)");
static_assert(0x1.8p0f64 == 1.5f64, "hex f64 (control)");
static_assert(0x1.8p0f128 == 1.5f128, "hex f128 (control)");
static_assert(0x1.8p0f == 1.5f, "hex f (control)");
static_assert(0x1.8p0L == 1.5L, "hex L (control)");
int main() { return 0; }
#else
#include <cstdio>
_Float32 x32 = 0x1.8p0f32;
decltype(0.0bf16) xb = 0x1.8p0bf16;
int main()
{
  std::printf("x32=%g xb=%g\n", (double)x32, (double)(float)xb);
  return (x32 == 1.5f32 && (float)xb == 1.5f) ? 0 : 1;
}
#endif
