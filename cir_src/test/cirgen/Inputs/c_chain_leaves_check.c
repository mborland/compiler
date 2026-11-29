/* Host of c-array-chain-leaves.test: arrays of records whose leaves are the
   address of a function or an address inside an array. */
#include <stdio.h>
int twice(int);
extern int tbl[8];
struct F { int (*f)(int); int i; };
struct T { int *p; int i; };
extern struct F fa[6];
extern struct T ta[6];
extern struct F fr[6];

int main(void) {
  int bad = 0;
  for (int k = 0; k < 6; ++k) {
    if (fa[k].f != twice || fa[k].i != k || fa[k].f(k) != 2 * k) bad |= 1;
    if (ta[k].p != &tbl[k] || ta[k].i != k) bad |= 2;
    if (fr[k].f != twice || fr[k].i != 7) bad |= 4;
  }
  printf("bad=%d\n", bad);
  return bad;
}
