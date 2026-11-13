//type:fp
//options:--c++17
//require:BACK_END_TYPE 3
// The residue of the volatile aggregate initialization (P-4; see
// writer-cxx-volatile-agg and its negative test): each construct that the
// aggregate walker does not store with volatile accesses is a warning that the
// CIR back end does not support it (the recording shows each one), and the
// initialization keeps INIT_CONST or the zero fill.
struct S { volatile int a; int b; };
struct U { volatile int i; volatile float f; };
struct PM { int x; };
struct HasPM { volatile int a; int PM::* volatile m; };
void big() { volatile char buf[1 << 20] = {}; (void)buf; }
void big2() { volatile int arr[300] = { 1 }; (void)arr; }
void partial() { volatile int arr[4] = {1}; (void)arr; }
void empty() { S s{}; (void)s; }
void value_init() { volatile S s = S(); (void)s; }
void string() { volatile char str[] = "abc"; (void)str; }
void union_() { volatile U u = { 1 }; (void)u; }
void member_pointer() { HasPM h = { 1, &PM::x }; (void)h; }
