//type:rp
//options:--c++17 --cir_max_depth=25:--c++17 --cir_max_depth=25 -O2
//use_system_includes: true
//require:BACK_END_TYPE 3
// Depth limit (M6.1d): a static local constant inside 24 nested blocks (the
// constant is sent ahead of the body, where only its own nesting counts).  The
// writer counts the brackets of the stream exactly as the library does.  The
// run test sets --cir_max_depth to the depth of this source and must compile
// and run; its negative twin sets it one less and is diagnosed.
#include <stdio.h>
int f(int x) {
  { { { { { { { { { { { { { { { { { { { { { { { { static const int a[2][2][2] = {{{1, 2}, {3, 4}}, {{5, 6}, {7, 8}}}; x += a[1][1][1]; } } } } } } } } } } } } } } } } } } } } } } } }
  return x;
}
int main() {
  printf("%d\n", f(1));
  return 0;
}
