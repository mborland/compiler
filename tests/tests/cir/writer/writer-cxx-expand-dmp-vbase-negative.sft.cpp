//type:fn
//options:--c++17 --diag_error=cir_warning
//require:BACK_END_TYPE 3
// The null constant of a class that has a virtual base is built for the
// complete object, which holds the virtual base too: D has one leaf for its
// vptr, those of V (1000 data member pointers) and its padding, so 5000 D are
// about 5 million leaves, over half of the budget.  A count that left out the
// virtual base would give 5000.  writer-cxx-expand-dmp-vbase-under has 500.
struct S { int x; };
struct V { int S::*p[1000]; };
struct D : virtual V {};
D a[5000];
int use() { return a[0].p[0] == nullptr; }
