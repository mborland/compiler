// Host of cxx-p1-method-pointer-zero-tail.test: arrays of records that hold a
// pointer to a member function with a this-adjustment, with a long zero tail.
#include <cstdio>
struct B1 { int x; int f(int); };
struct B2 { int y; int g(int); };
struct D : B1, B2 { int d; };
typedef int (D::*DM)(int);
struct H { int k; DM pm; int tail; };
extern H zt[5000];
extern H zr[5000];
int B1::f(int a) { return x + a; }
int B2::g(int a) { return y * 10 + a; }

int main() {
  D d;
  DM pf = &B1::f;
  DM pg = &B2::g;
  int bad = 0;

  d.x = 1; d.y = 2; d.d = 3;
  if (zt[0].k != 4 || zt[0].pm != pg || zt[0].tail != 5 ||
      (d.*zt[0].pm)(5) != 25) bad |= 1;
  for (int i = 1; i < 5000; ++i)
    if (zt[i].k != 0 || zt[i].pm != nullptr || zt[i].tail != 0) bad |= 2;
  for (int i = 0; i < 5000; ++i) {
    if (i == 3) continue;
    if (zr[i].k != 0 || zr[i].pm != nullptr || zr[i].tail != 0) bad |= 4;
  }
  if (zr[3].k != 6 || zr[3].pm != pf || zr[3].tail != 7 ||
      (d.*zr[3].pm)(1) != 2) bad |= 8;
  std::printf("bad=%d\n", bad);
  return bad;
}
