//type:rp
//options:--c++17:--c++17 -O2
//use_system_includes: true
//require:BACK_END_TYPE 3
// The slot charge (writer-cxx-vtable-slots-negative) for a hierarchy that fits:
// a base with 100 virtual functions and 20 derived classes (2,000 slots), one of
// them overriding a function, a class with a second base (its slots count, the
// primary base's do not twice), and calls through the vtables.  Compared with g++.
#include <stdio.h>

#define A(M, p) M(p##0) M(p##1) M(p##2) M(p##3) M(p##4) M(p##5) M(p##6) M(p##7) M(p##8) M(p##9)
#define B(M, p) A(M, p##0) A(M, p##1) A(M, p##2) A(M, p##3) A(M, p##4) A(M, p##5) A(M, p##6) A(M, p##7) A(M, p##8) A(M, p##9)
#define C(M, p) B(M, p##0) B(M, p##1) B(M, p##2) B(M, p##3) B(M, p##4) B(M, p##5) B(M, p##6) B(M, p##7) B(M, p##8) B(M, p##9)
#define VF(n) virtual int f##n() { return 1; }
#define SUM(n) s += b->f##n();
#define DER(n) struct n : Base {}; static Base *mk_##n() { return new n; }
#define ENT(n) mk_##n,
struct Base {
  virtual ~Base() {}
  B(VF, v0)
};
struct Other {
  virtual ~Other() {}
  virtual int g() { return 5; }
};
struct Multi : Base, Other {
  int fv007() override { return 100; }
  int g() override { return 6; }
};
A(DER, e0) A(DER, e1)
Base *(*const table[])() = { A(ENT, e0) A(ENT, e1) };

static int total(Base *b)
{
  int s = 0;

  B(SUM, v0)
  return s;
}

int main()
{
  int sum = 0;
  unsigned i;

  for (i = 0; i < sizeof(table) / sizeof(table[0]); ++i) {
    Base *p = table[i]();
    sum += total(p);
    delete p;
  }
  Multi *m = new Multi;
  Other *o = m;
  sum += total(m) + o->g();
  delete m;
  printf("%d\n", sum);
  return 0;
}
