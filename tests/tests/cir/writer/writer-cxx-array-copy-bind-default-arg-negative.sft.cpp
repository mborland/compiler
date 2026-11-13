//type:fn
//options:--c++20 --diag_error=cir_warning
//require:BACK_END_TYPE 3
// The structured binding of an array copies each element with the element's
// copy constructor and the array expression as the source; a copy constructor
// with a default argument (E(const E &, int = 0)) needs the argument built for
// each element, which the array copy does not do: diagnosed ("the copy of an
// array of objects").  The implicit copy of a member (E with a default
// argument in writer-cxx-array-copy-default-arg-run) is supported.
struct E {
  E();
  E(const E &, int = 0);
  ~E();
};
void f(E (&arr)[2]) { auto [a, b] = arr; (void)a; (void)b; }
