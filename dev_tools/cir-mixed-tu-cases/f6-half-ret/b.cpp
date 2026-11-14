#include "common.h"

int main()
{
  for (int k = 0; k < 8; ++k) show("ret", c_ret(k));
  show("pass", c_ret_pass(mk(2)));
  show("select1", c_ret_select(1, mk(3), mk(4)));
  show("select0", c_ret_select(0, mk(3), mk(4)));
  T (*volatile fp)(int) = c_ret;
  show("indirect", fp(5));
  T (*volatile fp2)(T) = c_ret_pass;
  show("indirect_pass", fp2(mk(6)));
  return 0;
}
