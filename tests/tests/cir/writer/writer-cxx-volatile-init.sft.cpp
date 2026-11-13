//type:fp
//options:--c++17
//require:BACK_END_TYPE 3
//script:edg-cir-ecil-dump
// The initialization of an object of volatile type is a volatile access
// (P-4): a volatile scalar is initialized by a value and STORE(INIT |
// VOLATILE), not by INIT_CONST (which cannot say volatile), so that -O2 keeps
// the store.  The cases: a member initializer by a constant, by a copy of the
// source member and by an expression, a local initialized by a constant,
// zero, a float, an address and an expression, a static, and a global
// initialized dynamically, value-initialized members and heap objects (a
// zero), and addresses (a data address, a function, a string literal, an
// element, an address cast to an integer), and pointers to data members (a
// value, null and zero).  The nonvolatile objects keep
// INIT_CONST.
extern int g();
extern int gx;
extern int arr[4];
void h();
struct NT { int x; NT(); NT(const NT &); ~NT(); };
struct R { volatile int reg; R() : reg(1) { reg = 2; } };
struct M {
  volatile int a;
  int *volatile p;
  volatile float f;
  int plain;
  M(int x) : a(x), p(&gx), f(0.0f), plain(3) {}
};
struct V { volatile int a; NT n; };
void copy_v(V &s) { V x = s; (void)x; }
void locals(int *out) {
  volatile int c = 5;
  volatile int e = g();
  volatile int z{};
  volatile float fl = 2.5f;
  volatile double dz{};
  volatile bool b = true;
  int *volatile pa = &gx;
  int *volatile pn = 0;
  int *volatile pp = out;
  const volatile int &r = gx;
  int plain = 6;
  *out = c + e + z + (int)fl + (int)dz + b + (pa != pn) + (pp != 0) + r +
         plain;
}
void static_local() { static volatile int s = g(); (void)s; }
volatile int dynamic_global = g();
void heap() { volatile int *p = new volatile int(5); delete p; }
struct Z {
  volatile int a;
  volatile double f;
  int *volatile p;
  volatile bool b;
  Z() : a(), f(), p(), b() {}
};
void heap_zero() {
  volatile int *p = new volatile int();
  volatile double *d = new volatile double();
  delete p;
  delete d;
}
void addresses(unsigned long *out) {
  volatile unsigned long u = (unsigned long)&gx;
  void (*volatile fp)() = h;
  void *volatile vp = (void *)h;
  const char *volatile s = "abc";
  int *volatile e = &arr[1];
  *out = u + (unsigned long)fp + (unsigned long)vp + (unsigned long)s +
         (unsigned long)e;
}
struct PM { int x; int y; };
void data_member(PM *p) {
  int PM::* volatile pm = &PM::y;
  int PM::* volatile pn = 0;
  int PM::* volatile pz{};
  int PM::* volatile pe = &PM::x;
  p->*pm = 1;
  (void)pn; (void)pz; (void)pe;
}
