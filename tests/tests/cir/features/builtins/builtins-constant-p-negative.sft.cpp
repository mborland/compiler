//type:rp
//options:--g++ --c++20:--g++ --c++20 -O2
//use_system_includes: true
//require:BACK_END_TYPE 3
// __builtin_constant_p in a C++20 constexpr function (M6.2, C1; the file keeps
// its old name: it was the negative test of the call's diagnostic).  The front
// end keeps the call in the function's body.  In a constant expression it
// answers 1 for a constant operand; at run time the call reaches the back
// end, which answers 0, as g++ does for an operand it cannot prove constant
// (a value read from a volatile object, here).  The output is compared with
// g++ at -O0 and -O2.
#include <stdio.h>

constexpr int pick(int n) { return __builtin_constant_p(n) ? 1 : 2; }

constexpr int compile_time = pick(3);  /* 1, in the constant evaluator */
static_assert(pick(3) == 1, "a constant operand");

static volatile int source = 5;

__attribute__((noinline)) int use(int v) { return pick(v); }

int main()
{
  int v = source;

  printf("compile_time %d\n", compile_time);
  printf("run time %d\n", use(v));
  printf("run time direct %d\n", pick(v));
  return 0;
}
