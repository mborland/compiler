//type:fp
//options:--c++17
//require:BACK_END_TYPE 3
//script:edg-cir-ecil-dump
// The copy or move constructor of a class with an array member of class
// objects (non-trivial elements) copies the elements one by one with the
// source element implied: each element of the destination is constructed from
// the element of the source at the same index (the destination base, the
// source base and the element pointer are kept in locals, and the source is
// base + (element - destination base)).  The implicit constructors, the
// defaulted ones and a nested array are all translated since M6.1b (the
// writer used to drop them, P-5; the run test is writer-cxx-array-copy-run).
// The assignment operators, and arrays of trivially copyable elements, are
// unchanged.
struct E {
  int v;
  E() : v(0) {}
  E(const E &o) : v(o.v + 1) {}
  E(E &&o) : v(o.v + 10) {}
  E &operator=(const E &o) { v = o.v + 100; return *this; }
};
struct Implicit { E items[2]; };
struct Defaulted {
  E items[2];
  Defaulted() {}
  Defaulted(const Defaulted &) = default;
};
struct Nested { int n; E items[2][2]; };
struct P { int x, y; };
struct Plain { P ps[3]; int n[4]; };
Implicit copy_implicit(const Implicit &b) { return b; }
Implicit move_implicit(Implicit &b) { return static_cast<Implicit &&>(b); }
Defaulted copy_defaulted(const Defaulted &b) { return b; }
Nested copy_nested(const Nested &b) { return b; }
Plain copy_plain(const Plain &b) { return b; }
void assign_implicit(Implicit &a, const Implicit &b) { a = b; }
