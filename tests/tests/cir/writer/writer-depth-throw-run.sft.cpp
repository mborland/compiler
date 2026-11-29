//type:rp
//options:--c++17 --cir_max_depth=28:--c++17 --cir_max_depth=28 -O2
//use_system_includes: true
//require:BACK_END_TYPE 3
// Depth limit (M6.1d): a throw expression in the initializer of a throw
// expression, 24 deep (THROW is counted like a bracket).  The writer counts
// the brackets of the stream exactly as the library does.  The run test sets
// --cir_max_depth to the depth of this source and must compile and run; its
// negative twin sets it one less and is diagnosed.
#include <stdio.h>
struct E { int v; E(int i) : v(i) {} };
int f(int x) {
  if (x > 100) throw E((throw E((throw E((throw E((throw E((throw E((throw E((throw E((throw E((throw E((throw E((throw E((throw E((throw E((throw E((throw E((throw E((throw E((throw E((throw E((throw E((throw E((throw E((throw E((throw E(1), 1)), 1)), 1)), 1)), 1)), 1)), 1)), 1)), 1)), 1)), 1)), 1)), 1)), 1)), 1)), 1)), 1)), 1)), 1)), 1)), 1)), 1)), 1)), 1));
  return x;
}
int main() {
  printf("%d\n", f(1));
  return 0;
}
