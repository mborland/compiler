//type:rp
//options:--gcc --gnu_version=150000:--gcc --gnu_version=150000 -O2
//use_system_includes: true
//require:BACK_END_TYPE 3
/* The builtins with ECIL 1.4 ids run (M6.2, X3; written before the library's
   emitters: record it when they land).  __builtin_prefetch with every rw and
   locality and with addresses that are valid, unaligned and unmapped (a hint
   never faults); __builtin___clear_cache over a buffer; __builtin_return_address
   and __builtin_frame_address (the return address is not null and a loop's calls
   repeat it; a callee's frame is below its caller's; gcc may merge two calls
   of a function that it sees as const, so two call sites are not compared); __builtin_powi,
   powif and powil on a table, with n negative, zero and large (n comes from a
   volatile, so the optimizer cannot expand it; the results are printed as
   hexadecimal floating constants and compared with gcc's output at -O0 and
   -O2). */
#include <stdio.h>
#include <string.h>

static __attribute__((noinline)) void *where_am_i(void)
{
  return __builtin_return_address(0);
}

static __attribute__((noinline)) char *frame_of_callee(void)
{
  return __builtin_frame_address(0);
}

static __attribute__((noinline)) int callee_below(char *caller_frame)
{
  return frame_of_callee() < caller_frame;
}

int main(void)
{
  static const double dx[] = { 2.0, 1.5, -3.0, 0.5, 10.0, 1.0000001 };
  static const int ns[] = { 0, 1, 2, 3, -1, -2, 7, -10, 30, 64, -64 };
  char buf[64];
  volatile int vn;
  void *r1;
  void *r2;
  void *rl[3];
  unsigned i;
  unsigned j;

  memset(buf, 1, sizeof buf);
  __builtin_prefetch(buf);
  __builtin_prefetch(buf + 3, 0);
  __builtin_prefetch(buf + 7, 1);
  for (i = 0; i < 2; i++) {
    __builtin_prefetch(buf, 0, 0);
    __builtin_prefetch(buf, 1, 1);
    __builtin_prefetch(buf, 0, 2);
    __builtin_prefetch(buf, 1, 3);
  }
  __builtin_prefetch((const void *)16);
  __builtin_prefetch((const void *)0, 1, 0);
  __builtin___clear_cache(buf, buf + sizeof buf);
  __builtin___clear_cache(buf, buf);
  printf("prefetch and clear_cache done %d\n", buf[0] + buf[63]);

  r1 = where_am_i();
  r2 = where_am_i();
  for (i = 0; i < 3; i++) rl[i] = where_am_i();
  printf("return address %d %d\n", r1 != 0 && r2 != 0,
         rl[0] == rl[1] && rl[1] == rl[2]);
  printf("frame address %d %d\n", __builtin_frame_address(0) != 0,
         callee_below((char *)__builtin_frame_address(0)));

  for (i = 0; i < sizeof dx / sizeof dx[0]; i++) {
    for (j = 0; j < sizeof ns / sizeof ns[0]; j++) {
      double d = dx[i];
      float f = (float)dx[i];
      long double l = (long double)dx[i];

      vn = ns[j];
      printf("powi %g %d: %a %a %La\n", d, ns[j], __builtin_powi(d, vn),
             (double)__builtin_powif(f, vn), __builtin_powil(l, vn));
    }
  }
  return 0;
}
