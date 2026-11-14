//type:fn
//options:--c++17 --diag_error=cir_warning
//require:BACK_END_TYPE 3
// The null constant of a polymorphic class has a leaf for the vptr, one for
// the member pointer and one for each padding member (here the 8 bytes before
// the 16-byte aligned member): a million P are about 5 million leaves, over
// half of the budget.  writer-cxx-expand-dmp-vptr-under has 100,000.
struct S { int x; };
struct P {
  virtual void f();
  alignas(16) int S::*p;
};
P arr[1000000];
int use() { return arr[0].p == nullptr; }
