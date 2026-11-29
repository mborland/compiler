//type:rp
//options:--gcc --cir_max_depth=6:--gcc --cir_max_depth=6 -O2
//use_system_includes: true
//require:BACK_END_TYPE 3
// Depth limit (M6.1d): a constant array with 6 dimensions (C_AGG), and a run-
// time array with 4 (AGG_INIT), in C.  The writer counts the brackets of the
// stream exactly as the library does.  The run test sets --cir_max_depth to
// the depth of this source and must compile and run; its negative twin sets it
// one less and is diagnosed.
#include <stdio.h>
int cube[2][2][2][2][2][2] = {{{{{{9}}}}}};
int f(int x) {
  int k[2][2][2][2] = {{{{x, 2}, {3, 4}}, {{5, 6}, {7, 8}}}, {{{1, 2}, {3, 4}}, {{5, 6}, {7, 8}}}};
  return cube[1][1][1][1][1][1] + k[1][1][1][1] + x;
}
int main(void) {
  printf("%d\n", f(1));
  return 0;
}
