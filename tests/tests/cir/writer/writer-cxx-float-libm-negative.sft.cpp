//type:fn
//options:--c++23 --g++ --gnu_version=150000 --diag_error=cir_warning
//use_system_includes: true
//require:BACK_END_TYPE 3
// The libm functions of the extended floating types are not translated yet:
// <cmath> calls the suffixed builtin __builtin_sqrtf128 for std::float128_t,
// which has no symbol in the generated table of library builtins (M6.2, F5),
// and the CIR back end diagnoses it by name.  The same holds for the other
// suffixed libm builtins (__builtin_fabsf128, __builtin_sqrtf16, ...).
#include <cmath>
#include <stdfloat>

std::float128_t quad_sqrt(std::float128_t x) { return std::sqrt(x); }
