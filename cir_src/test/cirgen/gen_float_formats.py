#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
"""The float-format matrix (M6.1c, F2): ECIL text and the gcc driver that
checks it.

  gen_float_formats.py ecil     the DECLS, REGION and GLOBALS frames (after
                                Inputs/header.txt)
  gen_float_formats.py driver   the C program that calls every function and
                                compares its result with gcc's own arithmetic

The six formats are _Float16 (format 0), __bf16 (1), float (2), double (3),
long double (the x87 80-bit format, 4) and _Float128 (5).  Every function
takes and returns an int (or a long long), so that nothing depends on how the
formats are passed: add, sub, mul and div of two values, neg, the six
comparisons, the casts between every two formats, the casts of 64-bit
integers, and the value of a constant given with FBITS.  Global variables
hold the constants of the formats whose FBITS is not 4 or 8 bytes.
"""
import struct
import sys

# (letter, ECIL type id, C type, format, size, align)
FORMATS = [("h", 20, "_Float16", 0, 2, 2), ("b", 21, "__bf16", 1, 2, 2),
           ("f", 9, "float", 2, 4, 4), ("d", 10, "double", 3, 8, 8),
           ("x", 16, "long double", 4, 16, 16),
           ("q", 22, "_Float128", 5, 16, 16)]
INT, LONG = 1, 3
FIRST_STR = 10   # string and G-ids are dense: the first ones after the
FIRST_GID = 40   # header's and the type ids
ARITH = [("add", "ADD", "+"), ("sub", "SUB", "-"), ("mul", "MUL", "*"),
         ("div", "DIV", "/")]
COMPARES = [("lt", 0, "<"), ("le", 1, "<="), ("gt", 2, ">"), ("ge", 3, ">="),
            ("eq", 4, "=="), ("ne", 5, "!=")]
VALUES = [-100, -7, -3, -1, 0, 1, 2, 3, 7, 100]
LONG_VALUES = [-1000, -7, 0, 1, 255, 1000]


def constant_bits():
    """The bit pattern of 1.5 and 2.0 in the formats whose constants the
    stream gives as FBITS (as integers, most significant byte first)."""
    half = int.from_bytes(struct.pack("<e", 1.5), "little")
    single = int.from_bytes(struct.pack("<f", 1.5), "little")
    return {
        "h": (2, half, int.from_bytes(struct.pack("<e", 2.0), "little")),
        "b": (2, single >> 16, 0x4000),
        "x": (10, (0x3fff << 64) | (1 << 63) | (1 << 62), (0x4000 << 64) |
              (1 << 63)),
        "q": (16, (0x3fff << 112) | (1 << 111), 0x4000 << 112),
    }


def hexed(value, size):
    return "0x%0*x" % (size * 2, value)


def ecil():
    lines = []
    out = lines.append
    out("frame DECLS")
    for letter, tid, _, fmt, size, align in FORMATS:
        if tid >= 20:
            out("  TY_FLOAT %d %d %d %d" % (tid, fmt, size, align))
    out("  TY_FUNC 30 1 0 [1]")
    out("  TY_FUNC 31 1 0 [1, 1]")
    out("  TY_FUNC 32 3 0 [3]")
    out("  TY_FUNC 33 1 0 []")
    functions = []     # (name, function type, params, body lines)

    def add(name, ftype, params, body):
        functions.append((name, ftype, params, body))

    def load(index, to):
        return ["  LREF %d" % index, "  LOAD 0", "  CAST 6 %d" % to]

    for letter, tid, _, _, _, _ in FORMATS:
        for name, op, _ in ARITH:
            add("%s_%s" % (name, letter), 31, [INT, INT],
                load(1, tid) + load(2, tid) + ["  %s 0" % op,
                                               "  CAST 7 %d" % INT])
        add("neg_%s" % letter, 30, [INT],
            load(1, tid) + ["  NEG 0", "  CAST 7 %d" % INT])
        for name, kind, _ in COMPARES:
            add("%s_%s" % (name, letter), 31, [INT, INT],
                load(1, tid) + load(2, tid) + ["  CMP %d" % kind,
                                               "  CAST 4 %d" % INT])
        add("ll_%s" % letter, 32, [LONG],
            ["  LREF 1", "  LOAD 0", "  CAST 6 %d" % tid,
             "  CAST 7 %d" % LONG])
        for other, otid, _, _, _, _ in FORMATS:
            if other != letter:
                add("cast_%s_%s" % (letter, other), 30, [INT],
                    load(1, tid) + ["  CAST 8 %d" % otid,
                                    "  CAST 7 %d" % INT])
    bits = constant_bits()
    for letter, tid, _, _, _, _ in FORMATS:
        if letter in bits:
            size, one_and_half, two = bits[letter]
            add("const_%s" % letter, 33, [],
                ["  CONST_FLOAT %d fbits:%d:%s" % (tid, size,
                                                  hexed(one_and_half, size)),
                 "  CONST_FLOAT %d fbits:%d:%s" % (tid, size,
                                                  hexed(two, size)),
                 "  MUL 0", "  CAST 7 %d" % INT])
    sid = FIRST_STR
    for name, ftype, _, _ in functions:
        out('  STR %d "%s"' % (sid, name))
        out("  DECL_FUNC %d %d 0 1 %d" % (sid - FIRST_STR + FIRST_GID, ftype,
                                         sid))
        sid += 1
    for letter in bits:
        out('  STR %d "g_%s"' % (sid, letter))
        sid += 1
    out("frame REGION")
    gid = FIRST_GID
    for name, ftype, params, body in functions:
        out("  FUNC_BEGIN %d 0" % gid)
        for number, ptype in enumerate(params, 1):
            out("  PARAM %d %d %d nil 0" % (number, ptype, ptype))
        lines.extend(body)
        out("  RETURN_STMT true")
        out("  FUNC_END 0")
        gid += 1
    out("frame GLOBALS")
    sid = FIRST_STR + len(functions)
    gid = FIRST_GID + len(functions)
    for letter in bits:
        tid = [f[1] for f in FORMATS if f[0] == letter][0]
        size, one_and_half, _ = bits[letter]
        out("  DECL_VAR %d %d 0 1 0 %d" % (gid, tid, sid))
        out("  C_FLOAT %d fbits:%d:%s" % (tid, size,
                                         hexed(one_and_half, size)))
        out("  VAR_INIT %d" % gid)
        sid += 1
        gid += 1
    out("frame END")
    out("  END auto 0")
    return "\n".join(lines) + "\n"


def driver():
    lines = ["#include <stdio.h>", "#include <string.h>"]
    out = lines.append
    for letter, _, ctype, _, _, _ in FORMATS:
        out("typedef %s T_%s;" % (ctype, letter))
    for letter, _, _, _, _, _ in FORMATS:
        for name, _, _ in ARITH + COMPARES:
            out("extern int %s_%s(int, int);" % (name, letter))
        out("extern int neg_%s(int);" % letter)
        out("extern long long ll_%s(long long);" % letter)
        for other, _, _, _, _, _ in FORMATS:
            if other != letter:
                out("extern int cast_%s_%s(int);" % (letter, other))
    bits = constant_bits()
    for letter in bits:
        out("extern int const_%s(void);" % letter)
        out("extern T_%s g_%s;" % (letter, letter))
    out("static int failures;")
    out("/* The result is rounded to the type first: gcc keeps half and "
        "bfloat16 arithmetic in")
    out("   float (FLT_EVAL_METHOD 16) until it is stored, the library "
        "rounds every operation. */")
    out("#define ARITH(T, a, op, b) ({ volatile T r_ = (T)(a) op (T)(b); "
        "(int)r_; })")
    out("#define CHECK(call, expected, what, a, b) do { \\")
    out("  long long got = (call); long long want = (expected); \\")
    out("  if (got != want) { ++failures; \\")
    out('    printf("FAIL %s(%d, %d): got %lld, want %lld\\n", what, '
        '(int)(a), (int)(b), got, want); } } while (0)')
    out("int main(void)")
    out("{")
    out("  static const int values[] = {%s};" %
        ", ".join(str(v) for v in VALUES))
    out("  static const long long longs[] = {%s};" %
        ", ".join(str(v) for v in LONG_VALUES))
    out("  volatile int sink = 0;")
    out("  for (unsigned i = 0; i < sizeof values / sizeof *values; ++i) {")
    out("    int a = values[i];")
    out("    (void)sink;")
    for letter, _, _, _, _, _ in FORMATS:
        out("    CHECK(neg_%s(a), (int)(-(T_%s)a), \"neg_%s\", a, 0);"
            % (letter, letter, letter))
        for other, _, _, _, _, _ in FORMATS:
            if other != letter:
                out("    CHECK(cast_%s_%s(a), (int)(T_%s)(T_%s)a, "
                    "\"cast_%s_%s\", a, 0);"
                    % (letter, other, other, letter, letter, other))
    out("    for (unsigned j = 0; j < sizeof values / sizeof *values; ++j) {")
    out("      int b = values[j];")
    for letter, _, _, _, _, _ in FORMATS:
        for name, _, sign in ARITH:
            guard = "if (b != 0) " if name == "div" else ""
            out("      %sCHECK(%s_%s(a, b), ARITH(T_%s, a, %s, b), "
                "\"%s_%s\", a, b);"
                % (guard, name, letter, letter, sign, name, letter))
        for name, _, sign in COMPARES:
            out("      CHECK(%s_%s(a, b), (T_%s)a %s (T_%s)b, "
                "\"%s_%s\", a, b);"
                % (name, letter, letter, sign, letter, name, letter))
    out("    }")
    out("  }")
    out("  for (unsigned i = 0; i < sizeof longs / sizeof *longs; ++i) {")
    for letter, _, _, _, _, _ in FORMATS:
        out("    CHECK(ll_%s(longs[i]), (long long)(T_%s)longs[i], "
            "\"ll_%s\", longs[i], 0);" % (letter, letter, letter))
    out("  }")
    for letter, (size, one_and_half, two) in bits.items():
        pattern = one_and_half.to_bytes(size, "little")
        out("  {")
        out("    static const unsigned char want[%d] = {%s};"
            % (size, ", ".join(str(b) for b in pattern)))
        out("    unsigned char have[sizeof(T_%s)];" % letter)
        out("    memset(have, 0, sizeof have);")
        out("    memcpy(have, &g_%s, sizeof(T_%s) < %d ? sizeof(T_%s) : %d);"
            % (letter, letter, size, letter, size))
        out("    if (memcmp(have, want, %d) != 0) { ++failures; "
            "printf(\"FAIL g_%s bits\\n\"); }" % (size, letter))
        out("    CHECK(const_%s(), 3, \"const_%s\", 0, 0);" % (letter, letter))
        out("  }")
    out('  if (failures == 0) printf("float formats ok\\n");')
    out("  return failures != 0;")
    out("}")
    return "\n".join(lines) + "\n"


if __name__ == "__main__":
    sys.stdout.write(ecil() if sys.argv[1] == "ecil" else driver())
