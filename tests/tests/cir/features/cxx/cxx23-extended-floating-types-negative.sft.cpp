//type:fn
//options:--c++23 --diag_error=cir_warning
//use_system_includes: true
//require:BACK_END_TYPE 3
/* A hexadecimal floating literal of the type std::float32_t or
   std::bfloat16_t is diagnosed by the CIR back end and the definition that
   uses it is dropped: the FE keeps such a literal as a binary128 and reads it
   back as 0 (front end defect P-9), so the value is not the source's.  The
   decimal literals of both types, and the _Float16 and _Float128 constants,
   are encoded (writer-cxx-bfloat16-bits, writer-cxx-float-bits).  The guard
   sees only a hexadecimal constant that reaches the writer: a use that the
   front end folds first, such as (float)0x1.8p0bf16, is the value 0.0f in the
   front end and stays silent. */
#include <stdfloat>
std::float32_t hex_f32 = 0x1.8p0f32;
std::float32_t hex_f32_upper = 0x1.8p0F32;
std::bfloat16_t hex_bf16 = 0x1.8p0bf16;
std::bfloat16_t hex_bf16_upper = 0x1.8p0BF16;
