#include "common.h"

int main()
{
  c_args1(mk(0));
  c_args_mixed(11, mk(1), 2.5, mk(2), 3.5f, 1234567890123L, mk(3));
  c_args_many(mk(0), 1, mk(1), 2, mk(2), 3, mk(3), 4, mk(4), 5, mk(5), 6,
              mk(6), 7, mk(7), 8, mk(8), 9.5, mk(9), 10.5, 11.5, 12.5, 13.5,
              14.5);
  return 0;
}
