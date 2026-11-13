//type:rp
//options:--c++17:--c++17 -O2
//use_system_includes: true
//require:BACK_END_TYPE 3
// The element copy constructor of a member array has a default argument:
// the implicit copy constructor of the class calls it for each element with
// the argument built for that call (the constructor call of the member copy
// takes the item path with the source as an extra operand).  Copy, move-less
// element (E(E &&) is not declared, so the copy constructor is used for the
// move too), a throw at an element above 0, and a 2-D array.  Compared with g++.
#include <stdio.h>

static int live;
static int copies;
static int throw_at = -1;
static int next_arg() { static int n = 0; return ++n; }

struct E {
  int v;
  E() : v(0) { ++live; }
  explicit E(int x) : v(x) { ++live; }
  E(const E &o, int add = 7) : v(o.v + add)
  {
    if (copies == throw_at) throw 5;
    ++copies;
    ++live;
  }
  ~E() { --live; }
};

struct H1 { E a[3]; };
struct H2 { E a[2][2]; };

int main()
{
  int base;
  (void)next_arg;
  {
    H1 h;
    for (int i = 0; i < 3; ++i) h.a[i].v = i + 1;
    H1 c(h);
    H1 m(static_cast<H1 &&>(h));
    printf("copy %d %d %d / %d %d %d copies=%d\n", c.a[0].v, c.a[1].v,
           c.a[2].v, m.a[0].v, m.a[1].v, m.a[2].v, copies);
  }
  {
    H2 h;
    for (int i = 0; i < 2; ++i)
      for (int j = 0; j < 2; ++j) h.a[i][j].v = 10 * i + j;
    copies = 0;
    H2 c(h);
    printf("2d %d %d %d %d copies=%d\n", c.a[0][0].v, c.a[0][1].v,
           c.a[1][0].v, c.a[1][1].v, copies);
  }
  for (int at = 0; at < 3; ++at) {
    H1 h;
    base = live;
    copies = 0;
    throw_at = at;
    try {
      H1 c(h);
      printf("no throw\n");
    } catch (int x) {
      printf("throw %d at %d: copies=%d live delta=%d\n", x, at, copies,
             live - base);
    }
    throw_at = -1;
  }
  printf("live=%d\n", live);
  return 0;
}
