//type:rp
//options:--c++23 --diag_suppress=cir_warning:--c++23 -O2 --diag_suppress=cir_warning
//use_system_includes: true
//require:BACK_END_TYPE 3
// <stdfloat>: std::bfloat16_t constants and arithmetic (a bfloat16 constant rounds to nearest even).
#include <stdfloat>
extern "C" int printf(const char *, ...);
static int fails;
#define CHECK(...) \
  do { if (!(__VA_ARGS__)) { printf("check failed at line %d\n", __LINE__); ++fails; } } while (0)
int main() {
#ifdef __STDCPP_BFLOAT16_T__
  std::bfloat16_t b = 1.0bf16;
  CHECK(b + b == 2.0bf16 && sizeof(b) == 2);
  std::bfloat16_t c = 1.5bf16;
  CHECK(c * 2.0bf16 - 1.0bf16 == 2.0bf16);
  // The front end folds a comparison of two constants with its own value, so
  // the rounding is tested through volatile objects: the back end converts
  // each constant.  1 + 2^-8 is halfway between 1 and 1 + 2^-7: the even
  // neighbour is 1.  1 + 3 * 2^-8 is halfway between 1 + 2^-7 and 1 + 2^-6:
  // the even one is 1 + 2^-6.
  volatile std::bfloat16_t down = 1.00390625bf16;
  volatile std::bfloat16_t up = 1.01171875bf16;
  volatile std::bfloat16_t one = 1.0bf16;
  volatile std::bfloat16_t next = 1.015625bf16;
  CHECK(down == one);
  CHECK(up == next);
#endif
  printf("bfloat16 %d\n",
#ifdef __STDCPP_BFLOAT16_T__
         1
#else
         0
#endif
  );
  printf("stdfloat: %s\n", fails ? "FAIL" : "ok");
  return fails != 0;
}
