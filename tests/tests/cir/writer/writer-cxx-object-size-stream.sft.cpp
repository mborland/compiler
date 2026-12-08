//type:fp
//options:--g++ --c++17 --gnu_version=140000
//require:BACK_END_TYPE 3
//script:edg-cir-ecil-dump
// __builtin_object_size of a member access in C++ (M6.2, W): an address
// computation is sent (&s.m, &p->m, the decay of a member array, also of a base
// class that is not virtual), and what reads memory to find the object is the
// unknown constant: a reference member (reading it reads the pointer it is), and a
// member of a virtual base (the offset is in the object).
typedef decltype(sizeof 0) size_t;
struct A { int a; char arr[8]; };
struct B : A { int b; };
struct R { int &ref; char arr[8]; };
struct V { int v; char varr[8]; };
struct D : virtual V { int d; };
size_t member(A *p) { return __builtin_object_size(&p->a, 0); }
size_t array(A *p) { return __builtin_object_size(p->arr, 0); }
size_t base(B *p) { return __builtin_object_size(p->arr, 0); }
size_t objarr(A &a) { return __builtin_object_size(a.arr, 1); }
size_t uref(R *p) { return __builtin_object_size(&p->ref, 0); }
size_t uref_read(R *p) { return __builtin_object_size(&p->ref + 1, 0); }
size_t uvbase(D *p) { return __builtin_object_size(p->varr, 0); }
size_t uvbase_addr(D *p) { return __builtin_object_size(&p->v, 0); }
