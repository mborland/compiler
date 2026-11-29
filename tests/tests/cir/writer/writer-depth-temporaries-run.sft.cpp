//type:rp
//options:--c++17 --cir_max_depth=26:--c++17 --cir_max_depth=26 -O2
//use_system_includes: true
//require:BACK_END_TYPE 3
// Depth limit (M6.1d): 24 temporaries with destructors in one full expression
// (each is a registered cleanup until the full expression ends).  The writer
// counts the brackets of the stream exactly as the library does.  The run test
// sets --cir_max_depth to the depth of this source and must compile and run;
// its negative twin sets it one less and is diagnosed.
#include <stdio.h>
static int live;
struct D { int v; D(int i) : v(i) { ++live; } ~D() { --live; } };
int g(int v) { return v + live; }
int f(int x) {
  return g(D(0).v + D(1).v + D(2).v + D(3).v + D(4).v + D(5).v + D(6).v + D(7).v + D(8).v + D(9).v + D(10).v + D(11).v + D(12).v + D(13).v + D(14).v + D(15).v + D(16).v + D(17).v + D(18).v + D(19).v + D(20).v + D(21).v + D(22).v + D(23).v + x);
}
int main() {
  printf("%d\n", f(1));
  return 0;
}
