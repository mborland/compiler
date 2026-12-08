//type:cp
//options:--c++23 --g++ --gnu_version=150000 --diag_error=cir_warning
//use_system_includes: true
//require:BACK_END_TYPE 3
// <cmath> of the extended floating types (M6.2, L1): std::sqrt of
// std::float128_t and the like call the suffixed builtins (__builtin_sqrtf128),
// which are plain calls of glibc's functions; the std::float16_t and
// std::bfloat16_t ones are computed in float where that is exact.  No
// definition of <cmath> is dropped (--diag_error=cir_warning).
#include <cmath>
#include <stdfloat>

std::float128_t quad_sqrt(std::float128_t x) { return std::sqrt(x); }
std::float32_t f32_sin(std::float32_t x) { return std::sin(x); }
std::float16_t half_sqrt(std::float16_t x) { return std::sqrt(x); }
std::float16_t half_fabs(std::float16_t x) { return std::fabs(x); }
std::bfloat16_t bf_sqrt(std::bfloat16_t x) { return std::sqrt(x); }
