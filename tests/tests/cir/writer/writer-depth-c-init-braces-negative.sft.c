//type:fn
//options:--gcc --diag_error=cir_warning --cir_max_depth=23
//require:BACK_END_TYPE 3
// Depth limit (M6.1d): a constant initializer with 24 nested braces (C_AGG),
// in C.  The writer counts the brackets of the stream exactly as the library
// does.  The run test sets --cir_max_depth to the depth of this source and
// must compile and run; its negative twin sets it one less and is diagnosed.
struct S1 { int a; };
struct S2 { struct S1 s; };
struct S3 { struct S2 s; };
struct S4 { struct S3 s; };
struct S5 { struct S4 s; };
struct S6 { struct S5 s; };
struct S7 { struct S6 s; };
struct S8 { struct S7 s; };
struct S9 { struct S8 s; };
struct S10 { struct S9 s; };
struct S11 { struct S10 s; };
struct S12 { struct S11 s; };
struct S13 { struct S12 s; };
struct S14 { struct S13 s; };
struct S15 { struct S14 s; };
struct S16 { struct S15 s; };
struct S17 { struct S16 s; };
struct S18 { struct S17 s; };
struct S19 { struct S18 s; };
struct S20 { struct S19 s; };
struct S21 { struct S20 s; };
struct S22 { struct S21 s; };
struct S23 { struct S22 s; };
struct S24 { struct S23 s; };
struct S24 g = {{{{{{{{{{{{{{{{{{{{{{{{5}}}}}}}}}}}}}}}}}}}}}}}};
int f(int x) { return g.s.s.s.s.s.s.s.s.s.s.s.s.s.s.s.s.s.s.s.s.s.s.s.a + x; }
int use(void) { return f(1); }
