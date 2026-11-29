//type:rp
//options:--c++20 --gnu_version=150000 --g++:--c++20 --gnu_version=150000 --g++ -O2
//use_system_includes: true
//require:BACK_END_TYPE 3
// A C++20 constexpr default constructor makes the front end constant-
// initialize the array as a repeat of one element that holds a pointer to a
// member function with an adjustment (the lowered form) and an int: 1 million
// elements are 2 million leaves, under half of the budget (2^22 plus 8 per
// stream byte).  Every element is non-zero, so the library lists them all and
// builds one constant of a million aggregates (M6.1d P2: the chain of
// insertvalue is sliced).  The program runs within the harness time limit and
// the first, a middle and the last element are right.  (A call through the
// pointer is not checked: the front end drops the this adjustment of a pointer
// to a member function that comes from a default member initializer, in every
// configuration; see the report of M6.1d.)
// writer-cxx-constexpr-ctor-array-negative has 1.2 million.
#include <stdio.h>

struct A { int a; };
struct B { int b; int g() { return b + 1; } };
struct C : A, B {};
struct P {
  int (C::*p)() = &C::g;
  int x = 7;
  constexpr P() {}
};
P arr[1000000];

int main() {
  arr[1].x = 8;
  printf("%d %d %d %d %d\n", arr[0].p != nullptr, arr[999999].p == arr[0].p,
         arr[0].x, arr[1].x, arr[999999].x);
  return 0;
}
