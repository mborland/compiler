//type:fn
//options:--c++17 --diag_error=cir_warning
//require:BACK_END_TYPE 3
// An array of pointers to data members has a non-zero null, so the library
// builds its zero element by element (and charges the elements to the
// constant budget even for a declaration).  The writer charges the count of
// such an array when it introduces the type and diagnoses one over half of
// the budget.  The small array next to it is fine.
struct S { int x; };
int S::* small[1 << 10];
int S::* big[1 << 22];
int use() { return small[1] == 0 && big[2] == 0; }
