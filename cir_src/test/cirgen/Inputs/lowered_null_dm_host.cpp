// Host of cxx-lowered-array-null-data-member.test: the global array
//   P a[4] = {{&B2::g, &S::y}};
// whose elements hold a pointer to a member function with a this-adjustment
// (the lowered form) and a pointer to a data member (null is -1, not zero).
// Elements 1 to 3 are value-initialized: both members must be null.
#include <cstdio>
struct B1 { int x; int f(int); };
struct B2 { int y; int g(int); };
struct D : B1, B2 { int d; };
typedef int (D::*DM)(int);
struct S { int x; int y; };
struct P { DM pm; int S::*d; };
extern P a[4];
int B1::f(int v) { return x + v; }
int B2::g(int v) { return y * 10 + v; }

int main()
{
  int bad = 0;
  D d;

  d.x = 1; d.y = 2; d.d = 3;
  if (a[0].pm != &B2::g || (d.*a[0].pm)(5) != 25) bad |= 1;
  if (a[0].d != &S::y) bad |= 2;
  for (int i = 1; i < 4; ++i) {
    if (a[i].pm != nullptr) {
      std::printf("FAIL a[%d].pm is not null\n", i);
      bad |= 4;
    }
    if (a[i].d != nullptr) {
      std::printf("FAIL a[%d].d is not null\n", i);
      bad |= 8;
    }
  }
  if (bad == 0)
    std::puts("lowered null data member ok");
  return bad;
}
