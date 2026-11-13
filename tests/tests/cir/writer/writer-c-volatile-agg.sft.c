//type:fp
//options:--c99
//require:BACK_END_TYPE 3
//script:edg-cir-ecil-dump
/* The C side of writer-cxx-volatile-agg: automatic aggregates with volatile
   elements are initialized element by element with volatile STOREs (at most
   256 of them); a static keeps its static initialization. */
struct S { volatile int a; int b; };
struct T { struct S s[2]; volatile unsigned char c[3]; };
extern int g(void);
struct S gs = { 1, 2 };
void f(void) {
  volatile int arr[3] = { 1, 2, 3 };
  struct S s1 = { 1, 2 };
  volatile struct S s2 = { 3, 4 };
  struct T t = { { { 1, 2 }, { 3, 4 } }, { 5, 6, 7 } };
  struct S s3 = { g(), 9 };
  int plain[2] = { 1, 2 };
  (void)arr; (void)s1; (void)s2; (void)t; (void)s3; (void)plain;
}
