//type:rp
//options:--c++17 --cir_max_depth=49:--c++17 --cir_max_depth=49 -O2
//use_system_includes: true
//require:BACK_END_TYPE 3
// Depth limit (M6.1d): a chain of 24 else-if.  The writer counts the brackets
// of the stream exactly as the library does.  The run test sets
// --cir_max_depth to the depth of this source and must compile and run; its
// negative twin sets it one less and is diagnosed.
#include <stdio.h>
int f(int x) {
  if (x == 0) return 0;
  else if (x == 1) return 1;
  else if (x == 2) return 2;
  else if (x == 3) return 3;
  else if (x == 4) return 4;
  else if (x == 5) return 5;
  else if (x == 6) return 6;
  else if (x == 7) return 7;
  else if (x == 8) return 8;
  else if (x == 9) return 9;
  else if (x == 10) return 10;
  else if (x == 11) return 11;
  else if (x == 12) return 12;
  else if (x == 13) return 13;
  else if (x == 14) return 14;
  else if (x == 15) return 15;
  else if (x == 16) return 16;
  else if (x == 17) return 17;
  else if (x == 18) return 18;
  else if (x == 19) return 19;
  else if (x == 20) return 20;
  else if (x == 21) return 21;
  else if (x == 22) return 22;
  else if (x == 23) return 23;
  else return -1;
}
int main() {
  printf("%d\n", f(23));
  return 0;
}
