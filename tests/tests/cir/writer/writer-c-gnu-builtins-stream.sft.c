//type:fp
//options:--gcc --gnu_version=150000
//require:BACK_END_TYPE 3
//script:edg-cir-ecil-dump
/* The GNU builtins with ECIL 1.4 ids (M6.2, X3).  __builtin_prefetch is the
   pointer, CONST_INT rw (default 0), CONST_INT locality (default 3) and
   BUILTIN prefetch (id 22, 3 operands, no result); __builtin___clear_cache
   the two pointers and BUILTIN clear_cache (23); __builtin_return_address
   and __builtin_frame_address a CONST_INT level (0 to 255) and BUILTIN 24 or
   25 with the result void *; __builtin_powi, powif and powil the two
   operands and BUILTIN powi (26) of the type of x.  A constant rw or locality
   out of range is 0, with a warning, as in gcc. */
void pre_default(const void *p) { __builtin_prefetch(p); }
void pre_write(const void *p) { __builtin_prefetch(p, 1); }
void pre_locality(const int *p, int i) { __builtin_prefetch(&p[i], 0, 0); }
void pre_effect(const char *p) { __builtin_prefetch(p++, 1, 2); }
void pre_range(const void *p) { __builtin_prefetch(p, 5, 9); }
void pre_negative(const void *p) { __builtin_prefetch(p, -1); }
void clear(char *a, char *b) { __builtin___clear_cache(a, b); }
void *ret0(void) { return __builtin_return_address(0); }
void *ret2(void) { return __builtin_return_address(2); }
void *frame0(void) { return __builtin_frame_address(0); }
void *frame_max(void) { return __builtin_frame_address(255); }
double pw_d(double x, int n) { return __builtin_powi(x, n); }
float pw_f(float x, int n) { return __builtin_powif(x, n); }
long double pw_l(long double x, int n) { return __builtin_powil(x, n); }
