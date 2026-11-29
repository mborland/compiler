//type:rp
//options:--c++17 --cir_max_depth=25:--c++17 --cir_max_depth=25 -O2
//use_system_includes: true
//require:BACK_END_TYPE 3
// Depth limit (M6.1d): a member initializer that holds 24 nested conditional
// expressions.  The writer counts the brackets of the stream exactly as the
// library does.  The run test sets --cir_max_depth to the depth of this source
// and must compile and run; its negative twin sets it one less and is
// diagnosed.
#include <stdio.h>
struct M { int a; M(int x) : a(x == 0 ? 0 : (x == 1 ? 1 : (x == 2 ? 2 : (x == 3 ? 3 : (x == 4 ? 4 : (x == 5 ? 5 : (x == 6 ? 6 : (x == 7 ? 7 : (x == 8 ? 8 : (x == 9 ? 9 : (x == 10 ? 10 : (x == 11 ? 11 : (x == 12 ? 12 : (x == 13 ? 13 : (x == 14 ? 14 : (x == 15 ? 15 : (x == 16 ? 16 : (x == 17 ? 17 : (x == 18 ? 18 : (x == 19 ? 19 : (x == 20 ? 20 : (x == 21 ? 21 : (x == 22 ? 22 : (x == 23 ? 23 : (-1))))))))))))))))))))))))) {} };
int f(int x) { M m(x); return m.a; }
int main() {
  printf("%d\n", f(23));
  return 0;
}
