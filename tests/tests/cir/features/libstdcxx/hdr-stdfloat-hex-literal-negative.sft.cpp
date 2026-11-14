//type:fn
//options:--c++23 --diag_suppress=cir_warning:--c++23 -O2 --diag_suppress=cir_warning
//use_system_includes: true
//require:BACK_END_TYPE 3
// <stdfloat>: a hexadecimal std::float32_t literal, which the front end stores as 0 (P-9); the CIR back end diagnoses it.
// Negative test: the CIR back end diagnoses this and drops the definition; it must fail at -O0 and -O2.
#include <stdfloat>
extern "C" int printf(const char *, ...);
static int fails;
#define CHECK(...) \
  do { if (!(__VA_ARGS__)) { printf("check failed at line %d\n", __LINE__); ++fails; } } while (0)
int main() {
  std::float32_t x = 0x1.8p0f32;
  CHECK(x == 1.5f32);
  printf("stdfloat: %s\n", fails ? "FAIL" : "ok");
  return fails != 0;
}
