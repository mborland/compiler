//type:rp
//options:--c99:--c99 -O2
//use_system_includes: true
//require:BACK_END_TYPE 3
/* Large sparse array initializers just under the writer's share of the
   library's constant element budget (L1, M6.1b: ECIL_EXPAND_BASE and
   ECIL_EXPAND_PER_BYTE; the writer diagnoses at half of it, 2^21 elements
   plus 4 per stream byte).  The library materializes the elements up to the
   last one listed, so the four arrays cost 2^20 + 2^19 + 1 + 2^18 elements
   (the zeros array costs its one listed element): accepted and correct.  The
   over-the-limit side is writer-c-expand-over-negative. */
#include <stdio.h>

int big[1 << 20] = { [(1 << 20) - 1] = 7 };
long mid[1 << 19] = { [5] = 1, [(1 << 19) - 1] = 2 };
char zeros[1 << 28] = { 0 };          /* no listed element beyond the first */
static short tail[1 << 18] = { [0] = 3, [(1 << 18) - 1] = 4 };

int main(void)
{
  int failures = 0;

  if (big[(1 << 20) - 1] != 7 || big[0] != 0 || big[12345] != 0) ++failures;
  if (mid[5] != 1 || mid[(1 << 19) - 1] != 2 || mid[6] != 0) ++failures;
  if (zeros[0] != 0 || zeros[(1 << 28) - 1] != 0) ++failures;
  if (tail[0] != 3 || tail[(1 << 18) - 1] != 4 || tail[7] != 0) ++failures;
  if (failures == 0) puts("expand under ok");
  return failures != 0;
}
