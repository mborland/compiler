//type:fp
//options:--gcc --gnu_version=150000
//require:BACK_END_TYPE 3
//script:edg-cir-ecil-dump
/* __builtin_assume_aligned (M6.2, X2) is its pointer operand: the alignment
   and the offset only state an assumption that the code generator may ignore,
   and they are not evaluated when they have no side effect (a constant, a
   variable).  An operand with a side effect is not translated (the function
   is dropped with a reason): its evaluation cannot be left out. */
extern int g(void);
unsigned char *a_two(unsigned char *p) { return __builtin_assume_aligned(p, 16); }
unsigned char *a_three(unsigned char *p) {
  return __builtin_assume_aligned(p, 16, 4);
}
unsigned char *a_var(unsigned char *p, unsigned long n) {
  return __builtin_assume_aligned(p, n);
}
int a_load(int *p) {
  int *q = __builtin_assume_aligned(p, 8);
  return *q;
}
unsigned char *a_effect(unsigned char *p) {
  return __builtin_assume_aligned(p, g());
}
