//type:rp
//options:--c++17:--c++17 -O2
//use_system_includes: true
//require:BACK_END_TYPE 3
// The values of volatile objects initialized by the volatile initialization
// stores of the writer (P-4; the stream is checked by
// writer-cxx-volatile-init): constants, zero, floats, pointers, expressions,
// members, statics and a heap object, then changed and read back.
#include <stdio.h>
#include <new>

static int calls;
static int g() { return ++calls * 10; }
static int gx;

struct R { volatile int reg; R() : reg(1) { reg = 2; } };
struct M {
  volatile int a;
  int *volatile p;
  volatile float f;
  M(int x) : a(x), p(&gx), f(0.5f) {}
};
struct NT {
  int x;
  NT() : x(0) {}
  NT(const NT &o) : x(o.x + 1) {}
};
struct V { volatile int a; NT n; };
struct Z {
  volatile int a;
  volatile double f;
  int *volatile p;
  Z() : a(), f(), p() {}
};
static void h() {}
struct PM { int x; int y; };

volatile int dynamic_global = g();

int main()
{
  alignas(R) unsigned char buffer[sizeof(R)];
  R *r = new (buffer) R;
  M m(4);
  V v1 = { 9, NT() };
  V v2 = v1;
  volatile int c = 5;
  volatile int e = g();
  volatile int z{};
  volatile float fl = 2.5f;
  volatile double dz{};
  volatile bool b = true;
  int *volatile pa = &gx;
  int *volatile pn = 0;
  static volatile int s = g();
  volatile int *hp = new volatile int(11);
  volatile double *hz = new volatile double();
  Z zc;
  int PM::* volatile pmd = &PM::y;
  int PM::* volatile pnd = 0;
  int PM::* volatile pzd{};
  void (*volatile fp)() = h;
  const char *volatile str = "abc";
  int total;

  c = c + 1;
  m.a = m.a + 1;
  total = r->reg + m.a + (m.p == &gx) + (int)(m.f * 2) + c + e + z +
          (int)fl + (int)dz + b + (pa == &gx) + (pn == 0) + s + *hp +
          dynamic_global + v1.a + v2.a + v2.n.x + (int)*hz + zc.a + (int)zc.f +
          (zc.p == 0) + (fp == h) + str[1] + (pmd == &PM::y) + (pnd == 0) +
          (pzd == 0);
  printf("%d %d %d\n", total, calls, c);
  delete hp;
  delete hz;
  return total == 0;
}
