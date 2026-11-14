//type:fn
//options:--c++17 --gnu_version=150000 --g++ --diag_error=cir_warning
//require:BACK_END_TYPE 3
// A pointer to a member function that needs a this adjustment (&C::g, B is the
// second base) puts the whole array in the library's lowered form, which lists
// every element, zero or not: a GNU range designator that repeats a zero
// element 2.3 million times after it is charged 2.3 million leaves, over half
// of the budget (2^22 plus 8 per stream byte).  The writer counts every entry
// of such an array.  writer-cxx-method-pointer-repeat-under has 2 million.
struct A { int a; };
struct B { int b; void g() {} };
struct C : A, B {};
struct P { void (C::*p)(); };
P arr[2300000] = { [0] = {&C::g}, [1 ... 2299999] = {} };
int use() { return arr[0].p != nullptr; }
