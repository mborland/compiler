#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
"""The library's lowering of cir.array.ctor/dtor (lib/driver/array_lower.cpp)
against upstream's (LoweringPrepare), M6.1d.

usage: array_lower_drift_tests.py TESTDIR ECIL_ASM EDG_CIR WORKDIR

Every stream of the cirgen tests (a `bad-` test is skipped) is compiled with
the library's lowering (the default) and with EDG_CIR_TEST_NO_ARRAY_LOWER=1
(LoweringPrepare lowers the array operations, as before): the lowered CIR
(--emit=cir-lowered) and the LLVM IR before any LLVM pass must be identical at
-O0 and -O2, and so must the assembly at -O0.  At least one stream must hold
an array operation (the check is not vacuous).  Exits 1 on a difference.
PIN BUMP: rerun after the bump, with the comparison of array_lower.cpp with
upstream's lowerArrayDtorCtorIntoLoop.
"""
import os, re, subprocess, sys
from pathlib import Path

testdir, asm, edg, work = sys.argv[1:5]
os.makedirs(work, exist_ok=True)
compared, arrays, failures = 0, 0, []
for path in sorted(Path(testdir).glob("*.test")):
    if path.name.startswith("bad-"):
        continue
    text = path.read_text()
    m = re.search(r"RUN: cat %S/Inputs/(\S+) %s", text)
    if m:
        stream_text = Path(testdir, "Inputs", m.group(1)).read_text() + text
    elif text.startswith("ecil"):
        stream_text = text
    else:
        continue
    src = Path(work, path.stem + ".txt")
    src.write_text(stream_text)
    ecil = Path(work, path.stem + ".ecil")
    if subprocess.run([asm, str(src), "-o", str(ecil)],
                      capture_output=True).returncode != 0:
        continue
    has_array = "ARRAY_CTOR_BEGIN" in stream_text or \
                "ARRAY_DTOR_BEGIN" in stream_text
    for opt, emits in (("-O0", ("cir-lowered", "llvm", "asm")),
                       ("-O2", ("cir-lowered", "llvm"))):
        for emit in emits:
            outs = []
            for reference in (False, True):
                env = dict(os.environ)
                if reference:
                    env["EDG_CIR_TEST_NO_ARRAY_LOWER"] = "1"
                extra = ["--no-llvm-passes"] if emit == "llvm" else []
                p = subprocess.run([edg, opt, "--emit=" + emit] + extra +
                                   [str(ecil)], env=env,
                                   capture_output=True, text=True)
                outs.append((p.returncode, p.stdout))
            if outs[0][0] != 0 or outs[1][0] != 0:
                if outs[0][0] != outs[1][0]:
                    failures.append("%s %s %s: status %d against %d" %
                                    (path.name, opt, emit, outs[0][0],
                                     outs[1][0]))
                continue
            compared += 1
            arrays += 1 if has_array else 0
            if outs[0][1] != outs[1][1]:
                failures.append("%s %s %s differs" % (path.name, opt, emit))
print("array-lower-drift: %d outputs compared, %d of streams with array ops" % (compared, arrays))
for f in failures:
    print("FAIL", f)
if compared < 20 or arrays < 5:
    print("FAIL: vacuous")
    sys.exit(1)
sys.exit(1 if failures else 0)
