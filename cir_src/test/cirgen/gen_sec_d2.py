#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
# ECIL text of the streams of the M6.1c SEC-D2 tests (the header is not
# included):
#
#   gen_sec_d2.py decls N   N unnamed DECL_FUNCs that the stream defines
#                           (DEFINED_HERE) and never gives a body: decision
#                           12 looks at each one (SEC-D2-4)
#   gen_sec_d2.py overlap E L
#                           an array of L ints with E overlapping entries
#                           C_REPEAT 0 L of a non-zero int (SEC-D2-3)
#   gen_sec_d2.py zeroleaf E L
#                           an array of L zero-length arrays of pointers to
#                           data members with E overlapping entries
#                           C_REPEAT 0 L of C_ZERO (a zero-leaf value)
#   gen_sec_d2.py vars N    N variables of a record type that has no body
#                           (the incomplete-global scan of finish)
import sys


def decls(n):
    out = ["frame DECLS", "  TY_FUNC 21 1 0 []"]
    for k in range(n):
        out.append("  DECL_FUNC %d 21 0 1 nil" % (1000 + k))
    out += ["frame END", "  END auto 0"]
    return "\n".join(out) + "\n"


def variables(n):
    out = ["frame DECLS", '  STR 100 "T"', "  TY_RECORD_DECL 41 0 100"]
    for k in range(n):
        out.append('  STR %d "v%d"' % (200 + k, k))
        out.append("  DECL_VAR %d 41 0 0 0 %d" % (1000 + k, 200 + k))
    out += ["frame END", "  END auto 0"]
    return "\n".join(out) + "\n"


def overlap(entries, length):
    out = ["frame DECLS", "  TY_ARRAY 41 1 %d 0" % length, '  STR 10 "v"',
           "  DECL_VAR 42 41 0 1 4 10", "  C_AGG_BEGIN 41"]
    for k in range(entries):
        out += ["  C_REPEAT 0 %d" % length, "  C_INT 1 %d" % (k + 1)]
    out += ["  C_AGG_END", "  VAR_INIT 42", "frame END", "  END auto 0"]
    return "\n".join(out) + "\n"


def zeroleaf(entries, length):
    out = ["frame DECLS", '  STR 100 "S"', '  STR 101 "m"', '  STR 102 "v"',
           "  TY_RECORD_DECL 201 0 100", "  TY_RECORD_BODY 201 8 8 8 0 1",
           "  REC_FIELD 1 0 nil nil 101 0", "  TY_DATA_MEMBER 202 1 201",
           "  TY_ARRAY 203 202 0 0", "  TY_ARRAY 204 203 %d 0" % length,
           "  DECL_VAR 300 204 0 1 8 102", "  C_AGG_BEGIN 204"]
    for k in range(entries):
        out += ["  C_REPEAT 0 %d" % length, "  C_ZERO 203"]
    out += ["  C_AGG_END", "  VAR_INIT 300", "frame END", "  END auto 0"]
    return "\n".join(out) + "\n"


if __name__ == "__main__":
    if sys.argv[1] == "zeroleaf":
        sys.stdout.write(zeroleaf(int(sys.argv[2]), int(sys.argv[3])))
    elif sys.argv[1] == "overlap":
        sys.stdout.write(overlap(int(sys.argv[2]), int(sys.argv[3])))
    else:
        sys.stdout.write({"decls": decls, "vars": variables}[sys.argv[1]](
            int(sys.argv[2])))
