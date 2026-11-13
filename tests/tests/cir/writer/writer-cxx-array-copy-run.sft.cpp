//type:rp
//options:--c++17:--c++17 -O2
//use_system_includes: true
//require:BACK_END_TYPE 3
// The copy and move constructors, implicit or defaulted, of a class with an
// array member of class objects (P-5; writer-cxx-array-copy-negative was the
// diagnosis before M6.1b): each element of the destination is copy- or
// move-constructed from the element of the source at the same index.  The
// copy of a std::string array, a throw by the element copy at an index above
// zero (the elements already built are destroyed), a two-dimensional array, a
// member of a member and a base.  The output is compared with g++.
#include <stdio.h>
#include <string>
#include <utility>

static int live;
static int copies;
static int moves;
static int throw_at = -1;

struct E {
  int v;
  E() : v(0) { ++live; }
  explicit E(int x) : v(x) { ++live; }
  E(const E &o) : v(o.v + 100)
  {
    if (copies == throw_at) throw 7;
    ++copies;
    ++live;
  }
  E(E &&o) : v(o.v + 1000) { ++moves; ++live; }
  ~E() { --live; }
};

struct H1 { E a[3]; };
struct H2 { E a[2][3]; int tag; };
struct Defaulted {
  E a[2];
  Defaulted() {}
  Defaulted(const Defaulted &) = default;
};
struct Outer { H1 h; E b; };
struct Derived : H1 { int x; };
struct SS { std::string a[2]; int n; };

static void set1(H1 &h) { for (int i = 0; i < 3; ++i) h.a[i].v = i + 1; }

int main()
{
  int base;

  {
    H1 h;
    set1(h);
    copies = moves = 0;
    H1 c(h);
    printf("copy %d %d %d copies=%d\n", c.a[0].v, c.a[1].v, c.a[2].v, copies);
    H1 m(std::move(h));
    printf("move %d %d %d moves=%d\n", m.a[0].v, m.a[1].v, m.a[2].v, moves);
  }
  for (int at = 0; at < 3; ++at) {
    H1 h;
    set1(h);
    base = live;
    copies = 0;
    throw_at = at;
    try {
      H1 c(h);
      printf("no throw\n");
    } catch (int x) {
      printf("throw at %d: copies=%d live delta=%d\n", x, copies, live - base);
    }
    throw_at = -1;
  }
  {
    H2 h;
    for (int i = 0; i < 2; ++i)
      for (int j = 0; j < 3; ++j) h.a[i][j].v = 10 * i + j;
    h.tag = 5;
    copies = moves = 0;
    H2 c(h);
    printf("2d copy %d %d %d %d tag=%d copies=%d\n", c.a[0][0].v, c.a[0][2].v,
           c.a[1][0].v, c.a[1][2].v, c.tag, copies);
    H2 m(std::move(h));
    printf("2d move %d %d moves=%d\n", m.a[0][1].v, m.a[1][1].v, moves);
  }
  {
    Defaulted d;
    d.a[0].v = 7;
    d.a[1].v = 8;
    copies = 0;
    Defaulted c(d);
    printf("defaulted %d %d copies=%d\n", c.a[0].v, c.a[1].v, copies);
  }
  {
    Outer o;
    set1(o.h);
    o.b.v = 9;
    copies = 0;
    Outer c(o);
    printf("outer %d %d %d %d copies=%d\n", c.h.a[0].v, c.h.a[1].v,
           c.h.a[2].v, c.b.v, copies);
    Derived d;
    set1(d);
    d.x = 4;
    copies = 0;
    Derived dc(d);
    printf("derived %d %d %d x=%d copies=%d\n", dc.a[0].v, dc.a[1].v,
           dc.a[2].v, dc.x, copies);
  }
  {
    SS s;
    s.a[0] = "the first string is long enough to be heap allocated";
    s.a[1] = "second";
    s.n = 2;
    SS c(s);
    printf("string copy [%s] [%s] %d\n", c.a[0].c_str(), c.a[1].c_str(), c.n);
    SS m(std::move(s));
    printf("string move [%s] [%s] %d moved-from sizes %d %d\n",
           m.a[0].c_str(), m.a[1].c_str(), m.n, (int)s.a[0].size(),
           (int)s.a[1].size());
  }
  printf("live=%d\n", live);
  return 0;
}
