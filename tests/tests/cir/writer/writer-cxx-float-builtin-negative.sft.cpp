//type:fn
//options:--c++23 --g++ --gnu_version=150000 --diag_error=cir_warning
//use_system_includes: true
//require:BACK_END_TYPE 3
// A NaN with a payload is not a constant of the writer's: __builtin_nan*("1")
// stays a call that the CIR back end diagnoses by name (the constant forms are
// in writer-cxx-float-special-bits).
typedef _Float128 float128_t;
float128_t nan_with_payload() { return __builtin_nanf128("1"); }
