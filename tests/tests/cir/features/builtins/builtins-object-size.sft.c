//type:rp
//options:--gcc:--gcc -O2
//require:BACK_END_TYPE 3
/* __builtin_object_size, types 0 (the maximum) and 2 (the minimum), over the
   shapes on which gcc and clang agree (the M6.2 S2 table): a local and a
   global array, a member array of a local, a global, a nested and a heap
   object, a constant offset into them, a pointer parameter (unknown: -1 and
   0) and a null pointer.  The back end answers with the optimizer
   (llvm.objectsize, `cir.objsize`), which knows whole objects only: types 1
   and 3 of a member array are not tested (the support table names the gap).
   The checks run at -O0 and -O2. */
typedef __SIZE_TYPE__ size_t;
extern void *malloc(size_t);
extern void free(void *);

struct S { int a[4]; char m[10]; int tail[3]; };
struct B { char pad[8]; struct S s; char after[5]; };

static char garr[40];
static struct S gs;

#define T0(p) ((long)__builtin_object_size((p), 0))
#define T2(p) ((long)__builtin_object_size((p), 2))

__attribute__((noinline)) static int local_shapes(void)
{
  char a[40];
  struct S s;
  struct B b;
  int f = 0;

  a[0] = 0;
  s.a[0] = 0;
  b.pad[0] = 0;
  if (T0(a) != 40 || T2(a) != 40) f |= 1;
  if (T0(a + 8) != 32 || T2(a + 8) != 32) f |= 2;
  if (T0(&a[40]) != 0 || T2(&a[40]) != 0) f |= 4;
  if (T0(s.a) != 40 || T2(s.a) != 40) f |= 8;
  if (T0(s.m) != 24 || T2(s.m) != 24) f |= 16;
  if (T0(s.m + 3) != 21 || T2(s.m + 3) != 21) f |= 32;
  if (T0(s.tail) != 12 || T2(s.tail) != 12) f |= 64;
  if (T0(&s) != 40 || T2(&s) != 40) f |= 128;
  if (T0(b.s.m) != 32 || T2(b.s.m) != 32) f |= 256;
  if (T0(b.after) != 8 || T2(b.after) != 8) f |= 512;
  return f;
}

__attribute__((noinline)) static int global_shapes(void)
{
  int f = 0;

  if (T0(garr) != 40 || T2(garr) != 40) f |= 1;
  if (T0(garr + 8) != 32 || T2(garr + 8) != 32) f |= 2;
  if (T0(gs.m) != 24 || T2(gs.m) != 24) f |= 4;
  if (T0(gs.m + 3) != 21 || T2(gs.m + 3) != 21) f |= 8;
  if (T0(gs.tail) != 12 || T2(gs.tail) != 12) f |= 16;
  if (T0(&gs) != 40 || T2(&gs) != 40) f |= 32;
  return f;
}

__attribute__((noinline)) static int unknown_shapes(char *p, struct S *ps)
{
  char *null = (char *)0;
  int f = 0;

  if (T0(p) != -1 || T2(p) != 0) f |= 1;
  if (T0(p + 8) != -1 || T2(p + 8) != 0) f |= 2;
  if (T0(ps->m) != -1 || T2(ps->m) != 0) f |= 4;
  if (T0(ps) != -1 || T2(ps) != 0) f |= 8;
  if (T0(null) != -1 || T2(null) != 0) f |= 16;
  return f;
}

#ifdef __OPTIMIZE__
/* The optimizer sees the malloc: gcc and clang answer at -O2 only. */
__attribute__((noinline)) static int heap_shapes(void)
{
  char *q = (char *)malloc(24);
  struct S *ps = (struct S *)malloc(sizeof(struct S));
  int f = 0;

  if (T0(q) != 24 || T2(q) != 24) f |= 1;
  if (T0(q + 8) != 16 || T2(q + 8) != 16) f |= 2;
  if (T0(ps->m) != 24 || T2(ps->m) != 24) f |= 4;
  free(q);
  free(ps);
  return f;
}
#endif

int main(void)
{
  struct S s;
  char buf[32];
  int failures = 0;

  s.a[0] = 0;
  buf[0] = 0;
  if (local_shapes() != 0) failures |= 1;
  if (global_shapes() != 0) failures |= 2;
  if (unknown_shapes(buf, &s) != 0) failures |= 4;
  if (unknown_shapes((char *)0, (struct S *)0) != 0) failures |= 8;
#ifdef __OPTIMIZE__
  if (heap_shapes() != 0) failures |= 16;
#endif
  return failures;
}
