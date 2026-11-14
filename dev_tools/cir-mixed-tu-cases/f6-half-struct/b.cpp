#include "common.h"

int main()
{
  c_s1_arg(mk_s1(1));
  c_s2_arg(mk_s2(1));
  c_s3_arg(mk_s3(1));
  c_s4_arg(mk_s4(1));
  c_s5_arg(mk_s5(1));
  c_s6_arg(mk_s6(1));
  c_s7_arg(mk_s7(1));
  c_s8_arg(5, mk_s8(2), 6.5);
  show_s("s1.ret", c_s1_ret(3));
  show_s("s2.ret", c_s2_ret(3));
  show_s("s3.ret", c_s3_ret(3));
  show_s("s4.ret", c_s4_ret(3));
  show_s("s5.ret", c_s5_ret(3));
  show_s("s6.ret", c_s6_ret(3));
  show_s("s7.ret", c_s7_ret(3));
  show_s("s8.ret", c_s8_ret(3));
  show_s("s1.pass", c_s1_pass(mk_s1(4)));
  show_s("s2.pass", c_s2_pass(mk_s2(4)));
  show_s("s3.pass", c_s3_pass(mk_s3(4)));
  show_s("s4.pass", c_s4_pass(mk_s4(4)));
  show_s("s5.pass", c_s5_pass(mk_s5(4)));
  show_s("s6.pass", c_s6_pass(mk_s6(4)));
  show_s("s7.pass", c_s7_pass(mk_s7(4)));
  show_s("s8.pass", c_s8_pass(mk_s8(4)));
  return 0;
}
