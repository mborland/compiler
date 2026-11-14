#include "common.h"

extern "C" {
void c_args1(T a) { show("args1.a", a); }

void c_args_mixed(int i, T a, double d, T b, float f, long l, T c)
{
  show_i("mixed.i", i); show("mixed.a", a); show_d("mixed.d", d);
  show("mixed.b", b); show_d("mixed.f", f); show_i("mixed.l", l);
  show("mixed.c", c);
}

void c_args_many(T a0, int i0, T a1, int i1, T a2, int i2, T a3, int i3,
                 T a4, int i4, T a5, int i5, T a6, int i6, T a7, int i7,
                 T a8, double d0, T a9, double d1, double d2, double d3,
                 double d4, double d5)
{
  show("many.a0", a0); show_i("many.i0", i0); show("many.a1", a1);
  show_i("many.i1", i1); show("many.a2", a2); show_i("many.i2", i2);
  show("many.a3", a3); show_i("many.i3", i3); show("many.a4", a4);
  show_i("many.i4", i4); show("many.a5", a5); show_i("many.i5", i5);
  show("many.a6", a6); show_i("many.i6", i6); show("many.a7", a7);
  show_i("many.i7", i7); show("many.a8", a8); show_d("many.d0", d0);
  show("many.a9", a9); show_d("many.d1", d1); show_d("many.d2", d2);
  show_d("many.d3", d3); show_d("many.d4", d4); show_d("many.d5", d5);
}
}
