//type:rp
//options:--c++17 --cir_max_depth=26:--c++17 --cir_max_depth=26 -O2
//use_system_includes: true
//require:BACK_END_TYPE 3
// Depth limit (M6.1d): 24 nested blocks, each with a static local that is
// initialized at run time.  The writer counts the brackets of the stream
// exactly as the library does.  The run test sets --cir_max_depth to the depth
// of this source and must compile and run; its negative twin sets it one less
// and is diagnosed.
#include <stdio.h>
int g(int v) { return v & 1; }
int f(int x) {
  { static int s0 = g(x + 0); x += s0; { static int s1 = g(x + 1); x += s1; { static int s2 = g(x + 2); x += s2; { static int s3 = g(x + 3); x += s3; { static int s4 = g(x + 4); x += s4; { static int s5 = g(x + 5); x += s5; { static int s6 = g(x + 6); x += s6; { static int s7 = g(x + 7); x += s7; { static int s8 = g(x + 8); x += s8; { static int s9 = g(x + 9); x += s9; { static int s10 = g(x + 10); x += s10; { static int s11 = g(x + 11); x += s11; { static int s12 = g(x + 12); x += s12; { static int s13 = g(x + 13); x += s13; { static int s14 = g(x + 14); x += s14; { static int s15 = g(x + 15); x += s15; { static int s16 = g(x + 16); x += s16; { static int s17 = g(x + 17); x += s17; { static int s18 = g(x + 18); x += s18; { static int s19 = g(x + 19); x += s19; { static int s20 = g(x + 20); x += s20; { static int s21 = g(x + 21); x += s21; { static int s22 = g(x + 22); x += s22; { static int s23 = g(x + 23); x += s23;  } } } } } } } } } } } } } } } } } } } } } } } }
  return x;
}
int main() {
  printf("%d\n", f(1));
  return 0;
}
