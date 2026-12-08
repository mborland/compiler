#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
"""Print ecil-asm text for a synthetic stress stream.

usage: ecil-stress-gen.py KIND N [COPIES]   (the header comes from
test/cirgen/Inputs; COPIES, for gland and gtern only, is the number of globals)

Kinds:
  chain_left   int f(int a) { return a+1+1+...+1; }  N terms, left nested
  chain_right  int f(int a) { return a+(1+(1+...)); } N terms, deep stack
  elseif       if (a==0) r=0; else if (a==1) r=1; ... N deep, unbalanced
  nested_blocks N nested compound statements each with a local
  bottom_op    N empty blocks, one statement only innermost, nothing before
  mixed        N brackets, round-robin of block, if, while, do, for, switch
  type_nest    N record types, each holding the previous one, a global and a
               local of the outermost with a zero initializer, a store through
               the member chain (type_nest_global / type_nest_local: one)
  throws       N THROWs, each in the initializer of the one before (C++)
  x_throw_seq  N throw statements in a row in one block (C++; M6.2 TS)
  tries        N nested try blocks (C++ EH)
  mixed7       N brackets of block, if, while, switch, try with a ternary
               statement and an empty cleanup after each (the seven kinds)
  if_nest      N IFs, each directly in the previous one (no else, no blocks)
  do_nest      N nested do-while statements
  for_nest     N nested for(;;) statements
  switch_nest  N nested switches, each in a case of the previous one
  init_deep    struct S{S1} chain N deep, global with a nested initializer
  agg_init     the same object built by AGG_INIT_* records in a function
  flat         N flat statements r += 1;
  loops        N nested while loops
  switch       one switch with N cases
  ternary      a ? 1 : (a ? 2 : (...)) N deep
  land         a && (a && (...)) N deep
  funcs        N small functions, each in its own F_REGION frame
  cleanup_call N active cleanups in one block, each with a call (EH on)
  cleanup_min  N active cleanups in one block, each with an empty action
               (the pair of records is about 5 bytes; counted depth 1)
  gland        a unit with no function body: COPIES globals `int gK = b && (b &&
               (...))`, N deep, dynamic initializers (cir.global ctor regions)
  gtern        the same with a ?: nest
  cxx_gotos    SEC-D3-2: a block with N destructor locals and COPIES gotos out
  switch_first SEC-D3-5 (run 16): f = N nested do-loops with one switch innermost,
               g = 300 do-loops with COPIES switches
  do_switch    SEC-D3-5: N nested do-loops with COPIES switches innermost
  gblocks      SEC-D3-1 (a): COPIES static initializers, each N nested BLOCKs with
               one store innermost; gternt: (b) `c ? (c ? (...) : 0) : 0`, the
               nest in the TRUE arm, COPIES globals (no function in either)

C++ kinds (ECIL v1, header08_cxx; T has a constructor and a destructor that
count and check the order, so main verifies the result at run time):
  cxx_locals       N locals with destructors in one block (N nested cleanup
                   scopes; measured as `cleanup_chain` by depth-curves.py)
  cxx_temps        N temporaries with destructors in one full expression
  cxx_blocks       N nested blocks, each with a local with a destructor
  cxx_meminit      a constructor with N MEMINIT groups (a class of N fields)
  cxx_cond_chain   N nested ?: arms, each with a temporary (one flag-guarded
                   scope, N flags)
  cxx_cond_seq     N sequential ?: operands, each with a temporary
  cxx_array        T a[N] constructed and destroyed with array loops
  cxx_array_nest   N ARRAY_CTOR bodies nested in each other
  cxx_funcs        a TU of N functions: classes with destructors, template-like
                   linkonce_odr instances, guarded local statics and globals
                   with dynamic initialization
"""
import os, sys

HERE = os.path.dirname(os.path.abspath(__file__))
HEADER = os.path.join(HERE, "..", "test", "cirgen", "Inputs", "header.txt")
HEADER_CXX = os.path.join(HERE, "..", "test", "cirgen", "Inputs",
                          "header08_cxx.txt")
HEADER_EH = os.path.join(HERE, "..", "test", "cirgen", "Inputs",
                         "header12_cxx_eh.txt")


def cxx_unit(body, extra_decls=(), n_classes=1, funcs=None, globals_=()):
    """A C++ unit: class T (ids count constructions, the destructor checks
    reverse order), f() = body, main() runs f and checks g_c == 0 and g_bad
    == 0.  body: ECIL lines of f's body (ending in a return)."""
    out = ["frame DECLS"]
    strs = ["T", "g_c", "g_bad", "_ZN1TC2Ev", "_ZN1TC1Ev", "_ZN1TD2Ev",
            "_ZN1TD1Ev", "this", "f", "main"]
    for i, t in enumerate(strs):
        out.append('  STR %d "%s"' % (10 + i, t))
    out += ["  TY_RECORD_DECL 41 0 10", "  TY_RECORD_BODY 41 4 4 4 12 1",
            "  REC_FIELD 1 0 nil nil nil 0", "  TY_PTR 42 41",
            "  TY_FUNC 46 11 0 [42]", "  TY_FUNC 49 1 0 []",
            "  DECL_VAR 301 1 0 1 4 11", "  DECL_VAR 302 1 0 1 4 12",
            "  DECL_FUNC 110 46 0 1 13", "  DECL_FUNC 111 46 0 0 14",
            "  STRUCTOR 111 110 0", "  DECL_FUNC 112 46 0 1 15",
            "  DECL_FUNC 113 46 0 0 16", "  STRUCTOR 113 112 1",
            "  DECL_FUNC 30 49 0 1 18", "  DECL_FUNC 31 49 0 9 19"]
    out += ["  " + x for x in extra_decls]
    out += ["frame REGION"]
    # T::T(): ++g_c; this->id = g_c
    out += ["  FUNC_BEGIN 110 0", "  PARAM 1 42 42 17 1", "  GREF 301",
            "  DUP", "  LOAD 0", "  CONST_INT 1 1", "  ADD 1", "  STORE 0 0",
            "  LREF 1", "  LOAD 0", "  DEREF", "  FIELD 41 0", "  GREF 301",
            "  LOAD 0", "  STORE 0 0", "  FUNC_END 1"]
    # T::~T(): if (id != g_c) g_bad = 1; --g_c
    out += ["  FUNC_BEGIN 112 0", "  PARAM 1 42 42 17 1", "  LREF 1",
            "  LOAD 0", "  DEREF", "  FIELD 41 0", "  LOAD 0", "  GREF 301",
            "  LOAD 0", "  CMP 5", "  IF_BEGIN 0", "  GREF 302",
            "  CONST_INT 1 1", "  STORE 0 0", "  IF_END", "  GREF 301",
            "  DUP", "  LOAD 0", "  CONST_INT 1 1", "  SUB 1", "  STORE 0 0",
            "  FUNC_END 1"]
    out += ["  FUNC_BEGIN 30 0"] + ["  " + x for x in body] + ["  FUNC_END 0"]
    if funcs:
        out += funcs
    out += ["  FUNC_BEGIN 31 0", "  CALL 30 49 0 0", "  DROP",
            "  GREF 301", "  LOAD 0", "  GREF 302", "  LOAD 0", "  BIT_OR 0",
            "  RETURN_STMT true", "  FUNC_END 0"]
    if globals_:
        out += ["frame GLOBALS"] + ["  " + x for x in globals_]
    out += ["frame END", "  END auto 0"]
    return out


def t_ctor(local):
    return ["LREF %d" % local, "ADDR", "CALL 111 46 1 0"]


def t_clean(local):
    return ["CLEANUP_BEGIN 3 nil 0", "LREF %d" % local, "ADDR",
            "CALL 113 46 1 0", "CLEANUP_BODY"]


def body_func(lines, locals_=("LOCAL 2 1 nil 4 0",)):
    out = ["frame DECLS", '  STR 10 "f"', '  STR 11 "main"',
           "  TY_FUNC 20 1 0 [1]", "  TY_FUNC 21 1 0 []",
           "  DECL_FUNC 30 20 0 1 10", "  DECL_FUNC 31 21 0 9 11",
           "frame REGION", "  FUNC_BEGIN 30 0", "  PARAM 1 1 1 nil 0"]
    out += ["  " + x for x in locals_]
    out += ["  LREF 2", "  CONST_INT 1 0", "  STORE 0 0"]
    out += ["  " + x for x in lines]
    out += ["  LREF 2", "  LOAD 0", "  RETURN_STMT true", "  FUNC_END 0",
            "  FUNC_BEGIN 31 0", "  CONST_INT 1 0", "  RETURN_STMT true",
            "  FUNC_END 0", "frame END", "  END auto 0"]
    return out


def gen(kind, n):
    ln = []
    if kind == "chain_left":
        out = body_func(["LREF 2", "LREF 1", "LOAD 0"] +
                        ["CONST_INT 1 1", "ADD 0"] * n + ["STORE 0 0"])
    elif kind == "chain_right":
        out = body_func(["LREF 2", "LREF 1", "LOAD 0"] +
                        ["CONST_INT 1 1"] * n + ["ADD 0"] * n + ["STORE 0 0"])
    elif kind == "elseif":
        ln = []
        for i in range(n):
            ln += ["LREF 1", "LOAD 0", "CONST_INT 1 %d" % i, "CMP 4",
                   "IF_BEGIN 1", "LREF 2", "CONST_INT 1 %d" % i, "STORE 0 0",
                   "IF_ELSE"]
        ln += ["LREF 2", "CONST_INT 1 -1", "STORE 0 0"]
        ln += ["IF_END"] * n
        out = body_func(ln)
    elif kind == "nested_blocks":
        ln = []
        for i in range(n):
            ln += ["BLOCK_BEGIN", "LOCAL %d 1 nil 4 0" % (10 + i),
                   "LREF %d" % (10 + i), "CONST_INT 1 %d" % i, "STORE 0 0"]
        ln += ["LREF 2", "LREF %d" % (10 + n - 1), "LOAD 0", "STORE 0 0"]
        ln += ["BLOCK_END"] * n
        out = body_func(ln)
    elif kind == "if_nest":
        # an IF directly in an IF (no else, no blocks): N brackets
        ln = []
        for i in range(n):
            ln += ["LREF 1", "LOAD 0", "CONST_INT 1 %d" % i, "CMP 4",
                   "IF_BEGIN 0"]
        ln += ["LREF 2", "CONST_INT 1 1", "STORE 0 0"]
        ln += ["IF_END"] * n
        out = body_func(ln)
    elif kind == "do_nest":
        ln = ["DO_BEGIN"] * n
        for i in range(n):
            ln += ["DO_COND", "CONST_INT 1 0", "TO_BOOL", "DO_END"]
        out = body_func(ln)
    elif kind == "do_switch":
        # SEC-D3-5 PoCs: N nested do-loops, COPIES switches innermost (f: 4095
        # and 1; g: 300 and 18000).  The first listed switch is the innermost.
        ln = ["DO_BEGIN"] * n
        for i in range(COPIES):
            ln += ["LREF 1", "LOAD 0", "SWITCH_BEGIN", "CASE_VALUE 0",
                   "LREF 2", "CONST_INT 1 1", "STORE 0 0", "BREAK_STMT",
                   "SWITCH_END"]
        for i in range(n):
            ln += ["DO_COND"] + (["LREF 1", "LOAD 0"] if NONCONST
                                 else ["CONST_INT 1 0"]) + ["TO_BOOL", "DO_END"]
        out = body_func(ln)
    elif kind == "switch_first":
        # SEC-D3-5 (the auditor's run 16): f has N nested do-loops with one
        # switch innermost, g has 300 nested do-loops with COPIES switches in
        # them.  The first listed switch of the module is f's, at depth N: the
        # CIRSimplify driver climbs from there over every switch of g (129 s of
        # CIR passes at -O2 for 4095, 300, 18000).
        sw = ["LREF 1", "LOAD 0", "SWITCH_BEGIN", "CASE_VALUE 0", "BREAK_STMT",
              "SWITCH_END"]
        close = ["DO_COND", "CONST_INT 1 0", "TO_BOOL", "DO_END"]
        out = ["frame DECLS", '  STR 10 "f"', '  STR 11 "g"',
               "  TY_FUNC 20 1 0 [1]", "  DECL_FUNC 30 20 0 1 10",
               "  DECL_FUNC 31 20 0 1 11", "frame REGION"]
        for gid, depth, count in ((30, n, 1), (31, 300, COPIES)):
            b = ["FUNC_BEGIN %d 0" % gid, "PARAM 1 1 1 nil 0"]
            b += ["DO_BEGIN"] * depth + sw * count + close * depth
            b += ["LREF 1", "LOAD 0", "RETURN_STMT true", "FUNC_END 0"]
            out += ["  " + x for x in b]
        out += ["frame END", "  END auto 0"]
    elif kind == "for_nest":
        ln = ["FOR_BEGIN", "FOR_COND false", "FOR_STEP false",
              "FOR_BODY"] * n
        ln += ["BREAK_STMT"] + ["FOR_END"] * n
        out = body_func(ln)
    elif kind == "switch_nest":
        # a switch in a case of a switch
        ln = []
        for i in range(n):
            ln += ["LREF 1", "LOAD 0", "SWITCH_BEGIN", "CASE_VALUE 0"]
        ln += ["LREF 2", "CONST_INT 1 1", "STORE 0 0", "BREAK_STMT"]
        ln += ["SWITCH_END"] * n
        out = body_func(ln)
    elif kind == "bottom_op":
        # N empty blocks with one statement only at the innermost level and
        # nothing before the nest: the first listed op of the CIR passes is
        # the innermost one (cubic in CIRCanonicalize before M6.1d's D1 and
        # for the nests D1 cannot erase).  No leading statement, no main.
        out = ["frame DECLS", '  STR 10 "f"', "  TY_FUNC 20 1 0 []",
               "  DECL_FUNC 30 20 0 1 10", "frame REGION", "  FUNC_BEGIN 30 0",
               "  LOCAL 2 1 nil 4 0"]
        out += ["  BLOCK_BEGIN"] * n
        out += ["  LREF 2", "  CONST_INT 1 1", "  STORE 0 0"]
        out += ["  BLOCK_END"] * n
        out += ["  LREF 2", "  LOAD 0", "  RETURN_STMT true", "  FUNC_END 0",
                "frame END", "  END auto 0"]
    elif kind == "mixed":
        # round-robin of block, if, while, do, for and switch (in a case),
        # N brackets in all; the C kinds (try, ternary and cleanup need the
        # C++ header and are measured by their own kinds)
        opens, closes, ln = [], [], []
        for i in range(n):
            k = i % 6
            if k == 0:
                opens.append(["BLOCK_BEGIN"]); closes.append(["BLOCK_END"])
            elif k == 1:
                opens.append(["LREF 1", "LOAD 0", "CONST_INT 1 %d" % i,
                              "CMP 4", "IF_BEGIN 0"])
                closes.append(["IF_END"])
            elif k == 2:
                opens.append(["WHILE_BEGIN", "LREF 1", "LOAD 0",
                              "CONST_INT 1 0", "CMP 2", "WHILE_BODY"])
                closes.append(["WHILE_END"])
            elif k == 3:
                opens.append(["DO_BEGIN"])
                closes.append(["DO_COND", "CONST_INT 1 0", "TO_BOOL", "DO_END"])
            elif k == 4:
                opens.append(["FOR_BEGIN", "FOR_COND false", "FOR_STEP false",
                              "FOR_BODY"])
                closes.append(["FOR_END"])
            else:
                opens.append(["LREF 1", "LOAD 0", "SWITCH_BEGIN",
                              "CASE_VALUE 0"])
                closes.append(["SWITCH_END"])
        for o in opens: ln += o
        ln += ["LREF 2", "CONST_INT 1 1", "STORE 0 0"]
        for c in reversed(closes): ln += c
        out = body_func(ln)
    elif kind in ("tries", "mixed7"):
        # tries: N nested try blocks (C++ EH header).  mixed7: N brackets,
        # round-robin of block, if, while, switch, try, with a ternary
        # statement and an (empty) cleanup scope after every one of them: the
        # seven kinds of the plan's mixed nest.
        opens, closes = [], []
        for i in range(n):
            k = 4 if kind == "tries" else i % 5
            if k == 0:
                opens.append(["BLOCK_BEGIN"]); closes.append(["BLOCK_END"])
            elif k == 1:
                opens.append(["CONST_INT 1 1", "IF_BEGIN 0"])
                closes.append(["IF_END"])
            elif k == 2:
                opens.append(["WHILE_BEGIN", "CONST_INT 1 0", "CMP 2" if False
                              else "TO_BOOL", "WHILE_BODY"])
                closes.append(["WHILE_END"])
            elif k == 3:
                opens.append(["CONST_INT 1 0", "SWITCH_BEGIN", "CASE_VALUE 0"])
                closes.append(["SWITCH_END"])
            else:
                opens.append(["TRY_BEGIN 0"])
                closes.append(["CATCH_BEGIN nil", "BLOCK_BEGIN", "BLOCK_END",
                               "TRY_END"])
            if kind == "mixed7":
                if i % 2 == 0:
                    opens[-1] += ["CONST_INT 1 0", "TO_BOOL", "TERN_BEGIN 1",
                                  "CONST_INT 1 1", "TERN_ELSE",
                                  "CONST_INT 1 2", "TERN_END", "DROP"]
                else:
                    opens[-1] += ["CLEANUP_BEGIN 3 nil 0", "CLEANUP_BODY"]
        ln = ["FUNC_BEGIN 30 0", "LOCAL 2 1 nil 4 0"]
        for o in opens: ln += o
        ln += ["LREF 2", "CONST_INT 1 1", "STORE 0 0"]
        for c in reversed(closes): ln += c
        ln += ["LREF 2", "LOAD 0", "RETURN_STMT true", "FUNC_END 0"]
        out = ["frame DECLS", '  STR 10 "f"', "  TY_FUNC 20 1 0 []",
               "  DECL_FUNC 30 20 0 1 10", "frame REGION"]
        out += ["  " + x for x in ln] + ["frame END", "  END auto 0"]
    elif kind in ("type_nest", "type_nest_global", "type_nest_local"):
        # N record types, each holding the previous one (struct S1 { S0 a; }
        # ...), a variable of the outermost type with a zero initializer (a
        # global, a local, or both), and a store through the whole member
        # chain.  The nesting is in the TYPE, not in the initializer.
        base = 100
        out = ["frame DECLS", '  STR 10 "g"', '  STR 11 "f"',
               "  TY_FUNC 20 1 0 []"]
        for i in range(n + 1):
            out.append("  TY_RECORD_DECL %d 0 nil" % (base + i))
        for i in range(n, -1, -1):
            inner = base + i + 1 if i < n else 1
            out.append("  TY_RECORD_BODY %d 4 4 4 0 1" % (base + i))
            out.append("  REC_FIELD %d 0 nil nil nil 0" % inner)
        want_global = kind != "type_nest_local"
        want_local = kind != "type_nest_global"
        if want_global:
            out += ["  DECL_VAR 30 %d 0 1 4 10" % base,
                    "  C_AGG_BEGIN %d" % base, "  C_AGG_END", "  VAR_INIT 30"]
        out += ["  DECL_FUNC 31 20 0 1 11", "frame REGION", "  FUNC_BEGIN 31 0"]
        if want_local:
            out.append("  LOCAL 1 %d nil 4 0" % base)
        for tgt in (["GREF 30"] if want_global else []) + \
                   (["LREF 1"] if want_local else []):
            out.append("  " + tgt)
            out += ["  FIELD %d 0" % (base + i) for i in range(n + 1)]
            out += ["  CONST_INT 1 1", "  STORE 0 0"]
        out += ["  CONST_INT 1 0", "  RETURN_STMT true", "  FUNC_END 0",
                "frame END", "  END auto 0"]
    elif kind == "throws":
        # N THROWs, each in the initializer of the one before (THROW_BEGIN
        # .. THROW_END pairs nest like brackets); needs header12_cxx_eh.
        out = ["frame DECLS", '  STR 10 "f"', '  STR 122 "_ZTIi"',
               "  TY_FUNC 20 1 0 []", "  DECL_FUNC 30 20 0 1 10",
               "  DECL_ABI_DATA 123 2 1 0 0 122",
               "  TYPEINFO_DEF 123 0 0 nil nil", "frame REGION",
               "  FUNC_BEGIN 30 0", "  LOCAL 2 1 nil 4 0", "  FULLEXPR_BEGIN"]
        out += ["  THROW_BEGIN 1"] * n
        out += ["  CONST_INT 1 5", "  STORE 2 0", "  THROW_END 123 nil"] * n
        out += ["  FULLEXPR_END", "  CONST_INT 1 0", "  RETURN_STMT true",
                "  FUNC_END 0", "frame END", "  END auto 0"]
    elif kind == "x_throw_seq":
        # N THROW statements in a row in one block (the TS measurement of M6.2:
        # each throw leaves the rest of the block unreachable, so the counted
        # depth stays 1); needs header12_cxx_eh.
        out = ["frame DECLS", '  STR 10 "f"', '  STR 122 "_ZTIi"',
               "  TY_FUNC 20 1 0 []", "  DECL_FUNC 30 20 0 1 10",
               "  DECL_ABI_DATA 123 2 1 0 0 122",
               "  TYPEINFO_DEF 123 0 0 nil nil", "frame REGION",
               "  FUNC_BEGIN 30 0"]
        out += ["  FULLEXPR_BEGIN", "  THROW_BEGIN 1", "  CONST_INT 1 5",
                "  STORE 2 0", "  THROW_END 123 nil",
                "  FULLEXPR_END"] * n
        out += ["  CONST_INT 1 0", "  RETURN_STMT true", "  FUNC_END 0",
                "frame END", "  END auto 0"]
    elif kind == "cleanup_call":
        # SEC-D3-3 (the auditor's call form): N active cleanups in one block,
        # each `CLEANUP_BEGIN 3 nil 0; CALL h; CLEANUP_BODY` (about 10 bytes
        # per level), exceptions on.  Counted depth N.
        out = body_func(["CLEANUP_BEGIN 3 nil 0", "CALL 32 21 0 0", "DROP",
                         "CLEANUP_BODY"] * n)
        k = out.index("  DECL_FUNC 31 21 0 9 11")
        out.insert(k + 1, '  STR 12 "h"')
        out.insert(k + 2, "  DECL_FUNC 32 21 0 0 12")
    elif kind == "cleanup_min":
        # N active cleanups in one block, each with an empty action: the
        # stream form is two records (about 5 bytes) per cleanup, and the
        # emitter nests one cleanup scope in the previous one's region (the
        # validator's bracket depth stays 1: K1 closes the pair at
        # CLEANUP_BODY).  Audit candidate C2.
        out = body_func(["CLEANUP_BEGIN 3 nil 0", "CLEANUP_BODY"] * n)
    elif kind == "gblocks":
        # SEC-D3-1 shape (a): DECLS and GLOBALS only; COPIES STATIC_INITs, each
        # with N nested BLOCKs and one store innermost (counted depth N + 1).
        out = ["frame DECLS", '  STR 10 "b"', "  DECL_VAR 301 1 0 1 4 10",
               "  C_INT 1 1", "  VAR_INIT 301"]
        for c in range(COPIES):
            out += ['  STR %d "g%d"' % (11 + c, c),
                    "  DECL_VAR %d 1 0 1 4 %d" % (302 + c, 11 + c)]
        out += ["frame GLOBALS"]
        for c in range(COPIES):
            out += ["  STATIC_INIT_BEGIN %d 0" % (302 + c)]
            out += ["  BLOCK_BEGIN"] * n
            out += ["  GREF %d" % (302 + c), "  CONST_INT 1 7", "  STORE 2 0"]
            out += ["  BLOCK_END"] * n
            out += ["  STATIC_INIT_END"]
        out += ["frame END", "  END auto 0"]
    elif kind == "gternt":
        # SEC-D3-1 shape (b): `int gK = c ? (c ? (... 7 ...) : 0) : 0;` with
        # the ?: nest in the TRUE arm, no function (COPIES globals).
        e = []
        for i in range(n):
            e += ["GREF 301", "LOAD 0", "TO_BOOL", "TERN_BEGIN 1"]
        e += ["CONST_INT 1 7"]
        e += ["TERN_ELSE", "CONST_INT 1 0", "TERN_END"] * n
        # c is `extern bool c;` (the front end's form: TY_BOOL, no initializer,
        # TO_BOOL of a bool); a defined int c does not show the cost.
        out = ["frame DECLS", '  STR 10 "c"', "  TY_BOOL 60 1 1",
               "  DECL_VAR 301 60 0 0 0 10"]
        for c in range(COPIES):
            out += ['  STR %d "g%d"' % (11 + c, c),
                    "  DECL_VAR %d 1 0 1 0 %d" % (302 + c, 11 + c)]
        out += ["frame GLOBALS"]
        for c in range(COPIES):
            out += ["  STATIC_INIT_BEGIN %d 0" % (302 + c),
                    "  GREF %d" % (302 + c)]
            out += ["  " + x for x in e]
            out += ["  STORE 0 0", "  STATIC_INIT_END"]
        out += ["frame END", "  END auto 0"]
    elif kind in ("gland", "gtern"):
        # M6.1d R1 finding 1: the nest is in the dynamic initializer of a
        # namespace-scope variable (a cir.global ctor region), and the unit
        # has no function body.  int g0 = b && (b && (...)); / ?: nest.
        e = []
        for i in range(n):
            if kind == "gland":
                e += ["GREF 301", "LOAD 0", "TO_BOOL", "LAND_BEGIN"]
            else:
                e += ["GREF 301", "LOAD 0", "CONST_INT 1 %d" % i, "CMP 4",
                      "TERN_BEGIN 1", "CONST_INT 1 %d" % i, "TERN_ELSE"]
        if kind == "gland":
            e += ["CONST_INT 1 1", "TO_BOOL"] + ["LAND_END"] * n + ["CAST 4 1"]
        else:
            e += ["CONST_INT 1 -1"] + ["TERN_END"] * n
        out = ["frame DECLS", '  STR 10 "b"', "  DECL_VAR 301 1 0 1 4 10",
               "  C_INT 1 1", "  VAR_INIT 301"]
        for c in range(COPIES):
            out += ['  STR %d "g%d"' % (11 + c, c),
                    "  DECL_VAR %d 1 0 1 4 %d" % (302 + c, 11 + c)]
        out += ["frame GLOBALS"]
        for c in range(COPIES):
            out += ["  STATIC_INIT_BEGIN %d 0" % (302 + c),
                    "  GREF %d" % (302 + c)]
            out += ["  " + x for x in e]
            out += ["  STORE 2 0", "  STATIC_INIT_END"]
        out += ["frame END", "  END auto 0"]
    elif kind == "flat":
        ln = ["LREF 2", "DUP", "LOAD 0", "CONST_INT 1 1", "ADD 1",
              "STORE 0 0"] * n
        out = body_func(ln)
    elif kind == "loops":
        ln = []
        for i in range(n):
            ln += ["WHILE_BEGIN", "LREF 1", "LOAD 0", "CONST_INT 1 0", "CMP 2",
                   "WHILE_BODY"]
        ln += ["LREF 2", "CONST_INT 1 1", "STORE 0 0"]
        ln += ["BREAK_STMT"]
        ln += ["WHILE_END"] * n
        out = body_func(ln)
    elif kind == "switch":
        ln = ["LREF 1", "LOAD 0", "SWITCH_BEGIN"]
        for i in range(n):
            ln += ["CASE_VALUE %d" % i, "LREF 2", "CONST_INT 1 %d" % i,
                   "STORE 0 0", "BREAK_STMT"]
        ln += ["SWITCH_END"]
        out = body_func(ln)
    elif kind == "ternary":
        e = []
        for i in range(n):
            e += ["LREF 1", "LOAD 0", "CONST_INT 1 %d" % i, "CMP 4",
                  "TERN_BEGIN 1", "CONST_INT 1 %d" % i, "TERN_ELSE"]
        e += ["CONST_INT 1 -1"] + ["TERN_END"] * n
        out = body_func(["LREF 2"] + e + ["STORE 0 0"])
    elif kind == "land":
        e = []
        for i in range(n):
            e += ["LREF 1", "LOAD 0", "TO_BOOL", "LAND_BEGIN"]
        e += ["CONST_INT 1 1", "TO_BOOL"] + ["LAND_END"] * n
        out = body_func(["LREF 2"] + e + ["CAST 4 1", "STORE 0 0"])
    elif kind == "funcs":
        out = ["frame DECLS", "  TY_FUNC 20 1 0 [1]"]
        for i in range(n):
            g = 100 + i
            out += ["frame REGION", '  STR %d "f%d"' % (1000 + i, i),
                    "  DECL_FUNC %d 20 0 1 %d" % (g, 1000 + i),
                    "  FUNC_BEGIN %d 0" % g, "  PARAM 1 1 1 nil 0",
                    "  LREF 1", "  LOAD 0", "  CONST_INT 1 %d" % i, "  ADD 1",
                    "  RETURN_STMT true", "  FUNC_END 0"]
        out += ["frame END", "  END auto 0"]
    elif kind in ("init_deep", "agg_init"):
        out = ["frame DECLS", '  STR 10 "g"', '  STR 11 "main"',
               '  STR 12 "f"', "  TY_FUNC 21 1 0 []"]
        # record R_i { R_{i+1} m; } ... the innermost holds an int
        base = 100
        for i in range(n + 1):
            out.append("  TY_RECORD_DECL %d 0 nil" % (base + i))
        out.append("  TY_ARRAY %d 1 1 0" % (base + n + 1))
        for i in range(n, -1, -1):
            inner = base + i + 1 if i < n else 1
            out.append("  TY_RECORD_BODY %d 4 4 4 0 1" % (base + i))
            out.append("  REC_FIELD %d 0 nil nil nil 0" % inner)
        if kind == "init_deep":
            out.append("  DECL_VAR 30 %d 0 1 4 10" % base)
            for i in range(n + 1):
                out += ["  C_AGG_BEGIN %d" % (base + i), "  C_SEL 0"]
            out.append("  C_INT 1 7")
            out += ["  C_AGG_END"] * (n + 1)
            out.append("  VAR_INIT 30")
            out.append("  DECL_FUNC 31 21 0 9 11")
            out += ["frame REGION", "  FUNC_BEGIN 31 0", "  CONST_INT 1 0",
                    "  RETURN_STMT true", "  FUNC_END 0"]
        else:
            out.append("  DECL_FUNC 31 21 0 9 11")
            out += ["frame REGION", "  FUNC_BEGIN 31 0",
                    "  LOCAL 1 %d nil 4 0" % base, "  LREF 1",
                    "  AGG_INIT_BEGIN %d 1" % base]
            for i in range(n):
                out += ["  AGG_SEL 0", "  AGG_INIT_BEGIN %d 1" % (base + i + 1)]
            out += ["  AGG_SEL 0", "  CONST_INT 1 7", "  STORE 0 0"]
            out += ["  AGG_INIT_END"] * (n + 1)
            out += ["  CONST_INT 1 0", "  RETURN_STMT true", "  FUNC_END 0"]
        out += ["frame END", "  END auto 0"]
    elif kind.startswith("cxx_"):
        out = gen_cxx(kind, n)
    else:
        sys.exit("unknown kind " + kind)
    return out


def gen_cxx(kind, n):
    ret0 = ["CONST_INT 1 0", "RETURN_STMT true"]
    if kind == "cxx_locals":
        ln = []
        for i in range(n):
            ln += ["LOCAL %d 41 nil 4 0" % (1 + i)] + t_ctor(1 + i) + \
                  t_clean(1 + i)
        return cxx_unit(ln + ret0)
    if kind == "cxx_gotos":
        # SEC-D3-2: one block with N destructor locals (N cleanup scopes) and
        # COPIES gotos to a label after it (each leaves all N scopes).
        label = n + 1
        ln = ["BLOCK_BEGIN"]
        for i in range(n):
            ln += ["LOCAL %d 41 nil 4 0" % (1 + i)] + t_ctor(1 + i) + \
                  t_clean(1 + i)
        for e in range(COPIES):
            ln += ["CONST_INT 1 1", "TO_BOOL", "IF_BEGIN false", "BLOCK_BEGIN",
                   "GOTO_STMT %d 0" % label, "BLOCK_END", "IF_END"]
        ln += ["BLOCK_END", "LABEL %d nil" % label]
        return cxx_unit(ln + ret0)
    if kind == "cxx_temps":
        ln = ["FULLEXPR_BEGIN"]
        for i in range(n):
            ln += ["LOCAL %d 41 nil 4 2" % (1 + i)] + t_ctor(1 + i) + \
                  t_clean(1 + i)
        return cxx_unit(ln + ["FULLEXPR_END"] + ret0)
    if kind == "cxx_blocks":
        ln = []
        for i in range(n):
            ln += ["BLOCK_BEGIN", "LOCAL %d 41 nil 4 0" % (1 + i)] + \
                  t_ctor(1 + i) + t_clean(1 + i)
        ln += ["BLOCK_END"] * n
        return cxx_unit(ln + ret0)
    if kind == "cxx_meminit":
        decl = ["TY_RECORD_DECL 60 0 nil", "TY_RECORD_BODY 60 %d %d 4 0 %d" %
                (4 * n, 4 * n, n)] + ["REC_FIELD 1 %d nil nil nil 0" % (4 * i)
                                      for i in range(n)]
        decl += ["TY_PTR 61 60", "TY_FUNC 62 11 0 [61]"]
        decl += ["STR 21 \"_ZN1RC2Ev\"", "STR 22 \"_ZN1RC1Ev\"",
                 "DECL_FUNC 120 62 0 1 21", "DECL_FUNC 121 62 0 0 22",
                 "STRUCTOR 121 120 0"]
        ctor = ["FUNC_BEGIN 120 0", "PARAM 1 61 61 17 1"]
        for i in range(n):
            ctor += ["MEMINIT_BEGIN 2 %d 0" % i, "LREF 1", "LOAD 0", "DEREF",
                     "FIELD 60 %d" % i, "CONST_INT 1 %d" % i, "STORE 2 0",
                     "MEMINIT_END"]
        ctor += ["FUNC_END 1"]
        body = ["LOCAL 1 60 nil 4 0", "LREF 1", "ADDR", "CALL 121 62 1 0",
                "LREF 1", "FIELD 60 %d" % (n - 1), "LOAD 0",
                "CONST_INT 1 %d" % (n - 1), "CMP 5", "IF_BEGIN 0",
                "GREF 302", "CONST_INT 1 1", "STORE 0 0", "IF_END"] + ret0
        return cxx_unit(body, decl, funcs=["  " + x for x in ctor])
    if kind == "cxx_cond_chain":
        e = []
        for i in range(n):
            e += ["GREF 303", "LOAD 0", "TO_BOOL", "TERN_BEGIN 1",
                  "LOCAL %d 41 nil 4 2" % (1 + i)] + t_ctor(1 + i) + \
                 t_clean(1 + i) + ["LREF %d" % (1 + i), "FIELD 41 0",
                                   "LOAD 0", "TERN_ELSE"]
        e += ["CONST_INT 1 0"]
        for i in range(n):
            e += ["TERN_END"]
        ln = ["FULLEXPR_BEGIN"] + e + ["DROP", "FULLEXPR_END"] + ret0
        return cxx_unit(ln, ["STR 20 \"g_cond\"", "DECL_VAR 303 1 0 1 4 20", "C_INT 1 1", "VAR_INIT 303"],
                        globals_=[])
    if kind == "cxx_cond_seq":
        ln = ["FULLEXPR_BEGIN", "CONST_INT 1 0"]
        for i in range(n):
            ln += ["GREF 303", "LOAD 0", "TO_BOOL", "TERN_BEGIN 1",
                   "LOCAL %d 41 nil 4 2" % (1 + i)] + t_ctor(1 + i) + \
                  t_clean(1 + i) + ["LREF %d" % (1 + i), "FIELD 41 0",
                                    "LOAD 0", "TERN_ELSE", "CONST_INT 1 0",
                                    "TERN_END", "ADD 1"]
        ln += ["DROP", "FULLEXPR_END"] + ret0
        return cxx_unit(ln, ["STR 20 \"g_cond\"", "DECL_VAR 303 1 0 1 4 20", "C_INT 1 1", "VAR_INIT 303"])
    if kind == "cxx_array":
        decl = ["TY_ARRAY 60 41 %d 0" % n]
        ln = ["LOCAL 1 60 nil 4 0", "LREF 1", "ARRAY_CTOR_BEGIN 41 1",
              "CALL 111 46 1 0", "ARRAY_CTOR_END", "CLEANUP_BEGIN 3 nil 0",
              "LREF 1", "ARRAY_DTOR_BEGIN 41 1", "CALL 113 46 1 0",
              "ARRAY_DTOR_END", "CLEANUP_BODY"] + ret0
        return cxx_unit(ln, decl)
    if kind == "cxx_array_nest":
        decl = ["TY_ARRAY 60 41 2 0"]
        ln = ["LOCAL 1 60 nil 4 0", "LREF 1", "ADDR", "CAST 12 42",
              "CONST_INT 2 2"]
        # each body gets the element pointer; nest with a count of 1
        ln += ["ARRAY_CTOR_BEGIN 41 0"]
        for i in range(n):
            ln += ["CONST_INT 2 1", "ARRAY_CTOR_BEGIN 41 0"]
        ln += ["CALL 111 46 1 0"] + ["ARRAY_CTOR_END"] * (n + 1)
        ln += ["CLEANUP_BEGIN 3 nil 0", "LREF 1", "ARRAY_DTOR_BEGIN 41 1",
               "CALL 113 46 1 0", "ARRAY_DTOR_END", "CLEANUP_BODY"] + ret0
        # the nested loops construct element 0 of the pair n+1 times; the
        # second element is built by a plain call, so the counts balance
        return cxx_unit(ln, decl)
    if kind == "cxx_funcs":
        return gen_cxx_funcs(n)
    sys.exit("unknown kind " + kind)


def gen_cxx_funcs(n):
    """N functions over a few classes: locals with destructors, guarded
    function-local statics, linkonce_odr 'instances', plus globals with
    dynamic initialization (about one in ten functions)."""
    funcs = []
    decls = []
    sid = [30]
    gid = [1000]

    def new_sid(text):
        decls.append('STR %d "%s"' % (sid[0], text))
        sid[0] += 1
        return sid[0] - 1

    def new_gid():
        gid[0] += 1
        return gid[0] - 1

    for i in range(n):
        g = new_gid()
        inst = i % 3 == 0          # a linkonce_odr instance with comdat
        decls.append("DECL_FUNC %d 49 %d %d %d" %
                     (g, 3 if inst else 0, 65 if inst else 1,
                      new_sid("fn%d" % i)))
        sv = new_gid()
        decls.append("DECL_VAR %d 1 1 273 4 %d" %
                     (sv, new_sid("_ZZ2fn%dvE1s" % i)))
        funcs += ["  FUNC_BEGIN %d 0" % g, "  LOCAL 1 41 nil 4 0"]
        funcs += ["  " + x for x in t_ctor(1) + t_clean(1)]
        funcs += ["  STATIC_INIT_BEGIN %d 0" % sv, "  GREF %d" % sv,
                  "  LREF 1", "  FIELD 41 0", "  LOAD 0", "  STORE 2 0",
                  "  STATIC_INIT_END",
                  "  GREF %d" % sv, "  LOAD 0", "  RETURN_STMT true",
                  "  FUNC_END 0"]
    globals_ = []
    for i in range(0, n, 10):
        gv = new_gid()
        decls.append("DECL_VAR %d 1 0 1 4 %d" % (gv, new_sid("gv%d" % i)))
        globals_ += ["STATIC_INIT_BEGIN %d 0" % gv, "GREF %d" % gv,
                     "CONST_INT 1 %d" % i, "STORE 2 0", "STATIC_INIT_END"]
    body = ["CONST_INT 1 0", "RETURN_STMT true"]
    return cxx_unit(body, decls, funcs=funcs, globals_=globals_)


NONCONST = False  # do_switch: the loop conditions load the parameter (argv[4])
COPIES = 1      # gland, gtern: the number of globals (argv[3])


def main():
    global COPIES, NONCONST
    kind, n = sys.argv[1], int(sys.argv[2])
    NONCONST = len(sys.argv) > 4
    if len(sys.argv) > 3:
        COPIES = int(sys.argv[3])
    sys.stdout.write(open(HEADER_EH if kind in ("throws", "tries", "mixed7", "cleanup_call", "x_throw_seq") else
                          HEADER_CXX if kind.startswith("cxx_") or kind in ("gland", "gtern", "gblocks", "gternt", "cleanup_min", "cxx_gotos")
                          else HEADER).read())
    sys.stdout.write("\n".join(gen(kind, n)) + "\n")


main()
