//type:rp
//options:--c++17 --diag_error=cir_warning:--c++17 --diag_error=cir_warning -O2
//require:BACK_END_TYPE 3
// The vtable groups of the classes are charged to a budget of their own: a
// class has its base subobjects (one for itself, those of each non-virtual
// base once per path, and of each virtual base once) and the virtual function
// slots of the vtables of its group.  In a ladder (each class of level i
// derives from both classes of level i - 1, the first one its primary base)
// the group of a class doubles with every level: level 11 is just under it.
// Each root has 200 virtual functions.  The writer diagnoses the class that
// takes the sum over half of the budget (2^22 plus 8 per stream byte) and
// every class derived from it.  This side of the bound is compiled and run
// through the library, whose own budget (twice the writer's) it must pass.
// writer-cxx-vtable-ladder-negative has the other side of the bound.
#define A(M, p) M(p##0) M(p##1) M(p##2) M(p##3) M(p##4) M(p##5) M(p##6) M(p##7) M(p##8) M(p##9)
#define B(M, p) A(M, p##0) A(M, p##1) A(M, p##2) A(M, p##3) A(M, p##4) A(M, p##5) A(M, p##6) A(M, p##7) A(M, p##8) A(M, p##9)
#define VF(n) virtual void f##n() {}
#define VG(n) virtual void g##n() {}
struct A0 { B(VF, a) B(VF, b) int a; };
struct B0 { B(VG, c) B(VG, d) int b; };
struct A1 : A0, B0 { int x1; };
struct B1 : A0, B0 { int y1; };
struct A2 : A1, B1 { int x2; };
struct B2 : A1, B1 { int y2; };
struct A3 : A2, B2 { int x3; };
struct B3 : A2, B2 { int y3; };
struct A4 : A3, B3 { int x4; };
struct B4 : A3, B3 { int y4; };
struct A5 : A4, B4 { int x5; };
struct B5 : A4, B4 { int y5; };
struct A6 : A5, B5 { int x6; };
struct B6 : A5, B5 { int y6; };
struct A7 : A6, B6 { int x7; };
struct B7 : A6, B6 { int y7; };
struct A8 : A7, B7 { int x8; };
struct B8 : A7, B7 { int y8; };
struct A9 : A8, B8 { int x9; };
struct B9 : A8, B8 { int y9; };
struct A10 : A9, B9 { int x10; };
struct B10 : A9, B9 { int y10; };
struct A11 : A10, B10 { int x11; };
struct B11 : A10, B10 { int y11; };
A11 a_obj;
int main() { return a_obj.x11 != 0; }
