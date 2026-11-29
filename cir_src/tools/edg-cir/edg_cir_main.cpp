/*
Part of the EDG Compiler Project, under the Apache License v2.0 with LLVM
Exceptions.
See https://edgcpp.org/LICENSE.txt for license information.
SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
*/

/*
edg-cir -- the secondary-process mode of the CIR back end: read an ECIL
stream from a file (or stdin) and produce CIR, LLVM IR, assembly or an
object.  A thin client of the C API (it never sees LLVM).

  edg-cir [-o out] [--emit=cir|cir-lowered|llvm|bc|asm|obj] [-O0..-O3]
          [--verify-each] [--keep-going] [--no-llvm-passes] [--eager-bodies]
          [--lazy-symbols] [--llvm-arg=ARG] [--chunk-functions=N]
          [--chunk-threshold=N] [--max-depth=N] [--triple=T] [--stats]
          [--trace] [--version] file.ecil|-

--max-depth=N sets the C API option max_depth: the largest counted depth a
stream may reach (open brackets, open THROWs and active cleanups; N >= 1); 0
removes the limit; without it the library default (ECIL_MAX_DEPTH_DEFAULT)
applies.
*/

#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "edg_cir/ecil_format.h"
#include "edg_cir/edg_cir.h"

namespace {

void diagnostic(void *, an_edg_cir_severity severity, uint32_t code,
                const char *message, const char *file, uint32_t line,
                uint32_t column)
/*
Print a diagnostic in the usual file:line:col form.
*/
{
  static const char *const names[] = {"note", "warning", "error", "fatal"};
  unsigned level = static_cast<unsigned>(severity);

  if (file != nullptr && line != 0)
    std::fprintf(stderr, "%s:%u:%u: ", file, line, column);
  std::fprintf(stderr, "edg-cir: %s [%u]: %s\n",
               names[level < 4 ? level : 3], code, message);
}  /* diagnostic */

int usage()
/*
Print the usage and return the usage exit code.
*/
{
  std::fprintf(stderr,
      "usage: edg-cir [-o out] [--emit=cir|cir-lowered|llvm|bc|asm|obj] "
      "[-O0..-O3] [--verify-each] [--keep-going] [--no-llvm-passes] "
      "[--eager-bodies] [--lazy-symbols] [--llvm-arg=ARG] "
      "[--chunk-functions=N] [--chunk-threshold=N] [--max-depth=N] "
      "[--triple=T] [--stats] [--trace] [--version] file.ecil|-\n");
  return 64;
}  /* usage */


an_edg_cir_status process_timed(const an_edg_cir_options *options,
                                const char *path)
/*
What edg_cir_process_file does, with the public session API, so that the
time of edg_cir_session_close (the destruction of the module) is known: it is
printed after the library's statistics ("stats: destroy X ms").  Only for
--stats; the C API has no way to report it (it would be a callback from
close).  Reads the stream in units (the preamble, then each frame by its
header) as edg_cir_process_file does.
*/
{
  an_edg_cir_status result = EDG_CIR_ERROR_USAGE;
  an_edg_cir_session *session = nullptr;
  std::FILE *file = nullptr;

  result = edg_cir_session_open(options, &session);
  if (result == EDG_CIR_OK) {
    file = std::strcmp(path, "-") == 0 ? stdin : std::fopen(path, "rb");
    if (file == nullptr) {
      std::fprintf(stderr, "edg-cir: cannot read %s\n", path);
      result = EDG_CIR_ERROR_IO;
    } else {
      std::vector<unsigned char> buffer(ECIL_PREAMBLE_SIZE);
      size_t n = std::fread(buffer.data(), 1, ECIL_PREAMBLE_SIZE, file);

      if (n > 0)
        result = edg_cir_session_consume(session, buffer.data(), n);
      while (result == EDG_CIR_OK && n == ECIL_PREAMBLE_SIZE) {
        unsigned char header[ECIL_FRAME_HEADER_SIZE];
        size_t got = std::fread(header, 1, sizeof header, file);

        if (got == 0)
          break;
        if (got < sizeof header) {
          result = edg_cir_session_consume(session, header, got);
          break;
        }
        {
          uint32_t length = static_cast<uint32_t>(header[0]) |
                            static_cast<uint32_t>(header[1]) << 8 |
                            static_cast<uint32_t>(header[2]) << 16 |
                            static_cast<uint32_t>(header[3]) << 24;

          buffer.assign(header, header + sizeof header);
          if (length <= (1u << 30)) {
            size_t payload = 0;

            while (payload < length) {
              size_t want = length - payload < (size_t(1) << 20)
                                ? length - payload : (size_t(1) << 20);
              size_t got_payload;

              buffer.resize(sizeof header + payload + want);
              got_payload = std::fread(buffer.data() + sizeof header +
                                       payload, 1, want, file);
              payload += got_payload;
              if (got_payload < want)
                break;
            }
            result = edg_cir_session_consume(
                session, buffer.data(), sizeof header + payload);
            if (payload < length)
              break;
          } else {
            result = edg_cir_session_consume(session, header, sizeof header);
            break;
          }
        }
      }
      if (file != stdin)
        std::fclose(file);
      if (result == EDG_CIR_OK)
        result = edg_cir_session_finish(session);
    }
    if (result != EDG_CIR_OK && file != nullptr)
      (void)edg_cir_session_finish(session);  /* The statistics. */
    {
      auto start = std::chrono::steady_clock::now();

      edg_cir_session_close(session);
      std::fprintf(stderr, "edg-cir: note [3001]: stats: destroy %.2f ms\n",
                   std::chrono::duration<double, std::milli>(
                       std::chrono::steady_clock::now() - start).count());
    }
  }
  return result;
}  /* process_timed */

}  /* anonymous namespace */

int main(int argc, char **argv)
/*
Parse the options, run edg_cir_process_file, return 0 on success; otherwise
the API status code (1..9), or 64 for a usage error.
*/
{
  an_edg_cir_options options;
  const char *input = nullptr;
  const char *output = nullptr;
  std::string triple;
  std::vector<const char *> llvm_args;
  an_edg_cir_status status;
  bool bad = false;
  bool show_version = false;
  int result = 0;

  edg_cir_options_init(&options);
  options.diagnostic_callback = diagnostic;
  for (int i = 1; i < argc && !bad; ++i) {
    const char *arg = argv[i];
    if (std::strcmp(arg, "-o") == 0 && i + 1 < argc) {
      output = argv[++i];
    } else if (std::strncmp(arg, "--emit=", 7) == 0) {
      const char *kind = arg + 7;
      if (!std::strcmp(kind, "cir")) options.output_kind = EDG_CIR_OUTPUT_CIR;
      else if (!std::strcmp(kind, "cir-lowered"))
        options.output_kind = EDG_CIR_OUTPUT_CIR_LOWERED;
      else if (!std::strcmp(kind, "llvm"))
        options.output_kind = EDG_CIR_OUTPUT_LLVM_IR;
      else if (!std::strcmp(kind, "bc"))
        options.output_kind = EDG_CIR_OUTPUT_LLVM_BC;
      else if (!std::strcmp(kind, "asm"))
        options.output_kind = EDG_CIR_OUTPUT_ASM;
      else if (!std::strcmp(kind, "obj"))
        options.output_kind = EDG_CIR_OUTPUT_OBJECT;
      else if (!std::strcmp(kind, "none"))
        options.output_kind = EDG_CIR_OUTPUT_NONE;
      else bad = true;
    } else if (arg[0] == '-' && arg[1] == 'O' && arg[2] >= '0' &&
               arg[2] <= '3' && arg[3] == '\0') {
      options.opt_level = arg[2] - '0';
    } else if (std::strcmp(arg, "--verify-each") == 0) {
      options.flags |= EDG_CIR_FLAG_VERIFY_EACH;
    } else if (std::strcmp(arg, "--keep-going") == 0) {
      options.flags |= EDG_CIR_FLAG_KEEP_GOING;
    } else if (std::strcmp(arg, "--stats") == 0) {
      options.flags |= EDG_CIR_FLAG_PRINT_STATS;
    } else if (std::strcmp(arg, "--trace") == 0) {
      options.flags |= EDG_CIR_FLAG_TRACE;
    } else if (std::strcmp(arg, "--no-llvm-passes") == 0) {
      options.flags |= EDG_CIR_FLAG_NO_LLVM_PASSES;
    } else if (std::strncmp(arg, "--chunk-functions=", 18) == 0) {
      options.chunk_functions =
          static_cast<uint32_t>(std::strtoul(arg + 18, nullptr, 10));
    } else if (std::strncmp(arg, "--chunk-threshold=", 18) == 0) {
      options.chunk_threshold =
          static_cast<uint32_t>(std::strtoul(arg + 18, nullptr, 10));
    } else if (std::strncmp(arg, "--max-depth=", 12) == 0) {
      /* 0 on the command line is "no limit", which is UINT32_MAX in the
         API (API 0 is the default limit, for a caller that says nothing). */
      char *end = nullptr;
      unsigned long value = std::strtoul(arg + 12, &end, 10);

      if (end == arg + 12 || *end != '\0' || value > 0xfffffffeul)
        bad = true;
      else
        options.max_depth = value == 0 ? UINT32_MAX
                                       : static_cast<uint32_t>(value);
    } else if (std::strcmp(arg, "--lazy-symbols") == 0) {
      /* With --stats: a note for each deferred body (lazy-identity). */
      setenv("EDG_CIR_LAZY_SYMBOLS", "1", 1);
    } else if (std::strncmp(arg, "--llvm-arg=", 11) == 0) {
      llvm_args.push_back(arg + 11);
    } else if (std::strcmp(arg, "--eager-bodies") == 0) {
      options.flags |= EDG_CIR_FLAG_EAGER_BODIES;
    } else if (std::strcmp(arg, "--disable-cir-passes") == 0) {
      options.flags |= EDG_CIR_FLAG_DISABLE_CIR_PASSES;
    } else if (std::strncmp(arg, "--triple=", 9) == 0) {
      triple = arg + 9;
      options.target_triple_override = triple.c_str();
    } else if (std::strcmp(arg, "--print-default-max-depth") == 0) {
      /* For tests and scripts: the number is never written into them. */
      std::printf("%u\n", static_cast<unsigned>(ECIL_MAX_DEPTH_DEFAULT));
      show_version = true;
    } else if (std::strcmp(arg, "--version") == 0) {
      std::printf("%s\n", edg_cir_version_string());
      show_version = true;
    } else if (arg[0] != '-' || std::strcmp(arg, "-") == 0) {
      input = arg;
    } else {
      bad = true;
    }
  }
  if (show_version) {
    result = 0;
  } else if (bad || input == nullptr) {
    result = usage();
  } else if (output == nullptr &&
             (options.output_kind == EDG_CIR_OUTPUT_OBJECT ||
              options.output_kind == EDG_CIR_OUTPUT_LLVM_BC)) {
    std::fprintf(stderr, "edg-cir: binary output needs -o\n");
    result = 64;
  } else {
    options.output_path = output != nullptr ? output : "-";
    if (!llvm_args.empty()) {
      llvm_args.push_back(nullptr);
      options.llvm_args = llvm_args.data();
    }
    status = (options.flags & EDG_CIR_FLAG_PRINT_STATS) != 0
                 ? process_timed(&options, input)
                 : edg_cir_process_file(&options, input);
    if (status != EDG_CIR_OK)
      std::fprintf(stderr, "edg-cir: %s\n", edg_cir_status_string(status));
    result = static_cast<int>(status);
  }
  return result;
}  /* main */
