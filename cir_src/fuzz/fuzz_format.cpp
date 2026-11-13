/*
Part of the EDG Compiler Project, under the Apache License v2.0 with LLVM
Exceptions.
See https://edgcpp.org/LICENSE.txt for license information.
SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
*/

/*
fuzz_format.cpp -- the F-format fuzz target (M6.1b L7): the ECIL reader and
validator on arbitrary bytes, in process (no LLVM).  Three runs per input:
the whole stream, the stream split in two chunks at a point the input picks,
and the text dump with the vtable layouts when the stream validates.  Any
sanitizer report, hang or blow-up is a finding; the driver (or libFuzzer)
keeps the input.
*/

#include <cstddef>
#include <cstdint>
#include <string>

#include "ecil_reader.h"
#include "ecil_text.h"

namespace {

class a_null_handler : public ecil::a_stream_handler {
public:
  bool on_preamble(const ecil::a_preamble &) override { return true; }
  bool on_frame_begin(const ecil::a_frame_info &) override { return true; }
  bool on_record(const ecil::a_record &,
                 const ecil::a_record_context &) override { return true; }
  bool on_frame_end(const ecil::a_frame_info &) override { return true; }
  bool on_extension_frame(const ecil::a_frame_info &) override
    { return true; }
};  /* a_null_handler */

}  /* anonymous namespace */

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
  {
    a_null_handler handler;
    ecil::a_stream_reader reader(handler);

    if (reader.consume(data, size))
      reader.finish();
  }
  if (size > 1) {
    a_null_handler handler;
    ecil::a_stream_reader reader(handler);
    size_t split = 1 + (static_cast<size_t>(data[0]) * 257u + data[size - 1]) %
                           (size - 1);

    if (reader.consume(data, split))
      reader.consume(data + split, size - split);
  }
  if (size <= (1u << 20)) {
    std::string text;
    ecil::an_error error;
    ecil::a_dump_options options;

    options.vtable_layouts = (size & 1) != 0;
    ecil::dump_stream(data, size, options, text, error);
  }
  return 0;
}  /* LLVMFuzzerTestOneInput */
