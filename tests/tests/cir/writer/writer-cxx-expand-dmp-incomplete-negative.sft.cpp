//type:fn
//options:--c++17 --diag_error=cir_warning
//require:BACK_END_TYPE 3
// R2's reproducer for the member pointer arrays (writer-cxx-expand-dmp-
// cumulative-negative with arrays of arrays): R has a data member pointer and
// a pointer to R[1] (so the array type R[1] is introduced while R is still
// incomplete and does not get the fact that its element has a data member
// pointer).  The writer decides from the innermost element, as the library
// does (every element of every level is listed), and charges the leaves of
// its null constant (R has three: the member pointer and its two other
// members), so four arrays of 2^18 R[1] are over the budget at the second
// one.
struct R {
  int R::* m;
  R (*self)[1];
  int x;
};
R a[1 << 18][1] = { { { &R::x } } };
R b[1 << 18][1] = { { { &R::x } } };
R c[1 << 18][1] = { { { &R::x } } };
R d[1 << 18][1] = { { { &R::x } } };
int use() { return a[0][0].m == b[1][0].m; }
