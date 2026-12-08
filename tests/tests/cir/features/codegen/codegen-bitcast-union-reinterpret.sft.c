//type:rp
//options:--gcc:--gcc -O2
//require:BACK_END_TYPE 3
/* Reinterpretations of _Bool, float, double and long double through unions and
   pointer casts (spec 8.8, SEC-I1-6: a bitcast is between two pointers or two
   integer, floating or vector types of the same size in bits; a long double is
   80 bits, not the 128 of an __int128, so none of these may be a bitcast
   between them).  The checks run at -O0 and -O2. */
extern int printf(const char *, ...);
typedef unsigned __int128 u128;
union UB { _Bool b; unsigned char c; };
union UL { long double l; u128 w; unsigned char c[16]; };
union UD { double d; unsigned long long u; };
union UF { float f; int i; };
int main(void) {
  union UB ub; union UL ul; union UD ud; union UF uf;
  ub.c = 1; ul.w = 0; ul.l = 3.25L; ud.d = 1.5; uf.f = 2.5f;
  printf("%d %d %llx %x %d\n", ub.b, (int)ul.c[7], ud.u, uf.i, (int)(ul.w >> 64 != 0 ? 1 : 0));
  _Bool b = ub.b; unsigned char *pc = (unsigned char *)&b; printf("%d\n", *pc);
  long double l = ul.l; u128 *pw = (u128 *)&l; printf("%d\n", (int)(*pw & 0xff) != 7);
  return 0;
}
