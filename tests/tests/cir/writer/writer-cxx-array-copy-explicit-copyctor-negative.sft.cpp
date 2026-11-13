//type:fn
//options:--c++17 --g++ --gnu_version=140000 --diag_error=cir_warning
//require:BACK_END_TYPE 3
// The shape of writer-cxx-array-copy-explicit-negative in a copy constructor:
// S(const S &o) has a source parameter, but its member initializer copies a
// compound literal, not o.m.  The writer must not take o.m as the source (it
// did not diagnose the front end's explicit source, source_expr, in the first
// version of the member copy and would have copied the wrong array): the
// definition is diagnosed.
struct M {
  M();
  M(const M &);
  ~M();
};
struct S {
  S(const S &o);
  M m[1];
};
S::S(const S &o) : m((M[1]){ M() }) {}
