/*
Part of the EDG Compiler Project, under the Apache License v2.0 with LLVM
Exceptions.
See https://edgcpp.org/LICENSE.txt for license information.
SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
*/

/*
fuzz_asm.cpp -- a second F-format target: the text assembler (ecil-asm) on
arbitrary text; a stream it assembles goes through the validator and back to
text.
*/

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "ecil_text.h"

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
  std::string text(reinterpret_cast<const char *>(data), size);
  std::vector<uint8_t> bytes;
  std::string error;

  if (size <= (1u << 20) && ecil::assemble_text(text, bytes, error) &&
      bytes.size() <= (1u << 22)) {
    std::string out;
    ecil::an_error stream_error;
    ecil::a_dump_options options;

    ecil::dump_stream(bytes.data(), bytes.size(), options, out, stream_error);
  }
  return 0;
}  /* LLVMFuzzerTestOneInput */
