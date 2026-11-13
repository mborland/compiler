# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
# The fuzz targets (M6.1b L7).  Not part of the default build: configure with
# -DEDG_CIR_FUZZ=ON (see doc/cookbook.md and cir_src/scripts/box_fuzz.sh).
#
#   fuzz_format_driver / fuzz_asm_driver   stand-alone seeded-mutator drivers
#   fuzz_format_lf / fuzz_asm_lf           libFuzzer builds (only with
#                                          -DEDG_CIR_FUZZ_LIBFUZZER=ON; clang)
add_executable(fuzz_format_driver fuzz_driver.cpp fuzz_format.cpp)
target_link_libraries(fuzz_format_driver PRIVATE ecil_format Threads::Threads)
add_executable(fuzz_asm_driver fuzz_driver.cpp fuzz_asm.cpp)
target_link_libraries(fuzz_asm_driver PRIVATE ecil_format Threads::Threads)
if(EDG_CIR_FUZZ_LIBFUZZER)
  add_executable(fuzz_format_lf fuzz_format.cpp)
  target_link_libraries(fuzz_format_lf PRIVATE ecil_format)
  target_link_options(fuzz_format_lf PRIVATE -fsanitize=fuzzer)
  add_executable(fuzz_asm_lf fuzz_asm.cpp)
  target_link_libraries(fuzz_asm_lf PRIVATE ecil_format)
  target_link_options(fuzz_asm_lf PRIVATE -fsanitize=fuzzer)
endif()
