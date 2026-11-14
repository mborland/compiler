//type:fp
//options:--c++17 --gnu_version=150000 --g++ --diag_error=cir_warning
//require:BACK_END_TYPE 3
//script:edg-cir-ecil-dump
// A pointer to a member function that needs a this adjustment (&C::g, B is the
// second base) puts the whole array in the library's lowered form, which lists
// every element, zero or not: a GNU range designator that repeats a zero
// element 2 million times after it is charged 2 million leaves, under half
// of the budget (2^22 plus 8 per stream byte).  The test is a stream golden (no
// lowering: upstream's translation of a constant array of aggregates is
// quadratic): the writer sends the constant, it does not diagnose it.  The writer counts every entry
// of such an array.  writer-cxx-method-pointer-repeat-negative has 2.3 million.
struct A { int a; };
struct B { int b; void g() {} };
struct C : A, B {};
struct P { void (C::*p)(); };
P arr[2000000] = { [0] = {&C::g}, [1 ... 1999999] = {} };
int use() { return arr[0].p != nullptr; }
