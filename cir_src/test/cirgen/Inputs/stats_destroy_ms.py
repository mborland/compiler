#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
"""Check the module destruction time `edg-cir --stats` reports (M6.1d, D2).

usage: edg-cir --stats ... 2>&1 | stats_destroy_ms.py LIMIT_MS

Reads the stderr of an edg-cir run from stdin, finds the line
"stats: destroy X ms" and exits 0 when X <= LIMIT_MS; 1 when it is larger or
missing.  The destruction of a deeply nested module was quadratic in the
nesting (14 s at depth 8,192, 57 s at 16,384); it is linear now (well under
a second).  A limit of a few seconds leaves a wide margin for a loaded host or
a sanitizer build and still fails on a regression.
"""
import re
import sys


def main():
    limit = float(sys.argv[1])
    found = re.findall(r"stats: destroy ([0-9.]+) ms", sys.stdin.read())
    if not found:
        sys.stderr.write("stats_destroy_ms: no 'stats: destroy' line\n")
        return 1
    value = float(found[-1])
    print("destroy %.2f ms (limit %.0f ms)" % (value, limit))
    return 0 if value <= limit else 1


if __name__ == "__main__":
    sys.exit(main())
