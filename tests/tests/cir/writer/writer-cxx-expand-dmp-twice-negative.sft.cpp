//type:fn
//options:--c++17 --diag_error=cir_warning
//require:BACK_END_TYPE 3
// The type R[1 << 22][1] is over the constant budget by itself (the library
// lists every element of an array of records with a data member pointer), and
// the writer charges a type once, when a variable of it is defined.  A charge
// that does not fit must not mark the type as charged: both definitions are
// diagnosed (a, and b of the same type).  R[1] is introduced while R is still
// incomplete, so the levels are charged at the definition, not at the type.
struct R {
  int R::* m;
  R (*self)[1];
  int x;
};
R a[1 << 22][1];
R b[1 << 22][1];
int use() { return a[0][0].x + b[0][0].x; }
