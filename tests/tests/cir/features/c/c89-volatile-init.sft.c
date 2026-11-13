//type:rp
//options:--c99:--c99 -O2
//use_system_includes: true
//require:BACK_END_TYPE 3
/* The initialization of an object of volatile type is a volatile access
   (P-4): a volatile scalar is initialized by a volatile store, not by
   INIT_CONST, so that -O2 keeps it.  The values are checked here; the
   stores are checked by the stream golden
   tests/tests/cir/writer/writer-c-volatile-init.sft.c and, for members, by
   writer-cxx-volatile-init.sft.cpp; volatile aggregates initialized by a
   constant (stored element by element) by writer-c-volatile-agg.sft.c and
   writer-cxx-volatile-agg*.sft.cpp, and the cases that still warn by
   writer-cxx-volatile-agg-negative.sft.cpp (the row's note). */
#include <stdio.h>

static int calls;
static int next(void) { return ++calls * 10; }
static int target;

int main(void)
{
  volatile int c = 5;
  volatile int e = next();
  volatile int z = 0;
  volatile double d = 1.5;
  volatile unsigned char small = 200;
  int *volatile p = &target;
  int *volatile n = 0;
  static volatile int s = 7;
  int total;

  c = c + 1;
  total = c + e + z + (int)(d * 2) + small + (p == &target) + (n == 0) + s;
  printf("%d %d\n", total, calls);
  return total == 0;
}
