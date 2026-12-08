//type:fp
//options:--gcc --gnu_version=150000
//require:BACK_END_TYPE 3
//script:edg-cir-ecil-dump
/* The GNU math builtins that are sent without a new ECIL id (M6.2, X1).
   __builtin_finite* is BUILTIN is_fp_class with the finite mask, as isfinite
   is; __builtin_pow10* is a CALL of exp10, exp10f or exp10l; the integer rounding
   builtins (ifloor, iceil, irint, iround, lfloor, lceil, llfloor, llceil, and
   their f and l forms) are a CALL of floor, ceil, rint or round (of the
   operand's width) and a conversion of the result. */
int sb_d(double x) { return __builtin_signbit(x); }
int sb_f(float x) { return __builtin_signbitf(x); }
int sb_l(long double x) { return __builtin_signbitl(x); }
int fin_d(double x) { return __builtin_finite(x); }
int fin_f(float x) { return __builtin_finitef(x); }
int fin_l(long double x) { return __builtin_finitel(x); }
double p10_d(double x) { return __builtin_pow10(x); }
float p10_f(float x) { return __builtin_pow10f(x); }
long double p10_l(long double x) { return __builtin_pow10l(x); }
int i_floor(double x) { return __builtin_ifloor(x); }
int i_ceil(float x) { return __builtin_iceilf(x); }
int i_rint(long double x) { return __builtin_irintl(x); }
int i_round(double x) { return __builtin_iround(x); }
long l_floor(double x) { return __builtin_lfloor(x); }
long l_ceil(float x) { return __builtin_lceilf(x); }
long long ll_floor(long double x) { return __builtin_llfloorl(x); }
long long ll_ceil(double x) { return __builtin_llceil(x); }
