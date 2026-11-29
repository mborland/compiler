//type:rp
//options:--c++17 --cir_max_depth=25:--c++17 --cir_max_depth=25 -O2
//use_system_includes: true
//require:BACK_END_TYPE 3
// Depth limit (M6.1d): a local aggregate with 24 nested braces and a run-time
// value (AGG_INIT).  The writer counts the brackets of the stream exactly as
// the library does.  The run test sets --cir_max_depth to the depth of this
// source and must compile and run; its negative twin sets it one less and is
// diagnosed.
#include <stdio.h>
struct S1 { int a; };
struct S2 { S1 s; };
struct S3 { S2 s; };
struct S4 { S3 s; };
struct S5 { S4 s; };
struct S6 { S5 s; };
struct S7 { S6 s; };
struct S8 { S7 s; };
struct S9 { S8 s; };
struct S10 { S9 s; };
struct S11 { S10 s; };
struct S12 { S11 s; };
struct S13 { S12 s; };
struct S14 { S13 s; };
struct S15 { S14 s; };
struct S16 { S15 s; };
struct S17 { S16 s; };
struct S18 { S17 s; };
struct S19 { S18 s; };
struct S20 { S19 s; };
struct S21 { S20 s; };
struct S22 { S21 s; };
struct S23 { S22 s; };
struct S24 { S23 s; };
int f(int x) {
  S24 v = {{{{{{{{{{{{{{{{{{{{{{{{x}}}}}}}}}}}}}}}}}}}}}}}};
  return v.s.s.s.s.s.s.s.s.s.s.s.s.s.s.s.s.s.s.s.s.s.s.s.a;
}
int main() {
  printf("%d\n", f(7));
  return 0;
}
