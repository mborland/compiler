/* Host of cxx-p19-lowered-over-aligned.test: zt (an array of alignas(64)
   records in the lowered form) must be 64-byte aligned.  The two member
   functions the pointers refer to are defined here. */
#include <stdio.h>
extern char zt[];
int _ZN2B21gEi(void *self, int a) { return a; }
int _ZN2B11fEi(void *self, int a) { return a; }

int main(void) {
  int bad = ((unsigned long)zt % 64 != 0) ? 1 : 0;
  printf("bad=%d\n", bad);
  return bad;
}
