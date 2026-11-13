#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
"""ecil-asm text of the SEC-1-5 reproducer: N nested empty BLOCKs, one LOCAL in
the innermost.  The validator takes it in milliseconds; `edg-cir --emit=llvm`
is cubic in N in CIRCanonicalize (500 blocks 0.12 s, 4000 60 s, 100000 never
finishes), see cir_src/doc/security.md SEC-1-5 and the M6.1c scope elision.
(ecil-stress-gen.py nested_blocks gives each block a local: only quadratic.)

  python3 cir_src/scripts/gen-deep-blocks.py 100000 > f_deep.txt
  build/cir/tools/ecil-asm/ecil-asm f_deep.txt -o f_deep.ecil
  timeout 300 build/cir/bin/edg-cir --emit=llvm -o /dev/null f_deep.ecil
"""
import sys

n = int(sys.argv[1]) if len(sys.argv) > 1 else 100000
head = ['ecil 1.0 features=0x00000000', 'frame HEADER',
        '  STR 1 "x86_64-unknown-linux-gnu"', '  HDR_TARGET 1 nil nil 64 64 6',
        '  HDR_LANG 0 201112 0', 'frame REGION', '  STR 2 "f"',
        '  TY_INT 1 32 true 4 4', '  TY_VOID 5', '  TY_FUNC 3 5 0 []',
        '  DECL_FUNC 4 3 0 1 2', '  FUNC_BEGIN 4 0']
body = ['  BLOCK_BEGIN'] * n + ['  LOCAL 1 1 nil 4 0'] + ['  BLOCK_END'] * n
tail = ['  RETURN_STMT false', '  FUNC_END 0', 'frame END', '  END 2 0']
sys.stdout.write('\n'.join(head + body + tail) + '\n')
