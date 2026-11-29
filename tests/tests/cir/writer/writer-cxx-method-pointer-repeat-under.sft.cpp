//type:rp
//options:--c++17 --gnu_version=150000 --g++:--c++17 --gnu_version=150000 --g++ -O2
//use_system_includes: true
//require:BACK_END_TYPE 3
// A pointer to a member function that needs a this adjustment (&C::g, B is the
// second base) puts the whole array in the library's lowered form: a GNU range
// designator that repeats a zero element 2 million times after it is charged
// 2 million leaves, under half of the budget (2^22 plus 8 per stream byte).
// The writer counts every entry of such an array (it does not know that the
// library now leaves a long zero tail out of the listed elements, M6.1d P1).
// The program runs: it compiles and links within the harness time limit (the
// lowering of the array was quadratic before P1) and the elements are right
// at both ends.  writer-cxx-method-pointer-repeat-negative has 2.3 million.
#include <stdio.h>

struct A { int a; };
struct B { int b; int g() { return b + 1; } };
struct C : A, B {};
struct P { int (C::*p)(); };
P arr[2000000] = { [0] = {&C::g}, [1 ... 1999999] = {} };

int main() {
  C c;

  c.b = 41;
  printf("%d %d %d %d\n", (c.*arr[0].p)(), arr[1].p == nullptr,
         arr[1000000].p == nullptr, arr[1999999].p == nullptr);
  return 0;
}
