//type:rp
//options:--c++17:--c++17 -O2
//use_system_includes: true
//require:BACK_END_TYPE 3
// Depth limit at the library default (M6.1d): a function of 4095 nested
// blocks inside its own body block, made by macros, so 4096 brackets are
// open at the deepest point.  The limit is ECIL_MAX_DEPTH_DEFAULT (4096
// when this was generated); the run test is exactly at it and compiles and
// runs, the negative twin is one over and is diagnosed.  Regenerate with
// gen_depth_tests.py --default when the constant changes.
#include <stdio.h>
#define B1(x) { x }
#define B2(x) B1(B1(x))
#define B4(x) B2(B2(x))
#define B8(x) B4(B4(x))
#define B16(x) B8(B8(x))
#define B32(x) B16(B16(x))
#define B64(x) B32(B32(x))
#define B128(x) B64(B64(x))
#define B256(x) B128(B128(x))
#define B512(x) B256(B256(x))
#define B1024(x) B512(B512(x))
#define B2048(x) B1024(B1024(x))
int f(int x) {
  B2048(B1024(B512(B256(B128(B64(B32(B16(B8(B4(B2(B1(x += 1;))))))))))))
  return x;
}
int main() {
  printf("%d\n", f(1));
  return 0;
}
