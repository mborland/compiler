//type:rp
//options:--c++17 --cir_max_depth=49:--c++17 --cir_max_depth=49 -O2
//use_system_includes: true
//require:BACK_END_TYPE 3
// Depth limit (M6.1d): 24 nested blocks, each with a local that has a
// destructor.  The writer counts the brackets of the stream exactly as the
// library does.  The run test sets --cir_max_depth to the depth of this source
// and must compile and run; its negative twin sets it one less and is
// diagnosed.
#include <stdio.h>
static int live;
struct D { int v; D(int i) : v(i) { ++live; } ~D() { --live; } };
int f(int x) {
  { D d0(0); { D d1(1); { D d2(2); { D d3(3); { D d4(4); { D d5(5); { D d6(6); { D d7(7); { D d8(8); { D d9(9); { D d10(10); { D d11(11); { D d12(12); { D d13(13); { D d14(14); { D d15(15); { D d16(16); { D d17(17); { D d18(18); { D d19(19); { D d20(20); { D d21(21); { D d22(22); { D d23(23); x += 1; } } } } } } } } } } } } } } } } } } } } } } } }
  return x + live;
}
int main() {
  printf("%d\n", f(1));
  return 0;
}
