//type:fp
//options:--c++17
//require:BACK_END_TYPE 3
// More residue of the volatile initialization (P-4; see
// writer-cxx-volatile-agg-residue): a volatile object of a class type copied
// as a whole, and a volatile pointer to a member function, are stored by plain
// stores, so the CIR back end warns that it does not support them.  A pointer
// to a data member is stored volatile (writer-cxx-volatile-init).  A volatile
// vector or complex object is already unsupported as a whole (the function
// that uses one is dropped with its reason).
struct S { int x; int y; void m(); };
void record(const S &s1) { volatile S s2 = s1; (void)s2; }
void method() { void (S::* volatile pf)() = &S::m; (void)pf; }
