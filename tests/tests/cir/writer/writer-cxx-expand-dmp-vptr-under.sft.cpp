//type:rp
//options:--c++17 --diag_error=cir_warning:--c++17 --diag_error=cir_warning -O2
//require:BACK_END_TYPE 3
// Just under the bound of writer-cxx-expand-dmp-vptr-negative: 100,000
// polymorphic objects with an aligned member pointer, compiled and run.
struct S { int x; };
struct P {
  virtual void f();
  alignas(16) int S::*p;
};
void P::f() {}
P arr[100000];
int main() { return arr[0].p == nullptr ? 0 : 1; }
