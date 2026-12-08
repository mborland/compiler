//type:fn
//options:--gcc --gnu_version=150000
//require:BACK_END_TYPE 3
/* What stays diagnosed of the builtins of writer-c-gnu-builtins-stream (M6.2,
   X3): a prefetch whose rw or locality is not a constant (one out of range is
   0 with a warning, as in gcc: the stream test), and a return or frame address
   whose level is not a constant from 0 to 255 (the x86 lowering emits one load
   per level: ECIL_FRAME_LEVEL_MAX, SEC-I1-5). */
void pre_rw(const void *p, int rw) { __builtin_prefetch(p, rw); }
void pre_locality(const void *p, int l) { __builtin_prefetch(p, 0, l); }
void *ret_var(int n) { return __builtin_return_address(n); }
void *frame_var(int n) { return __builtin_frame_address(n); }
void *frame_big(void) { return __builtin_frame_address(65536); }
void *frame_256(void) { return __builtin_frame_address(256); }
void *ret_256(void) { return __builtin_return_address(256); }
