//type:rp
//options:--gcc --gnu_version=150000:--gcc --gnu_version=150000 -O2
//use_system_includes: true
//require:BACK_END_TYPE 3
/* __builtin_assume_aligned run (M6.2, X2): the call is its pointer.  The
   result is used to load, to store and in a memcpy (the shapes of the corpus
   tests store_merging_19, pr103266 and pr112711), with the alignment and
   offset operands constants and variables; the output is compared with gcc's
   at -O0 and -O2. */
#include <stdio.h>
#include <string.h>

static unsigned load32(const unsigned char *p)
{
  unsigned v;

  memcpy(&v, __builtin_assume_aligned(p, 1), sizeof v);
  return v;
}

static void store16(unsigned char *buf, const unsigned char *tab)
{
  unsigned v;

  tab = __builtin_assume_aligned(tab, 2);
  buf = __builtin_assume_aligned(buf, 2);
  v = tab[1] ^ (tab[0] << 8);
  buf[0] = ~(v >> 8);
  buf[1] = ~v;
}

static int *with_variable(int *p, unsigned n)
{
  return __builtin_assume_aligned(p, n, 0);
}

int main(void)
{
  unsigned char a[16] __attribute__((aligned(16))) = { 7, 0, 0, 7, 1, 2, 3, 4 };
  unsigned char out[2] __attribute__((aligned(2)));
  int *ip = with_variable((int *)a, 8);
  int *jp = __builtin_assume_aligned((int *)(a + 4), 4, 0);

  printf("load %x %x\n", load32(a), load32(a + 4));
  store16(out, a + 4);
  printf("store %d %d\n", out[0], out[1]);
  printf("same %d %d %x\n", ip == (int *)a, jp == (int *)(a + 4), *jp);
  return 0;
}
