#include "common.h"

extern "C" {
T c_ret(int k) { return mk(k); }
T c_ret_pass(T a) { return a; }
T c_ret_select(int s, T a, T b) { return s ? a : b; }
}
