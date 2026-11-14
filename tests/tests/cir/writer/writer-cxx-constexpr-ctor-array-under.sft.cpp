//type:fp
//options:--c++20 --gnu_version=150000 --g++ --diag_error=cir_warning
//require:BACK_END_TYPE 3
//script:edg-cir-ecil-dump
// A C++20 constexpr default constructor makes the front end constant-
// initialize the array as a repeat of one element that holds a pointer to a
// member function with an adjustment (the lowered form: every element is
// listed) and an int: 1 million elements are 2 million leaves, under half of the
// budget (2^22 plus 8 per stream byte).  writer-cxx-constexpr-ctor-array-negative
// has 1.2 million.
struct A { int a; };
struct B { int b; void g() {} };
struct C : A, B {};
struct P { void (C::*p)() = &C::g; int x = 0; constexpr P() {} };
P arr[1000000];
int use() { return arr[1].x; }
