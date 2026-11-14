//type:fp
//options:--c23 --gcc --gnu_version=150000
//require:BACK_END_TYPE 3
//script:edg-cir-ecil-dump
/* The stream of IEEE half and quad constants: C_FLOAT and CONST_FLOAT carry
   FBITS of 2 and 16 bytes; float, double and long double keep f32, f64 and
   the 10-byte x87 FBITS. */
_Float16 half_global = 1.5f16;
_Float16 half_subnormal = 0x1p-24f16;
_Float128 quad_global = 1.0f128 / 3;
_Float128 quad_max = 0x1.ffffffffffffffffffffffffffffp+16383f128;
float single_global = 1.5f;
double double_global = 1.5;
long double x87_global = 1.5L;
_Float16 half_function(void) { return 0.1f16; }
_Float128 quad_function(void) { return -2.5f128; }
