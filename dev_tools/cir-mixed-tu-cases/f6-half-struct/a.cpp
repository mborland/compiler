#include "common.h"

extern "C" {
void c_s1_arg(S1 s) { show_s("s1.arg", s); }
void c_s2_arg(S2 s) { show_s("s2.arg", s); }
void c_s3_arg(S3 s) { show_s("s3.arg", s); }
void c_s4_arg(S4 s) { show_s("s4.arg", s); }
void c_s5_arg(S5 s) { show_s("s5.arg", s); }
void c_s6_arg(S6 s) { show_s("s6.arg", s); }
void c_s7_arg(S7 s) { show_s("s7.arg", s); }
void c_s8_arg(int i, S8 s, double d)
{ show_i("s8.i", i); show_s("s8.arg", s); show_d("s8.d", d); }
S1 c_s1_ret(int k) { return mk_s1(k); }
S2 c_s2_ret(int k) { return mk_s2(k); }
S3 c_s3_ret(int k) { return mk_s3(k); }
S4 c_s4_ret(int k) { return mk_s4(k); }
S5 c_s5_ret(int k) { return mk_s5(k); }
S6 c_s6_ret(int k) { return mk_s6(k); }
S7 c_s7_ret(int k) { return mk_s7(k); }
S8 c_s8_ret(int k) { return mk_s8(k); }
S1 c_s1_pass(S1 s) { return s; }
S2 c_s2_pass(S2 s) { return s; }
S3 c_s3_pass(S3 s) { return s; }
S4 c_s4_pass(S4 s) { return s; }
S5 c_s5_pass(S5 s) { return s; }
S6 c_s6_pass(S6 s) { return s; }
S7 c_s7_pass(S7 s) { return s; }
S8 c_s8_pass(S8 s) { return s; }
}
