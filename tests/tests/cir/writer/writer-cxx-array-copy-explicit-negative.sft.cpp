//type:fn
//options:--c++17 --g++ --gnu_version=140000 --diag_error=cir_warning
//require:BACK_END_TYPE 3
// A member initializer that copies an array that is written out (a compound
// literal: a GNU extension) is not the copy of the member of the source object
// that the implicit copy constructor makes (writer-cxx-array-copy-run): it has
// its own source, and is diagnosed (the elements would be copied from the
// wrong array).  This constructor has no source parameter; the one with the
// source parameter is writer-cxx-array-copy-explicit-copyctor-negative.
// (complit12 of the GNU corpus is this case.)  --diag_error stops at the first
// error, so each shape has its own test.
struct M {
  M();
  M(const M &);
  ~M();
};
struct S {
  S();
  M m[1];
};
S::S() : m((M[1]){ M() }) {}
