//type:fp
//options:--c99
//require:BACK_END_TYPE 3
//script:edg-cir-ecil-dump
/* The initialization of an object of volatile type is a volatile access
   (P-4): see writer-cxx-volatile-init.  The C side of it: locals of
   volatile scalar types initialized by a constant, zero, an address and an
   expression, and a static.  The aggregates are in writer-c-volatile-agg. */
extern int g(void);
extern int gx;
void f(int *out) {
  volatile int v = 5;
  volatile int e = g();
  volatile int z = 0;
  volatile double d = 1.5;
  int *volatile p = &gx;
  static volatile int s = 7;
  int plain = 8;
  v = 6;
  *out = v + e + z + (int)d + (p != 0) + s + plain;
}
