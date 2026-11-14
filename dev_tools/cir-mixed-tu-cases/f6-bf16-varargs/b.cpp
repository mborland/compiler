#include "common.h"

int main()
{
  c_va(1, mk(0));
  c_va(3, mk(1), mk(2), mk(3));
  c_va(9, mk(0), mk(1), mk(2), mk(3), mk(4), mk(5), mk(6), mk(7), mk(0));
  c_va_mixed("iTdTlT", 5, mk(1), 2.5, mk(2), 99L, mk(3));
  c_va_mixed("TTTTTTTTTTi", mk(0), mk(1), mk(2), mk(3), mk(4), mk(5), mk(6),
             mk(7), mk(0), mk(1), 42);
#if 0
  std::printf("direct %g\n", (double)mk(4));
  std::printf("promoted %g\n", mk(4));
#endif
  return 0;
}
