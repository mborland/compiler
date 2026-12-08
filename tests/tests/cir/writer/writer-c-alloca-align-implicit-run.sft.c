//type:rp
//options:--gcc --gnu_version=40600:--gcc --gnu_version=40600 -O2
//use_system_includes: true
//require:BACK_END_TYPE 3
/* With an old --gnu_version the front end declares __builtin_alloca_with_align
   implicitly, returning int (M6.2): BUILTIN alloca_aligned (and alloca) need a
   pointer result, so the writer sends one and converts it to int (the pointer is
   cut to its low 32 bits: only whether it is not null is looked at).  The
   output is compared with gcc's. */
#include <stdio.h>

int main(void)
{
  volatile unsigned long n = 24;
  int a = __builtin_alloca_with_align(n, 512) != 0;
  int b = __builtin_alloca_with_align(n, 128) != 0;

  printf("%d %d\n", a, b);
  return 0;
}
