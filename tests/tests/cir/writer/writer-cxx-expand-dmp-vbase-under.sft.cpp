//type:rp
//options:--c++17 --diag_error=cir_warning:--c++17 --diag_error=cir_warning -O2
//require:BACK_END_TYPE 3
// Just under the bound of writer-cxx-expand-dmp-vbase-negative: 500 objects of
// a class with a virtual base of 1000 data member pointers (about 500,000
// leaves), compiled through the library and run.
struct S { int x; };
struct V { int S::*p[1000]; };
struct D : virtual V {};
D a[500];
int main() { return a[0].p[0] == nullptr ? 0 : 1; }
