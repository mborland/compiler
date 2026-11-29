//type:fn
//options:--c++17 --gnu_version=150000 --g++ --diag_error=cir_warning --cir_max_depth=6
//require:BACK_END_TYPE 3
// Depth limit (M6.1d): nested aggregates of three levels initialized with run-
// time values (AGG_INIT), and as a constant (C_AGG).  The writer counts the
// brackets of the stream exactly as the library does.  The run test sets
// --cir_max_depth to the depth of this source and must compile and run; its
// negative twin sets it one less and is diagnosed.
struct P { int a[2]; };
struct Q { P p[2]; };
struct R { Q q[2]; int z; };
int g(int v) { return v + 1; }
R gr = { { {{ {{1, 2}}, {{3, 4}} }}, {{ {{5, 6}}, {{7, 8}} }} }, 5};
int f(int x) {
  R r = { { {{ {{1, x}}, {{g(x), 3}} }}, {{ {{5, 6}}, {{7, 8}} }} }, 4};
  int k[2][2] = {{x, g(x)}, {3, 4}};
  return r.z + k[1][1] + r.q[0].p[1].a[0] + gr.q[1].p[1].a[1];
}
int use() { return f(1); }
