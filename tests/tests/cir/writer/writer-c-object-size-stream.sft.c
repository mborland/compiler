//type:fp
//options:--c11 --gnu_version=140000
//require:BACK_END_TYPE 3
//script:edg-cir-ecil-dump
/* __builtin_object_size and __builtin_dynamic_object_size (M6.2, O1).  A
   pointer that has no side effects and cannot trap is sent: the pointer,
   CONST_INT of the kind (0 to 2; bit 2 for the dynamic form), BUILTIN
   object_size (id 18, 2 operands) with the size_t result.  Type 3, and a
   pointer that is not evaluated (a call, a read through a pointer, a
   division, a volatile read, a read of a member through a pointer), are the
   unknown constant: all ones for types 0 and 1, 0 for types 2 and 3; the
   pointer is never evaluated.  Address computations read nothing: &q[i],
   &ps->m, ps->arr (the decay of a member array), s.arr, and ps->arr + 3 are
   sent. */
typedef unsigned long size_t;
struct S { char head; char arr[16]; char *ptr; char deep[3][4][5][2]; };
extern struct S gs;
extern char buf[64];
extern char *volatile vp;
extern char *gp;
extern int bump(void);
size_t t0(char *p) { return __builtin_object_size(p, 0); }
size_t t1(char *p) { return __builtin_object_size(p + 2, 1); }
size_t t2(char *p) { return __builtin_object_size(p, 2); }
size_t t3(char *p) { return __builtin_object_size(p, 3); }
size_t tbuf(void) { return __builtin_object_size(buf, 0); }
size_t tparen(char *p) { return __builtin_object_size(p, (1)); }
size_t tcast(char *p) { return __builtin_object_size(p, (int)(char)2); }
size_t d0(char *p) { return __builtin_dynamic_object_size(p, 0); }
size_t d2(char *p) { return __builtin_dynamic_object_size(p, 2); }
size_t d3(char *p) { return __builtin_dynamic_object_size(p, 3); }
size_t ucall(char *p) { return __builtin_object_size(p + bump(), 0); }
size_t uread(char **q) { return __builtin_object_size(*q, 0); }
size_t ssub(char *q, long i) { return __builtin_object_size(&q[i], 2); }
size_t udiv(char *q, long i) { return __builtin_object_size(q + i / 2, 0); }
size_t uvol(void) { return __builtin_object_size((char *)vp, 1); }
size_t tglobal(void) { return __builtin_object_size(gp, 0); }
size_t sarr(struct S *ps) { return __builtin_object_size(ps->arr, 0); }
size_t sarr_global(void) { return __builtin_object_size(gs.arr, 1); }
size_t sadd(struct S *ps) { return __builtin_object_size(ps->arr + 3, 0); }
size_t shead(struct S *ps) { return __builtin_object_size(&ps->head, 0); }
size_t sindex(struct S *ps, long i) {
  return __builtin_object_size(&ps->arr[i], 1);
}
size_t sglobal_index(long i) { return __builtin_object_size(&gs.arr[i], 2); }
size_t uptr(struct S *ps) { return __builtin_object_size(ps->ptr, 0); }
size_t uload(struct S *ps) { return __builtin_object_size(ps->arr + ps->head, 0); }
size_t sdeep(struct S *ps, long i, long j, long k) {
  return __builtin_object_size(&ps->deep[i][j][k], 0);
}
size_t sdeeper(char (*q)[4][5][2], long i, long j, long k, long l) {
  return __builtin_object_size(&q[i][j][k][l], 1);
}
/* A kind under a cast is converted by it: (_Bool)2 is 1, (unsigned char)258 is
   2; one that is not a plain integer value (a negative one) is diagnosed. */
size_t kbool(char *p) { return __builtin_object_size(p, (_Bool)2); }
size_t kbool0(char *p) { return __builtin_object_size(p, (_Bool)0); }
size_t kwrap(char *p) { return __builtin_object_size(p, (unsigned char)258); }
size_t kchain(char *p) { return __builtin_object_size(p, (int)(char)1); }
