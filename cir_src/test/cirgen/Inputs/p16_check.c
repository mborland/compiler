/* Host of p16-over-aligned-zero-tail.test: the global must be 64-byte
   aligned, its first element 1 and the rest 0. */
#include <stdio.h>
struct S { int x; char pad[60]; } __attribute__((aligned(64)));
extern struct S a[100];

int main(void) {
  int bad = 0;
  if (((unsigned long)&a) % 64 != 0) bad |= 1;
  if (a[0].x != 1) bad |= 2;
  for (int i = 1; i < 100; ++i)
    if (a[i].x != 0) bad |= 4;
  printf("bad=%d\n", bad);
  return bad;
}
