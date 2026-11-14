//type:rp
//options:--c++23 --diag_suppress=cir_warning:--c++23 -O2 --diag_suppress=cir_warning
//use_system_includes: true
//require:BACK_END_TYPE 3
// <stdfloat>: std::float128_t and std::float16_t constants and arithmetic (a quad and a half constant).
#include <stdfloat>
extern "C" int printf(const char *, ...);
static int fails;
#define CHECK(...) \
  do { if (!(__VA_ARGS__)) { printf("check failed at line %d\n", __LINE__); ++fails; } } while (0)
int main() {
#ifdef __STDCPP_FLOAT128_T__
  std::float128_t c = 1.0f128;
  CHECK(c / 4 == 0.25f128 && sizeof(c) == 16);
  std::float128_t d = c + 2.5f128;
  CHECK(d == 3.5f128 && d > c);
#endif
#ifdef __STDCPP_FLOAT16_T__
  std::float16_t h = 1.5f16;
  CHECK(h + h == 3.0f16 && sizeof(h) == 2);
  CHECK(h * 2.0f16 - 1.0f16 == 2.0f16);
#endif
  printf("float128 %d float16 %d\n",
#ifdef __STDCPP_FLOAT128_T__
         1,
#else
         0,
#endif
#ifdef __STDCPP_FLOAT16_T__
         1
#else
         0
#endif
  );
  printf("stdfloat: %s\n", fails ? "FAIL" : "ok");
  return fails != 0;
}
