//type:fp
//options:--c++23 --g++ --gnu_version=150000
//require:BACK_END_TYPE 3
//script:edg-cir-ecil-dump
// The stream of the C++ spellings: _Float16, _Float128 and __float128
// constants in an initializer, a constexpr variable and a function body.
_Float16 half_global = 65504.0f16;
constexpr _Float16 half_constexpr = 0.1f16;
_Float128 quad_global = 1.0f128 / 3;
__float128 gnu_quad_global = 1.0q / 3;
_Float16 half_function() { return half_constexpr; }
__float128 quad_function() { return 2.5q; }
