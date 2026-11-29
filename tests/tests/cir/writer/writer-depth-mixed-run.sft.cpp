//type:rp
//options:--c++17 --cir_max_depth=12:--c++17 --cir_max_depth=12 -O2
//use_system_includes: true
//require:BACK_END_TYPE 3
// Depth limit (M6.1d): a function that mixes try, loops, switch, conditional
// operators, destructor locals, static locals and member initializers.  The
// writer counts the brackets of the stream exactly as the library does.  The
// run test sets --cir_max_depth to the depth of this source and must compile
// and run; its negative twin sets it one less and is diagnosed.
#include <stdio.h>
static int live;
struct D { int v; D(int i) : v(i) { ++live; } ~D() { --live; } };
int g(int x) { return x & 3; }
int f(int x) {
  D d(1);
  for (int i = 0; i < x; i++) {
    try {
      while (x > 2) {
        switch (x) {
          case 3: x = x && g(x) ? 2 : 1; break;
          default: { D e(2); x--; }
        }
      }
    } catch (int) {
      do { x = x || g(x); } while (x > 3);
    }
  }
  return x + live;
}
struct S { int a; D d; S() : a(1), d(2) {} };
int h() {
  static S s;
  static const int t[2][2] = {{1, 2}, {3, 4}};
  return s.a + t[1][1];
}
int main() {
  printf("%d\n", f(5) + h());
  return 0;
}
