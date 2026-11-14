//type:fn
//options:--c23 --gcc --gnu_version=150000 --diag_error=cir_warning
//require:BACK_END_TYPE 3
//script:edg-cir-ecil-dump
/* c23.float_types: a hexadecimal floating literal of _Float32 (0x1.8p0f32)
   keeps a wrong value in the front end's constant (P-9, scheduled M6.7), so
   the CIR back end diagnoses the function that uses it instead of emitting
   the wrong constant.  (The decimal constants of every extended type are
   translated: c23-float-constants.sft.c.) */
_Float32 hex_float32(void) { return 0x1.8p0f32; }
