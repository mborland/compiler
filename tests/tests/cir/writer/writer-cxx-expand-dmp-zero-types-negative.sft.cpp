//type:fn
//options:--c++17 --g++ --gnu_version=150000 --diag_error=cir_warning
//require:BACK_END_TYPE 3
// A level of size 0 of data member pointers is charged at least 1 leaf, as the
// library does (it floors every level of a null constant at 1).  The array of
// 2097668 data member pointers is just under the budget (2^22 plus 8 per
// stream byte, halved), with room for about 600 more leaves; 620 classes with
// an int C::* z[0] each then pass it, and the last 20 are dropped.  Charged 0
// each, as before M6.1d, they would all be accepted.  The classes and arrays
// are made by macros.  The margin is a few bytes of the stream header: if the
// header changes, move N.  writer-cxx-expand-dmp-zero-types-under has 500.
struct A { int x; };
int A::* big[2097668];
#define S(a, b, c, d) struct C##a##b##c##d { int x; }; \
                      int C##a##b##c##d::* z##a##b##c##d[0];
#define R3(a, b, c) S(a,b,c,0) S(a,b,c,1) S(a,b,c,2) S(a,b,c,3) S(a,b,c,4) \
                    S(a,b,c,5) S(a,b,c,6) S(a,b,c,7) S(a,b,c,8) S(a,b,c,9)
#define R2(a, b) R3(a,b,0) R3(a,b,1) R3(a,b,2) R3(a,b,3) R3(a,b,4) \
                 R3(a,b,5) R3(a,b,6) R3(a,b,7) R3(a,b,8) R3(a,b,9)
R2(0,0)
R2(0,1)
R2(0,2)
R2(0,3)
R2(0,4)
R2(0,5)
R3(0,6,0)
R3(0,6,1)
int use() { return big[0] == 0; }
