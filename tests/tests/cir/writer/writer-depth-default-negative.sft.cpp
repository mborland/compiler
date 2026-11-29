//type:fn
//options:--c++17 --gnu_version=150000 --g++ --diag_error=cir_warning
//require:BACK_END_TYPE 3
// Depth limit at the library default (M6.1d): a function of 4096 nested
// blocks inside its own body block, made by macros, so 4097 brackets are
// open at the deepest point.  The limit is ECIL_MAX_DEPTH_DEFAULT (4096
// when this was generated); the run test is exactly at it and compiles and
// runs, the negative twin is one over and is diagnosed.  Regenerate with
// gen_depth_tests.py --default when the constant changes.
#define B1(x) { x }
#define B2(x) B1(B1(x))
#define B4(x) B2(B2(x))
#define B8(x) B4(B4(x))
#define B16(x) B8(B8(x))
#define B32(x) B16(B16(x))
#define B64(x) B32(B32(x))
#define B128(x) B64(B64(x))
#define B256(x) B128(B128(x))
#define B512(x) B256(B256(x))
#define B1024(x) B512(B512(x))
#define B2048(x) B1024(B1024(x))
#define B4096(x) B2048(B2048(x))
int f(int x) {
  B4096(x += 1;)
  return x;
}
int use() { return f(1); }
