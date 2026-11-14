//type:fn
//options:--c++17 --diag_error=cir_warning
//require:BACK_END_TYPE 3
// The null constant of a union is that of its first member that owns bytes:
// a zero-width bit-field owns none, so it is p, an array of 1000 data member
// pointers; 5000 unions are about 5 million leaves, over half of the budget.
// Counting the bit-field as the first member would give 5000 x 2.
struct S { int x; };
union U { int : 0; int S::*p[1000]; };
U a[5000];
int use() { return a[0].p[0] == nullptr; }
