//type:fp
//options:--c++17
//require:BACK_END_TYPE 3
//script:edg-cir-ecil-dump
// A volatile aggregate initialized by a constant (P-4, the rest of the
// scalar fix of writer-cxx-volatile-init): INIT_CONST cannot say volatile, so
// an automatic object, a temporary, a new expression or a member initializer
// whose type has volatile scalar elements (at most 256) is initialized by
// the aggregate walker: AGG_INIT_BEGIN, AGG_SEL i, the value, and a volatile
// STORE for each volatile element; the nonvolatile elements of the same
// aggregate keep INIT_CONST.  A volatile member initialized by an expression
// is stored volatile too.  Static storage keeps its static initialization.
struct S { volatile int a; int b; };
struct N { S s; volatile short t[2]; };
struct M { volatile int arr[3]; S s; M() : arr{1, 2, 3}, s{4, 5} {} };
extern int g();
volatile S gs = { 7, 8 };
volatile int garr[2] = { 1, 2 };
void automatic() {
  volatile int arr[3] = {1, 2, 3};
  S s1 = {1, 2};
  volatile S s2 = {3, 4};
  S s3 = {g(), 5};
  N n = {{1, 2}, {3, 4}};
  const S s5 = {6, 7};
  (void)arr; (void)s1; (void)s2; (void)s3; (void)n; (void)s5;
}
void heap() {
  volatile int (*p)[2] = new volatile int[2][2]{{1, 2}, {3, 4}};
  S *q = new S{1, 2};
  delete[] p;
  delete q;
}
void statics() {
  static volatile int counter = 5;
  static volatile int garr2[2] = {1, 2};
  counter = counter + 1;
  (void)garr2;
}
void plain() {
  int arr[3] = {1, 2, 3};
  struct P { int a; int b; } p = {1, 2};
  (void)arr; (void)p;
}
