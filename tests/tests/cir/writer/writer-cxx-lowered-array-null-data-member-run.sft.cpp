//type:rp
//options:--c++17:--c++17 -O2
//use_system_includes: true
//require:BACK_END_TYPE 3
// An array constant whose element holds a pointer to a member function with a
// this-adjustment (&C::g, B is the second base) is in the library's lowered
// form, which lists the elements.  The element also holds a pointer to a data
// member, whose null is -1 and not zero bytes: the elements that the
// initializer leaves out must hold null for both members (M6.1c, P-14).
// a[0] is set; a[1], a[2] and a[3] are null, at -O0 and -O2.
#include <stdio.h>

struct A { int a; };
struct B { int b; int g() { return b + 1; } };
struct C : A, B {};
struct S { int x; int y; };
struct P { int (C::*m)(); int S::*d; };

P a[4] = {{&C::g, &S::y}};

int main() {
  C c;
  S s = {10, 20};

  c.b = 41;
  printf("a[0] %d %d\n", (c.*a[0].m)(), s.*a[0].d);
  for (int i = 1; i < 4; i++) {
    printf("a[%d] %d %d\n", i, a[i].m == nullptr, a[i].d == nullptr);
  }
  return 0;
}
