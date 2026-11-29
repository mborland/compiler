//type:fn
//options:--c++17 --gnu_version=150000 --g++ --diag_error=cir_warning --cir_max_depth=2
//require:BACK_END_TYPE 3
// Depth limit (M6.1d): an array with 8 dimensions of class objects
// (ARRAY_CTOR, ARRAY_DTOR).  The writer counts the brackets of the stream
// exactly as the library does.  The run test sets --cir_max_depth to the depth
// of this source and must compile and run; its negative twin sets it one less
// and is diagnosed.
static int live;
struct D { int v; D() : v(1) { ++live; } ~D() { --live; } };
int f(int x) {
  D a[2][2][2][2][2][2][2][2];
  return x + live;
}
int use() { return f(0); }
