//type:rp
//options:--gcc --gnu_version=140000:--gcc --gnu_version=140000 -O2
//require:BACK_END_TYPE 3
/* __builtin_dynamic_object_size, types 0 and 2: the answer may depend on a
   run-time value: a variable offset into a local or global array or into a
   member array, and (at -O2, where the optimizer sees the allocation) a heap
   block whose size is a run-time value.  The shapes are those on which gcc and
   clang agree (the M6.2 S2 table).  The checks run at -O0 and -O2.  The front end knows
   __builtin_dynamic_object_size from gcc 12 on (--gnu_version). */
typedef __SIZE_TYPE__ size_t;
extern void *malloc(size_t);
extern void free(void *);

struct S { int a[4]; char m[10]; int tail[3]; };

static char garr[40];

#define D0(p) ((long)__builtin_dynamic_object_size((p), 0))
#define D2(p) ((long)__builtin_dynamic_object_size((p), 2))

__attribute__((noinline)) static int shapes(int n)
{
  char a[40];
  struct S s;
  int f = 0;

  a[0] = 0;
  s.a[0] = 0;
  if (D0(a + n) != 40 - n || D2(a + n) != 40 - n) f |= 1;
  if (D0(garr + n) != 40 - n || D2(garr + n) != 40 - n) f |= 2;
  if (D0(s.m + n) != 24 - n || D2(s.m + n) != 24 - n) f |= 4;
  if (D0(a) != 40 || D2(a) != 40) f |= 8;
  return f;
}

#ifdef __OPTIMIZE__
__attribute__((noinline)) static int heap(size_t n)
{
  char *p = (char *)malloc(n);
  int f = 0;

  if (D0(p) != (long)n || D2(p) != (long)n) f |= 1;
  if (D0(p + 8) != (long)n - 8 || D2(p + 8) != (long)n - 8) f |= 2;
  free(p);
  return f;
}
#endif

int main(int argc, char **argv)
{
  int failures = 0;
  int n = argc + 2;   /* 3, opaque to the optimizer */

  (void)argv;
  if (shapes(n) != 0) failures |= 1;
  if (shapes(0) != 0) failures |= 2;
#ifdef __OPTIMIZE__
  if (heap((size_t)n * 16) != 0) failures |= 4;
#endif
  return failures;
}
