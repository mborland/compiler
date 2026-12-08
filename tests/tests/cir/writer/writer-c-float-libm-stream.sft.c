//type:fp
//options:--c23 --gcc --gnu_version=150000
//require:BACK_END_TYPE 3
//script:edg-cir-ecil-dump
/* The suffixed libm builtins (M6.2, L1).  The f32, f64, f128, f32x and f64x
   forms are plain calls of glibc's function of that name (sqrtf128 and so
   on), declared with the facts of the unsuffixed function: fabs is const,
   sqrt is neither.  The f16 forms of fabs, copysign, sqrt, floor, ceil,
   trunc, round, roundeven, rint, nearbyint, fmax and fmin convert their
   operands to float, call the float function (sqrtf) and convert the result
   back: CAST, CALL, CAST. */
_Float128 q_sqrt(_Float128 x) { return __builtin_sqrtf128(x); }
_Float128 q_fabs(_Float128 x) { return __builtin_fabsf128(x); }
_Float128 q_frexp(_Float128 x, int *e) { return __builtin_frexpf128(x, e); }
_Float128 q_fma(_Float128 x, _Float128 y, _Float128 z) {
  return __builtin_fmaf128(x, y, z);
}
_Float128 q_nan(void) { return __builtin_nanf128("1"); }
_Float128 q_exp10(_Float128 x) { return __builtin_exp10f128(x); }
_Float64x x_floor(_Float64x x) { return __builtin_floorf64x(x); }
_Float32x y_atan2(_Float32x x, _Float32x y) { return __builtin_atan2f32x(x, y); }
_Float32 s_sin(_Float32 x) { return __builtin_sinf32(x); }
_Float64 d_pow(_Float64 x, _Float64 y) { return __builtin_powf64(x, y); }
long d_lrint(_Float64 x) { return __builtin_lrintf64(x); }
_Float16 h_fabs(_Float16 x) { return __builtin_fabsf16(x); }
_Float16 h_copysign(_Float16 x, _Float16 y) {
  return __builtin_copysignf16(x, y);
}
_Float16 h_sqrt(_Float16 x) { return __builtin_sqrtf16(x); }
_Float16 h_floor(_Float16 x) { return __builtin_floorf16(x); }
_Float16 h_ceil(_Float16 x) { return __builtin_ceilf16(x); }
_Float16 h_trunc(_Float16 x) { return __builtin_truncf16(x); }
_Float16 h_round(_Float16 x) { return __builtin_roundf16(x); }
_Float16 h_roundeven(_Float16 x) { return __builtin_roundevenf16(x); }
_Float16 h_rint(_Float16 x) { return __builtin_rintf16(x); }
_Float16 h_nearbyint(_Float16 x) { return __builtin_nearbyintf16(x); }
_Float16 h_fmax(_Float16 x, _Float16 y) { return __builtin_fmaxf16(x, y); }
_Float16 h_fmin(_Float16 x, _Float16 y) { return __builtin_fminf16(x, y); }
_Float16 h_twice(_Float16 x) {
  return __builtin_sqrtf16(__builtin_fabsf16(x)) + 1;
}
