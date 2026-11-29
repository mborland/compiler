/* Host of cxx-overalign-globals.test: every over-aligned global has the
   alignment of its type, and the values are right. */
#include <stdio.h>
struct V { int x, y, z, w; } __attribute__((aligned(16)));
struct S { int x; } __attribute__((aligned(64)));
struct M { int a; _Alignas(32) int b; };
extern struct V v;
extern struct S s, z;
extern struct M m;
extern struct V a[1];

int main(void) {
  int bad = 0;
  if ((unsigned long)&v % 16 != 0) bad |= 1;
  if ((unsigned long)&s % 64 != 0) bad |= 2;
  if ((unsigned long)&z % 64 != 0) bad |= 4;
  if ((unsigned long)&m % 32 != 0) bad |= 8;
  if ((unsigned long)a % 16 != 0) bad |= 32;
  if (v.w != 4 || s.x != 1 || z.x != 0 || m.b != 2) bad |= 16;
  printf("bad=%d\n", bad);
  return bad;
}
