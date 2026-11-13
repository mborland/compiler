//type:fn
//options:--c++17 --diag_error=cir_warning
//require:BACK_END_TYPE 3
// The library lists every element of an array constant whose element is a
// pointer to a data member (its null is not zero bytes), and builds the null
// of the type once: four arrays of 2^20 member pointers with one listed element
// cost 5 * 2^20 elements, over the budget of a small stream (2^22 plus 8 per
// byte).  The writer charges the count at the end of each such constant and
// the type once, diagnoses the second array (the first alone is exactly half
// of the base) and the ones after it.  writer-cxx-expand-dmp-under has the
// cases that fit.
struct S { int x; };
int S::* a[1 << 20] = { &S::x };
int S::* b[1 << 20] = { &S::x };
int S::* c[1 << 20] = { &S::x };
int S::* d[1 << 20] = { &S::x };
int use() { return a[0] == b[1]; }
