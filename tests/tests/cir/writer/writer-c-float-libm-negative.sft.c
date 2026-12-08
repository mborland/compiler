//type:fn
//options:--c23 --gcc --gnu_version=150000
//require:BACK_END_TYPE 3
/* The libm builtins that are still diagnosed by name (M6.2, L1): a
   half-precision function that is not computed exactly in float (fma, and
   the transcendental functions, whose result in float rounded again to half
   may differ from the correctly rounded one), and the q forms, which glibc
   does not export (libquadmath does). */
_Float16 h_fma(_Float16 x, _Float16 y, _Float16 z) {
  return __builtin_fmaf16(x, y, z);
}
_Float16 h_sin(_Float16 x) { return __builtin_sinf16(x); }
_Float16 h_ldexp(_Float16 x, int n) { return __builtin_ldexpf16(x, n); }
__float128 q_fabs(__float128 x) { return __builtin_fabsq(x); }
__float128 q_copysign(__float128 x, __float128 y) {
  return __builtin_copysignq(x, y);
}
