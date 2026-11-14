//type:fn
//options:--c++17 --diag_error=cir_warning
//require:BACK_END_TYPE 3
// An array of data member pointer holders as a member: the library builds the
// null of the member's type element by element when it builds the null of the
// holder, so the array type is charged to the constant budget when it is
// introduced, whether a variable of it or a member of another type uses it
// (2^22 elements are over half of the budget).
struct M { int M::* p; };
struct Holder { M a[1 << 22]; };
Holder h;
int use() { return h.a[0].p == nullptr; }
