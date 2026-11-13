//type:fn
//options:--c++17 --diag_error=cir_warning
//require:BACK_END_TYPE 3
// A zero-initialized local array of pointers to data members (R has no
// constructor, the locals are value-initialized by the library with the null
// member pointer, element by element): the writer charges the count of each
// array level of the type of a local, once per type, like the library.  The
// two types here (2^20 and 2^21 elements of R[1]) are over the budget together.
struct R {
  int R::* m;
  R (*self)[1];
  int x;
};
int use() {
  R a[1 << 20][1] = {};
  R b[1 << 21][1] = {};
  return a[0][0].m == b[1][0].m;
}
