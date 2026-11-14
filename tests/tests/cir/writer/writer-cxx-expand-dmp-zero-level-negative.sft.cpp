//type:fn
//options:--c++17 --g++ --gnu_version=150000 --diag_error=cir_warning
//require:BACK_END_TYPE 3
// A level of size 0 still has one leaf (the library floors every level of the
// null constant at 1, from the inside out): int S::* [4][2000000][0] is
// 4 x 2000000 leaves, over half of the budget; a product floored only at the
// end would give 2,000,000 x 0 x 4 = 0.
struct S { int x; };
int S::* a[4][2000000][0];
int use() { return a[0][0] == 0; }
