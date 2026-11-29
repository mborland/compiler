/* Host of c-array-chain-slice-asm-label.test: the array A has 5,000 entries
   (a chain the library slices) and X, which carries the name of the first
   helper of the slicing as an asm label, is a different, intact, array. */
#include <stdio.h>
int twice(int);
struct R { int (*f)(int); int i; };
extern struct R X[1024] __asm__("__edg_slice.A.0.0");
extern struct R A[5000];

int main(void) {
  int bad = 0;
  for (int k = 0; k < 5000; ++k)
    if (A[k].f != twice || A[k].i != 7) bad |= 1;
  for (int k = 0; k < 1024; ++k)
    if (X[k].f != 0 || X[k].i != 0) bad |= 2;
  printf("bad=%d\n", bad);
  return bad;
}
