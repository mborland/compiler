//type:rp
//options:--gcc:--gcc -O2
//use_system_includes: true
//require:BACK_END_TYPE 3
/* A repeated aggregate is charged every repeat (see writer-c-expand-nested-
   repeat-negative): 1400 * 1400 = 1,960,000 elements are just under half of
   the library's budget (2^22 plus 8 per stream byte), accepted and correct. */
#include <stdio.h>

int a[1400][1400] = { [0 ... 1399] = { [0 ... 1399] = 3 } };

int main(void)
{
  int failures = 0;

  if (a[0][0] != 3 || a[1399][1399] != 3 || a[700][5] != 3) ++failures;
  if (failures == 0) puts("nested repeat ok");
  return failures != 0;
}
