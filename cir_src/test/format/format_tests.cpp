/*
Part of the EDG Compiler Project, under the Apache License v2.0 with LLVM
Exceptions.
See https://edgcpp.org/LICENSE.txt for license information.
SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
*/

/*
format_tests -- tests of lib/format (LLVM-free).

  format_tests <fixtures-dir> [<writer-golden-dir>]

* every fixture file (*.txt) whose name does not start with "bad_" must be in
  canonical form: ecil-asm then ecil-dump reproduces the file (comment and
  blank lines aside) and ecil-asm of that dump reproduces the bytes, and the
  dump must not change when the stream is fed to the reader in chunks split
  at every byte offset or in single bytes;
* every "bad_*.txt" starts with "; expect: format|version <substring>" and
  must be rejected with that kind and message;
* the worked example of spec section 10 is checked byte for byte;
* the writer's golden hex streams (if given) are dumped and round-tripped;
* stress: deeply nested brackets and large arrays use no recursion.
*/

#include <dirent.h>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iostream>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include "ecil_text.h"

namespace {

int failures = 0;

void report(const std::string &name, const std::string &message)
/*
Report a failure.
*/
{
  ++failures;
  std::fprintf(stderr, "FAIL %s: %s\n", name.c_str(), message.c_str());
}  /* report */

bool read_file(const std::string &path, std::string &text)
/*
Read a whole file into text.
*/
{
  std::ifstream in(path, std::ios::binary);
  std::stringstream buffer;

  buffer << in.rdbuf();
  text = buffer.str();
  return static_cast<bool>(in) || !text.empty();
}  /* read_file */

std::string normalize(const std::string &text)
/*
Drop comment-only and blank lines (fixtures carry header comments).
*/
{
  std::string result;
  std::istringstream in(text);
  std::string line;

  while (std::getline(in, line)) {
    size_t first = line.find_first_not_of(" \t\r");
    if (first == std::string::npos || line[first] == ';')
      continue;
    result += line;
    result += '\n';
  }
  return result;
}  /* normalize */

std::vector<std::string> list_fixtures(const std::string &dir)
/*
List *.txt files in dir, sorted.
*/
{
  std::vector<std::string> names;
  DIR *d = opendir(dir.c_str());

  if (d != nullptr) {
    while (struct dirent *entry = readdir(d)) {
      std::string name = entry->d_name;
      if (name.size() > 4 && name.compare(name.size() - 4, 4, ".txt") == 0)
        names.push_back(name);
    }
    closedir(d);
  }
  std::sort(names.begin(), names.end());
  return names;
}  /* list_fixtures */

void test_good_fixture(const std::string &dir, const std::string &name)
/*
Canonical round trip plus chunk-splitting invariance for a good fixture.
*/
{
  std::string text;
  std::vector<uint8_t> bytes;
  std::vector<uint8_t> bytes2;
  std::string error;
  std::string dumped;
  ecil::an_error stream_error;
  ecil::a_dump_options options;

  bool ok = true;

  options.check = name.compare(0, 8, "nocheck_") != 0;
  if (!read_file(dir + "/" + name, text)) {
    report(name, "cannot read");
    ok = false;
  }
  if (ok && !ecil::assemble_text(text, bytes, error)) {
    report(name, "assemble: " + error);
    ok = false;
  }
  if (ok && !ecil::dump_stream(bytes.data(), bytes.size(), options, dumped,
                               stream_error)) {
    report(name, "dump rejected a good stream: " + stream_error.message +
                 "\n" + dumped);
    ok = false;
  }
  if (ok && dumped != normalize(text)) {
    report(name, "not canonical; dump is:\n" + dumped);
    ok = false;
  }
  if (ok && (!ecil::assemble_text(dumped, bytes2, error) || bytes2 != bytes)) {
    report(name, "assemble(dump(x)) != x: " + error);
    ok = false;
  }
  /* Chunk splitting at every byte offset, and byte-by-byte. */
  for (size_t split = 1; ok && split < bytes.size(); ++split) {
    std::string again;
    ecil::a_dump_options split_options;
    split_options.check = options.check;
    split_options.split_at = split;
    if (!ecil::dump_stream(bytes.data(), bytes.size(), split_options, again,
                           stream_error) || again != dumped) {
      char buffer[64];
      std::snprintf(buffer, sizeof buffer, "split at %zu differs", split);
      report(name, buffer);
      ok = false;
    }
  }
  for (size_t chunk : {size_t(1), size_t(3), size_t(7), size_t(16)}) {
    std::string again;
    ecil::a_dump_options chunk_options;
    chunk_options.check = options.check;
    chunk_options.chunk_size = chunk;
    if (ok && (!ecil::dump_stream(bytes.data(), bytes.size(), chunk_options,
                                  again, stream_error) || again != dumped))
      report(name, "chunked feed differs");
  }
}  /* test_good_fixture */

void test_bad_fixture(const std::string &dir, const std::string &name)
/*
A bad fixture must assemble, then be rejected as its first line expects.
*/
{
  std::string text;
  std::vector<uint8_t> bytes;
  std::string error;
  std::string dumped;
  ecil::an_error stream_error;
  ecil::a_dump_options options;
  std::string expect_kind;
  std::string expect_text;

  bool ok = true;

  if (!read_file(dir + "/" + name, text)) {
    report(name, "cannot read");
    ok = false;
  }
  if (ok) {
    std::istringstream in(text);
    std::string first;
    std::getline(in, first);
    const std::string prefix = "; expect: ";
    if (first.compare(0, prefix.size(), prefix) != 0) {
      report(name, "missing '; expect:' line");
      ok = false;
    } else {
      std::istringstream words(first.substr(prefix.size()));
      words >> expect_kind;
      std::getline(words, expect_text);
      if (!expect_text.empty() && expect_text[0] == ' ')
        expect_text.erase(0, 1);
    }
  }
  if (ok && !ecil::assemble_text(text, bytes, error)) {
    report(name, "assemble: " + error);
    ok = false;
  }
  if (ok && ecil::dump_stream(bytes.data(), bytes.size(), options, dumped,
                              stream_error)) {
    report(name, "bad stream was accepted");
    ok = false;
  }
  if (ok) {
    const char *kind = stream_error.kind == ecil::an_error_kind::version
                         ? "version" : "format";
    if (expect_kind != kind)
      report(name, "expected " + expect_kind + " error, got " + kind + ": " +
                   stream_error.message);
    else if (stream_error.message.find(expect_text) == std::string::npos)
      report(name, "message '" + stream_error.message + "' lacks '" +
                   expect_text + "'");
    /* The same error must appear when the stream is chunked byte by byte. */
    ecil::a_dump_options chunked;
    std::string again;
    ecil::an_error chunk_error;
    chunked.chunk_size = 1;
    if (ecil::dump_stream(bytes.data(), bytes.size(), chunked, again,
                          chunk_error) || chunk_error.message !=
                                            stream_error.message)
      report(name, "chunked feed gives a different result: " +
                   chunk_error.message);
  }
}  /* test_bad_fixture */

std::vector<uint8_t> parse_hex(const std::string &text)
/*
Parse whitespace-separated hex bytes.
*/
{
  std::vector<uint8_t> bytes;
  std::istringstream in(text);
  std::string word;

  while (in >> word)
    bytes.push_back(static_cast<uint8_t>(std::strtoul(word.c_str(), nullptr,
                                                      16)));
  return bytes;
}  /* parse_hex */

void test_spec_example(const std::string &dir)
/*
The example of spec section 10 must assemble to exactly the documented bytes.
*/
{
  static const char expected[] =
      "45 00 00 00 03 00 00 00 "
      "01 01 81 66 "
      "12 01 20 C3 04 04 "
      "16 02 01 00 A2 01 01 "
      "30 03 02 00 01 01 "
      "40 03 00 "
      "42 01 01 01 C0 00 42 02 01 01 C0 00 "
      "70 01 72 00 70 02 72 00 8A 00 D0 01 "
      "70 01 72 00 70 02 72 00 80 01 D1 7B 01 00 D2 5C C3 41 00";
  std::string text;
  std::vector<uint8_t> bytes;
  std::string error;
  std::vector<uint8_t> want = parse_hex(expected);

  if (!read_file(dir + "/example_f.txt", text) ||
      !ecil::assemble_text(text, bytes, error)) {
    report("spec_example", "cannot assemble example_f.txt: " + error);
    return;
  }
  auto at = std::search(bytes.begin(), bytes.end(), want.begin(), want.end());
  if (at == bytes.end())
    report("spec_example", "the region frame differs from spec section 10");
}  /* test_spec_example */

void test_writer_golden(const std::string &dir)
/*
Round-trip the writer-owned golden streams (hex text files).
*/
{
  DIR *d = opendir(dir.c_str());

  if (d == nullptr)
    return;
  std::vector<std::string> names;
  while (struct dirent *entry = readdir(d)) {
    std::string name = entry->d_name;
    if (name.size() > 4 && name.compare(name.size() - 4, 4, ".hex") == 0)
      names.push_back(name);
  }
  closedir(d);
  std::sort(names.begin(), names.end());
  for (const std::string &name : names) {
    std::string text;
    std::string dumped;
    std::string error;
    std::vector<uint8_t> again;
    ecil::an_error stream_error;
    ecil::a_dump_options options;

    if (!read_file(dir + "/" + name, text)) {
      report(name, "cannot read");
      continue;
    }
    std::vector<uint8_t> bytes = parse_hex(text);
    bool ok = ecil::dump_stream(bytes.data(), bytes.size(), options, dumped,
                                stream_error);
    bool is_abort = name.find("abort") != std::string::npos;
    if (!ok) {
      report("golden " + name, stream_error.message + "\n" + dumped);
    } else if (!ecil::assemble_text(dumped, again, error) || again != bytes) {
      report("golden " + name, "dump/asm round trip differs: " + error);
    } else if (is_abort && dumped.find("frame ABORT") == std::string::npos) {
      report("golden " + name, "abort frame missing from the dump");
    }
  }
}  /* test_writer_golden */

void test_schema()
/*
The opcode table and the operand rules agree.
*/
{
  std::string problem;

  if (!ecil::schema_is_consistent(problem))
    report("schema", problem);
  if (ecil::find_opcode_info(0x00) != nullptr ||
      ecil::find_opcode_info(0xC0) != nullptr ||
      ecil::find_opcode_info(0xC1) != nullptr ||
      ecil::find_opcode_info(0xC7) != nullptr)
    report("schema", "a reserved opcode value is assigned");
}  /* test_schema */

void test_stress()
/*
Deep nesting and large arrays must not use the call stack.
*/
{
  const int depth = 300000;
  std::string text = "ecil 1.0 features=0x00000000\nframe HEADER\n"
                     "  STR 1 \"x\"\nframe REGION\n  TY_INT 1 32 true 4 4\n"
                     "  TY_FUNC 2 1 0 []\n  DECL_FUNC 3 2 0 1 1\n"
                     "  FUNC_BEGIN 3 0\n";
  std::vector<uint8_t> bytes;
  std::string error;
  std::string dumped;
  ecil::an_error stream_error;
  ecil::a_dump_options options;

  options.max_depth = 0;  /* The default limit is far below this depth. */
  for (int k = 0; k < depth; ++k)
    text += "  BLOCK_BEGIN\n";
  for (int k = 0; k < depth; ++k)
    text += "  BLOCK_END\n";
  text += "  FUNC_END 0\nframe END\n  END 2 0\n";
  if (!ecil::assemble_text(text, bytes, error))
    report("stress", "assemble: " + error);
  else if (!ecil::dump_stream(bytes.data(), bytes.size(), options, dumped,
                              stream_error))
    report("stress", "deep nesting rejected: " + stream_error.message);

  std::string wide = "ecil 1.0 features=0x00000000\nframe HEADER\n"
                     "  STR 1 \"x\"\nframe DECLS\n  TY_INT 1 32 true 4 4\n"
                     "  TY_FUNC 2 1 0 [";
  for (int k = 0; k < 100000; ++k)
    wide += k ? ", 1" : "1";
  wide += "]\nframe END\n  END 2 0\n";
  dumped.clear();
  if (!ecil::assemble_text(wide, bytes, error))
    report("stress", "assemble wide: " + error);
  else if (!ecil::dump_stream(bytes.data(), bytes.size(), options, dumped,
                              stream_error))
    report("stress", "wide array rejected: " + stream_error.message);
}  /* test_stress */

void test_walk_time()
/*
The structural rules of the bracket tracker (cleanups, conditionals, loop
conditions) run in constant time per record, whatever the nesting: each of
these valid streams made them scan back over the open brackets or cleanups
(quadratic: minutes at this size).  The limit is generous so that a loaded
host does not fail it.
*/
{
  const char *head = "ecil 1.2 features=0x00000000\nframe HEADER\n"
                     "  STR 1 \"x86_64-unknown-linux-gnu\"\n"
                     "  HDR_TARGET 1 nil nil 64 64 6\n  HDR_LANG 1 201703 6\n"
                     "frame REGION\n  TY_INT 1 32 true 4 4\n  TY_VOID 2\n"
                     "  STR 2 \"f\"\n  TY_FUNC 3 2 0 []\n"
                     "  DECL_FUNC 20 3 0 1 2\n  FUNC_BEGIN 20 0\n";
  const char *tail = "  FUNC_END 1\nframe END\n  END 2 0\n";
  const int count = 200000;
  const char *names[] = {"cleanups in nested blocks",
                         "cleanups in nested conditionals",
                         "deactivatable cleanups ended in order"};

  for (int kind = 0; kind < 3; ++kind) {
    std::string text = head;
    std::vector<uint8_t> bytes;
    std::string error;
    std::string dumped;
    ecil::an_error stream_error;
    ecil::a_dump_options options;

    options.max_depth = 0;  /* The default limit is far below this depth. */
    if (kind == 0) {
      for (int k = 0; k < count; ++k)
        text += "  BLOCK_BEGIN\n";
      for (int k = 0; k < count; ++k)
        text += "  CLEANUP_BEGIN 3 nil 0\n  CLEANUP_BODY\n";
      for (int k = 0; k < count; ++k)
        text += "  BLOCK_END\n";
    } else if (kind == 1) {
      text += "  FULLEXPR_BEGIN\n";
      for (int k = 0; k < count; ++k)
        text += "  CONST_INT 1 1\n  TO_BOOL\n  TERN_BEGIN nil\n";
      for (int k = 0; k < count; ++k)
        text += "  CLEANUP_BEGIN 3 nil 0\n  CLEANUP_BODY\n";
      for (int k = 0; k < count; ++k)
        text += "  CONST_INT 1 0\n  TERN_ELSE\n  CONST_INT 1 0\n"
                "  TERN_END\n";
      text += "  FULLEXPR_END\n";
    } else {
      text += "  FULLEXPR_BEGIN\n";
      for (int k = 0; k < count; ++k)
        text += "  CLEANUP_BEGIN 2 nil 1\n  CLEANUP_BODY\n";
      for (int k = 0; k < count; ++k)
        text += "  CLEANUP_END\n";
      text += "  FULLEXPR_END\n";
    }
    text += tail;
    if (!ecil::assemble_text(text, bytes, error)) {
      report("walk time", std::string(names[kind]) + ": assemble: " + error);
    } else {
      auto start = std::chrono::steady_clock::now();
      bool ok = ecil::dump_stream(bytes.data(), bytes.size(), options, dumped,
                                  stream_error);
      double seconds = std::chrono::duration<double>(
          std::chrono::steady_clock::now() - start).count();

      if (!ok)
        report("walk time", std::string(names[kind]) + ": rejected: " +
                                stream_error.message);
      else if (seconds > 5.0)
        report("walk time", std::string(names[kind]) + ": " +
                                std::to_string(seconds) + " s for " +
                                std::to_string(count) + " records (it must "
                                "be linear)");
    }
  }
}  /* test_walk_time */

void test_max_depth()
/*
The reader's max_depth option: exactly that many open brackets pass, one more
is a format error (the default, 0, is no limit).
*/
{
  for (int depth = 100; depth <= 101; ++depth) {
    std::string text = "ecil 1.0 features=0x00000000\nframe HEADER\n"
                       "  STR 1 \"x\"\nframe REGION\n"
                       "  TY_INT 1 32 true 4 4\n  TY_FUNC 2 1 0 []\n"
                       "  DECL_FUNC 3 2 0 1 1\n  FUNC_BEGIN 3 0\n";
    std::vector<uint8_t> bytes;
    std::string error;
    std::string dumped;
    ecil::an_error stream_error;
    ecil::a_dump_options options;

    for (int k = 0; k < depth; ++k)
      text += "  BLOCK_BEGIN\n";
    for (int k = 0; k < depth; ++k)
      text += "  BLOCK_END\n";
    text += "  FUNC_END 0\nframe END\n  END 2 0\n";
    options.max_depth = 100;
    if (!ecil::assemble_text(text, bytes, error)) {
      report("max_depth", "assemble: " + error);
    } else {
      bool ok = ecil::dump_stream(bytes.data(), bytes.size(), options, dumped,
                                  stream_error);

      if (depth == 100 && !ok)
        report("max_depth", "100 deep rejected: " + stream_error.message);
      else if (depth == 101 &&
               (ok || stream_error.message.find("deeper than the limit of "
                                                "100") == std::string::npos))
        report("max_depth", "101 deep not rejected as expected");
      options.max_depth = 0;
      dumped.clear();
      if (!ecil::dump_stream(bytes.data(), bytes.size(), options, dumped,
                             stream_error))
        report("max_depth", "no limit rejected: " + stream_error.message);
    }
  }
}  /* test_max_depth */


std::string block_stream(int depth)
/*
A stream whose one function holds depth nested empty blocks.
*/
{
  std::string text = "ecil 1.0 features=0x00000000\nframe HEADER\n"
                     "  STR 1 \"x\"\nframe REGION\n"
                     "  TY_INT 1 32 true 4 4\n  TY_FUNC 2 1 0 []\n"
                     "  DECL_FUNC 3 2 0 1 1\n  FUNC_BEGIN 3 0\n";

  for (int k = 0; k < depth; ++k)
    text += "  BLOCK_BEGIN\n";
  for (int k = 0; k < depth; ++k)
    text += "  BLOCK_END\n";
  text += "  FUNC_END 0\nframe END\n  END 2 0\n";
  return text;
}  /* block_stream */

void test_default_depth()
/*
The default limit (ECIL_MAX_DEPTH_DEFAULT) is on for every reader: exactly
that many open brackets pass, one more is a format error whose text names the
limit and says who may raise it; the API settings map as documented (0 the
default, UINT32_MAX none).  The number itself is never written here.
*/
{
  const int limit = static_cast<int>(ECIL_MAX_DEPTH_DEFAULT);

  if (ecil::depth_limit_from_setting(0) != ECIL_MAX_DEPTH_DEFAULT ||
      ecil::depth_limit_from_setting(UINT32_MAX) != 0 ||
      ecil::depth_limit_from_setting(1) != 1 ||
      ecil::depth_limit_from_setting(UINT32_MAX - 1) != UINT32_MAX - 1)
    report("default_depth", "depth_limit_from_setting maps wrongly");
  if (ecil::a_reader_options().max_depth != ECIL_MAX_DEPTH_DEFAULT ||
      ecil::a_dump_options().max_depth != ECIL_MAX_DEPTH_DEFAULT)
    report("default_depth", "an options default is not the library default");
  for (int depth = limit; depth <= limit + 1; ++depth) {
    std::vector<uint8_t> bytes;
    std::string error;
    std::string dumped;
    ecil::an_error stream_error;
    ecil::a_dump_options options;   /* the default */

    if (!ecil::assemble_text(block_stream(depth), bytes, error)) {
      report("default_depth", "assemble: " + error);
    } else {
      bool ok = ecil::dump_stream(bytes.data(), bytes.size(), options, dumped,
                                  stream_error);

      if (depth == limit && !ok)
        report("default_depth",
               "the limit itself rejected: " + stream_error.message);
      else if (depth == limit + 1 &&
               (ok || stream_error.message.find("--max-depth") ==
                          std::string::npos))
        report("default_depth", "one over the default limit not rejected "
                                "with the option named");
      options.max_depth = 0;
      dumped.clear();
      if (!ecil::dump_stream(bytes.data(), bytes.size(), options, dumped,
                             stream_error))
        report("default_depth", "no limit rejected: " + stream_error.message);
    }
  }
}  /* test_default_depth */

void test_throw_depth()
/*
THROW_BEGIN .. THROW_END is not a bracket but counts toward the depth limit
(K1 lists it): N nested THROWs pass a limit of N and fail N - 1, and the
count adds to the open brackets (a THROW inside a block is 2).  The stream
is the one of ecil-stress-gen.py's `throws` kind.
*/
{
  for (int depth = 5; depth <= 6; ++depth) {
    std::string text = "ecil 1.2 features=0x00000000\nframe HEADER\n"
                       "  STR 1 \"x86_64-unknown-linux-gnu\"\n"
                       "  HDR_TARGET 1 nil nil 64 64 6\n"
                       "  HDR_LANG 1 201703 6\nframe DECLS\n"
                       "  TY_INT 1 32 true 4 4\n  STR 10 \"f\"\n"
                       "  STR 122 \"_ZTIi\"\n  TY_FUNC 20 1 0 []\n"
                       "  DECL_FUNC 30 20 0 1 10\n"
                       "  DECL_ABI_DATA 123 2 1 0 0 122\n"
                       "  TYPEINFO_DEF 123 0 0 nil nil\nframe REGION\n"
                       "  FUNC_BEGIN 30 0\n  LOCAL 2 1 nil 4 0\n"
                       "  FULLEXPR_BEGIN\n";
    std::vector<uint8_t> bytes;
    std::string error;
    std::string dumped;
    ecil::an_error stream_error;
    ecil::a_dump_options options;

    for (int k = 0; k < depth; ++k)
      text += "  THROW_BEGIN 1\n";
    for (int k = 0; k < depth; ++k)
      text += "  CONST_INT 1 5\n  STORE 2 0\n  THROW_END 123 nil\n";
    text += "  FULLEXPR_END\n  CONST_INT 1 0\n  RETURN_STMT true\n"
            "  FUNC_END 0\nframe END\n  END 3 0\n";
    /* depth THROWs and the FULLEXPR: depth + 1 counted */
    options.max_depth = static_cast<uint32_t>(6);
    if (!ecil::assemble_text(text, bytes, error)) {
      report("throw_depth", "assemble: " + error);
    } else {
      bool ok = ecil::dump_stream(bytes.data(), bytes.size(), options, dumped,
                                  stream_error);

      if (depth == 5 && !ok)
        report("throw_depth", "5 throws + FULLEXPR rejected at 6: " +
                                  stream_error.message);
      else if (depth == 6 &&
               (ok || stream_error.message.find("deeper than the limit of "
                                                "6") == std::string::npos))
        report("throw_depth", "6 throws + FULLEXPR not rejected at 6");
    }
  }
}  /* test_throw_depth */

void test_cleanup_depth()
/*
SEC-D3-3: an active cleanup counts toward the depth limit from its
CLEANUP_BODY to the end of its scope region (the emitter nests one
cir.cleanup.scope per cleanup).  N cleanups in one function body pass a limit
of N and fail N - 1; CLEANUP_END (the deactivation of a DEACTIVATABLE cleanup)
does not take one off; a block adds one on top; the count falls when the
region closes (a cleanup in a block that has ended no longer counts).
*/
{
  struct a_case {
    const char *name;
    const char *body;     /* Function body records. */
    uint32_t    limit;
    bool        passes;
  };
  static const a_case cases[] = {
    {"3 cleanups at 3", "CLEANUP_BEGIN 3 nil 0\n CLEANUP_BODY\n"
                        "CLEANUP_BEGIN 3 nil 0\n CLEANUP_BODY\n"
                        "CLEANUP_BEGIN 3 nil 0\n CLEANUP_BODY\n", 3, true},
    {"3 cleanups at 2", "CLEANUP_BEGIN 3 nil 0\n CLEANUP_BODY\n"
                        "CLEANUP_BEGIN 3 nil 0\n CLEANUP_BODY\n"
                        "CLEANUP_BEGIN 3 nil 0\n CLEANUP_BODY\n", 2, false},
    {"block + 2 cleanups at 3", "BLOCK_BEGIN\n CLEANUP_BEGIN 3 nil 0\n "
                        "CLEANUP_BODY\n CLEANUP_BEGIN 3 nil 0\n CLEANUP_BODY\n"
                        "BLOCK_END\n", 3, true},
    {"block + 2 cleanups at 2", "BLOCK_BEGIN\n CLEANUP_BEGIN 3 nil 0\n "
                        "CLEANUP_BODY\n CLEANUP_BEGIN 3 nil 0\n CLEANUP_BODY\n"
                        "BLOCK_END\n", 2, false},
    {"closed block frees its cleanups", "BLOCK_BEGIN\n CLEANUP_BEGIN 3 nil 0\n "
                        "CLEANUP_BODY\n CLEANUP_BEGIN 3 nil 0\n CLEANUP_BODY\n"
                        "BLOCK_END\n BLOCK_BEGIN\n CLEANUP_BEGIN 3 nil 0\n "
                        "CLEANUP_BODY\n BLOCK_END\n", 3, true},
    {"deactivated cleanup still counts", "CLEANUP_BEGIN 3 nil 1\n CLEANUP_BODY\n"
                        "CLEANUP_END\nCLEANUP_BEGIN 3 nil 0\n CLEANUP_BODY\n",
                        1, false},
    {"deactivated cleanup counts 1", "CLEANUP_BEGIN 3 nil 1\n CLEANUP_BODY\n"
                        "CLEANUP_END\n", 1, true}
  };

  for (const a_case &c : cases) {
    std::string text = "ecil 1.2 features=0x00000000\nframe HEADER\n"
                       "  STR 1 \"x86_64-unknown-linux-gnu\"\n"
                       "  HDR_TARGET 1 nil nil 64 64 6\n"
                       "  HDR_LANG 1 201703 6\nframe DECLS\n"
                       "  TY_INT 1 32 true 4 4\n  STR 10 \"f\"\n"
                       "  TY_FUNC 20 1 0 []\n  DECL_FUNC 30 20 0 1 10\n"
                       "frame REGION\n  FUNC_BEGIN 30 0\n";
    std::vector<uint8_t> bytes;
    std::string error;
    std::string dumped;
    ecil::an_error stream_error;
    ecil::a_dump_options options;

    text += c.body;
    text += "  CONST_INT 1 0\n  RETURN_STMT true\n  FUNC_END 0\n"
            "frame END\n  END 3 0\n";
    options.max_depth = c.limit;
    if (!ecil::assemble_text(text, bytes, error)) {
      report("cleanup_depth", std::string(c.name) + ": assemble: " + error);
    } else {
      bool ok = ecil::dump_stream(bytes.data(), bytes.size(), options, dumped,
                                  stream_error);

      if (c.passes && !ok)
        report("cleanup_depth", std::string(c.name) + ": rejected: " +
                                    stream_error.message);
      else if (!c.passes &&
               (ok || stream_error.message.find("deeper than the limit of ") ==
                          std::string::npos))
        report("cleanup_depth", std::string(c.name) + ": not rejected");
    }
  }
}  /* test_cleanup_depth */

void test_region_table()
/*
The validator's region rules are the K1 table ECIL_SCOPE_REGIONS (29 rows):
every row is in the validator's table, in the order of the macro, an opcode
once, a row that opens names a region kind and one that does not names none,
and every region record of the bracket table (a record that opens or closes
a scope region: BLOCK, FOR, IF, WHILE, DO, SWITCH, FULLEXPR, STATIC_INIT,
MEMINIT, ARRAY_CTOR, ARRAY_DTOR, TRY, and FUNC) has its rows.
*/
{
  size_t row = 0;
  std::set<unsigned> seen;

#define ECIL_CHECK_ROW(op_, c_, o_, k_)                                      \
  do {                                                                       \
    if (row >= ecil::region_rule_count ||                                    \
        ecil::region_rules[row].opcode != eop_##op_ ||                       \
        ecil::region_rules[row].closes != c_ ||                              \
        ecil::region_rules[row].opens != o_ ||                               \
        ecil::region_rules[row].open_kind != ecil::rk_##k_)                  \
      report("region_table", "row " #op_ " is not as the macro says");       \
    if (!seen.insert(eop_##op_).second)                                      \
      report("region_table", "opcode " #op_ " twice");                       \
    if ((o_ != 0) != (ecil::rk_##k_ != ecil::rk_none))                       \
      report("region_table", "row " #op_ ": opens and kind disagree");       \
    ++row;                                                                   \
  } while (0);
  ECIL_SCOPE_REGIONS(ECIL_CHECK_ROW)
#undef ECIL_CHECK_ROW
  if (row != ecil::region_rule_count)
    report("region_table", "the validator has " +
           std::to_string(ecil::region_rule_count) + " rows, the macro " +
           std::to_string(row));
  /* Every record that opens or closes a bracket and is a region record has
     both its rows: the begin of each pair below has a row that opens, the
     end one that closes. */
  static const unsigned pairs[][2] = {
    {eop_block_begin, eop_block_end}, {eop_for_begin, eop_for_end},
    {eop_if_begin, eop_if_end}, {eop_while_body, eop_while_end},
    {eop_do_begin, eop_do_cond}, {eop_switch_begin, eop_switch_end},
    {eop_fullexpr_begin, eop_fullexpr_end},
    {eop_static_init_begin, eop_static_init_end},
    {eop_meminit_begin, eop_meminit_end},
    {eop_array_ctor_begin, eop_array_ctor_end},
    {eop_array_dtor_begin, eop_array_dtor_end},
    {eop_try_begin, eop_try_end}, {eop_func_begin, eop_func_end}};

  for (const auto &pair : pairs) {
    if (!seen.count(pair[0]) || !seen.count(pair[1]))
      report("region_table", "a region pair is missing from the table");
  }
}  /* test_region_table */

class a_bracket_recorder : public ecil::a_stream_handler {
/*
Records which opcodes the validator treated as opening or closing a bracket.
*/
public:
  std::set<unsigned> opened;
  std::set<unsigned> closed;

  bool on_preamble(const ecil::a_preamble &) override { return true; }
  bool on_frame_begin(const ecil::a_frame_info &) override { return true; }
  bool on_record(const ecil::a_record &record,
                 const ecil::a_record_context &context) override
  {
    if (context.scope.bracket_action == ecil::eba_open)
      opened.insert(record.opcode);
    else if (context.scope.bracket_action == ecil::eba_close)
      closed.insert(record.opcode);
    return true;
  }
  bool on_frame_end(const ecil::a_frame_info &) override { return true; }
  bool on_extension_frame(const ecil::a_frame_info &) override
    { return true; }
};  /* a_bracket_recorder */

void test_bracket_table(const std::string &dir,
                        const std::vector<std::string> &names)
/*
The validator's bracket-pushing and bracket-popping opcodes, as the good
fixtures show them, are exactly the openers and closers of
ECIL_BRACKET_OPENERS (K1): the writer's depth counter derives from the same
table.  Every pair must be seen in at least one fixture.
*/
{
  std::set<unsigned> want_open;
  std::set<unsigned> want_close;
  a_bracket_recorder recorder;

#define ECIL_TEST_PAIR(opener, closer)  \
  want_open.insert(eop_##opener); \
  want_close.insert(eop_##closer);
  ECIL_BRACKET_OPENERS(ECIL_TEST_PAIR)
#undef ECIL_TEST_PAIR
  /* THROW_BEGIN .. THROW_END counts toward the depth limit but is not a
     bracket of the matcher (push_bracket): it is in K1, not in the events;
     test_throw_depth checks that it counts. */
  want_open.erase(eop_throw_begin);
  want_close.erase(eop_throw_end);
  for (const std::string &name : names) {
    std::string text;
    std::vector<uint8_t> bytes;
    std::string error;

    if (name.compare(0, 4, "bad_") == 0 ||
        !read_file(dir + "/" + name, text) ||
        !ecil::assemble_text(text, bytes, error))
      continue;
    ecil::a_stream_reader reader(recorder);
    reader.consume(bytes.data(), bytes.size());
  }
  for (unsigned op : recorder.opened) {
    if (want_open.count(op) == 0)
      report("bracket_table", std::string("the validator opens a bracket "
                                          "with ") + ecil::find_opcode_info(
                                  static_cast<uint8_t>(op))->name +
                                  ", which K1 does not list as an opener");
  }
  for (unsigned op : recorder.closed) {
    if (want_close.count(op) == 0)
      report("bracket_table", std::string("the validator closes a bracket "
                                          "with ") + ecil::find_opcode_info(
                                  static_cast<uint8_t>(op))->name +
                                  ", which K1 does not list as a closer");
  }
  for (unsigned op : want_open) {
    if (recorder.opened.count(op) == 0)
      report("bracket_table", std::string("no good fixture shows the "
                                          "opener ") + ecil::find_opcode_info(
                                  static_cast<uint8_t>(op))->name);
  }
  for (unsigned op : want_close) {
    if (recorder.closed.count(op) == 0)
      report("bracket_table", std::string("no good fixture shows the "
                                          "closer ") + ecil::find_opcode_info(
                                  static_cast<uint8_t>(op))->name);
  }
}  /* test_bracket_table */

}  /* anonymous namespace */

int main(int argc, char **argv)
/*
Run all format tests; return the number of failures (capped at 1).
*/
{
  int status = 0;
  std::string dir = argc >= 2 ? argv[1] : "";
  std::vector<std::string> names;
  int good = 0;
  int bad = 0;

  if (argc < 2) {
    std::fprintf(stderr,
                 "usage: format_tests <fixtures-dir> [<golden-dir>]\n");
    status = 2;
  } else {
    names = list_fixtures(dir);
    test_schema();
  }
  for (const std::string &name : names) {
    if (name.compare(0, 4, "bad_") == 0) {
      test_bad_fixture(dir, name);
      ++bad;
    } else {
      test_good_fixture(dir, name);
      ++good;
    }
  }
  if (status == 0) {
    test_spec_example(dir);
    if (argc > 2)
      test_writer_golden(argv[2]);
    test_stress();
    test_walk_time();
    test_max_depth();
    test_cleanup_depth();
    test_region_table();
    test_default_depth();
    test_throw_depth();
    test_bracket_table(dir, names);
    std::printf("format_tests: %d good fixtures, %d bad fixtures, "
                "%d failures\n", good, bad, failures);
    status = failures == 0 ? 0 : 1;
  }
  return status;
}  /* main */
