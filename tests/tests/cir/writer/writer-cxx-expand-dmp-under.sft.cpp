//type:rp
//options:--c++17:--c++17 -O2
//use_system_includes: true
//require:BACK_END_TYPE 3
// Arrays of pointers to data members under the writer's limit (see
// writer-cxx-expand-dmp-negative): the elements are null member pointers.
#include <stdio.h>

struct S { int x; int y; };
int S::* small[1 << 10];
int S::* mid[1 << 18];
int S::* withinit[4] = { &S::x, 0, &S::y };
int S::* init1[1 << 16] = { &S::x };
int S::* init2[1 << 16] = { &S::y, 0, &S::x };

int main()
{
  S s = { 3, 4 };
  int failures = 0;

  if (small[0] != 0 || small[1023] != 0 || mid[12345] != 0) ++failures;
  if (s.*withinit[0] != 3 || withinit[1] != 0 || s.*withinit[2] != 4 ||
      withinit[3] != 0) {
    ++failures;
  }
  if (init1[0] != &S::x || init1[1] != 0 || init1[(1 << 16) - 1] != 0 ||
      s.*init2[0] != 4 || init2[1] != 0 || s.*init2[2] != 3) {
    ++failures;
  }
  if (failures == 0) puts("expand dmp ok");
  return failures != 0;
}
