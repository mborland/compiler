//type:fp
//options:--c++23 --g++ --gnu_version=150000
//require:BACK_END_TYPE 3
//script:edg-cir-ecil-dump
// The stream of std::bfloat16_t constants: FBITS of 2 bytes, the bfloat16
// nearest to the binary32 the FE holds (an exact tie goes to the even one).
decltype(0.0bf16) bf_one_point_one = 1.1bf16;
decltype(0.0bf16) bf_tie = 257.0bf16;
decltype(0.0bf16) bf_negative_zero = -0.0bf16;
decltype(0.0bf16) bf_overflow = 3.4e38bf16;
decltype(0.0bf16) bf_function() { return 1.5bf16; }
