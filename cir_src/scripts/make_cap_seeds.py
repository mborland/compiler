#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
"""Fuzz seeds at the depth cap (M6.1d D4): one stream per ecil-stress-gen kind
whose counted depth is exactly the default limit.

usage: make_cap_seeds.py --asm ECIL-ASM --edg-cir EDG-CIR --cap N --out-bin DIR
                         --out-txt DIR

N is `edg-cir --print-default-max-depth`.  The streams are written as
cap_<kind>.txt (assembler text, the seeds of fuzz_asm_driver) and
cap_<kind>.ecil (the seeds of fuzz_format_driver and, through --cap-seeds, of
fuzz_full.py).  The size of every kind is found from `edg-cir --stats` (the
"max bracket depth" it prints is the validator's counted depth: open brackets,
THROWs and active cleanups, SEC-D3-3): two probes give depth = a * n + b, and n
is the largest that does not pass the cap, checked and corrected by the
measurement, so that a mutation that adds one level crosses the limit.
"""
import argparse
import os
import re
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
KINDS = ['blocks_empty', 'nested_blocks', 'ternary', 'land', 'bottom_op',
         'mixed', 'for_nest', 'do_nest', 'if_nest', 'switch_nest', 'elseif',
         'loops', 'agg_init', 'init_deep', 'throws', 'tries', 'mixed7',
         'cxx_blocks', 'cxx_array_nest', 'cxx_cond_chain', 'cleanup_call',
         'cxx_cond_seq', 'cxx_temps']


def make(kind, n):
    """The assembler text of one nest."""
    if kind == 'blocks_empty':
        cmd = [sys.executable, os.path.join(HERE, 'gen-deep-blocks.py'), str(n)]
    else:
        cmd = [sys.executable, os.path.join(HERE, 'ecil-stress-gen.py'), kind,
               str(n)]
    return subprocess.run(cmd, check=True, capture_output=True,
                          text=True).stdout


def counted_depth(a, kind, n):
    """The counted depth of the stream of kind at n (from --stats), or None."""
    text = make(kind, n)
    path = os.path.join(a.out_txt, 'probe.txt')
    binary = os.path.join(a.out_bin, 'probe.ecil')
    depth = None

    with open(path, 'w') as f:
        f.write(text)
    r = subprocess.run([a.asm, path, '-o', binary], capture_output=True)
    if r.returncode == 0:
        r = subprocess.run([a.edg_cir, '--max-depth=0', '--stats',
                            '--emit=none', '-o', '/dev/null', binary],
                           capture_output=True, text=True)
        m = re.search(r'max bracket depth (\d+)', r.stderr)
        if m:
            depth = int(m.group(1))
    return depth


def size_for(a, kind):
    """The n whose counted depth is the cap (or the nearest below it)."""
    d1 = counted_depth(a, kind, 64)
    d2 = counted_depth(a, kind, 128)
    n = a.cap

    if d1 is not None and d2 is not None and d2 > d1:
        slope = (d2 - d1) / 64.0
        n = max(1, int((a.cap - (d1 - 64 * slope)) / slope))
    # Correct by the measurement: the largest n at or below the cap.
    for _ in range(a.cap):
        d = counted_depth(a, kind, n)
        if d is None:
            return None
        if d > a.cap:
            n -= max(1, d - a.cap)
        elif d < a.cap and counted_depth(a, kind, n + 1) is not None and \
                counted_depth(a, kind, n + 1) <= a.cap:
            n += 1
        else:
            return n
    return None


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--asm', required=True)
    ap.add_argument('--edg-cir', required=True)
    ap.add_argument('--cap', type=int, required=True)
    ap.add_argument('--out-bin', required=True)
    ap.add_argument('--out-txt', required=True)
    a = ap.parse_args()
    os.makedirs(a.out_bin, exist_ok=True)
    os.makedirs(a.out_txt, exist_ok=True)
    made = 0
    for kind in KINDS:
        n = size_for(a, kind)
        text_path = os.path.join(a.out_txt, 'cap_%s.txt' % kind)
        bin_path = os.path.join(a.out_bin, 'cap_%s.ecil' % kind)
        if n is None:
            print('%s: no size found' % kind)
            continue
        with open(text_path, 'w') as f:
            f.write(make(kind, n))
        r = subprocess.run([a.asm, text_path, '-o', bin_path],
                           capture_output=True, text=True)
        if r.returncode != 0:
            print('%s: ecil-asm failed: %s' % (kind, r.stderr.strip()[:200]))
            os.remove(text_path)
            continue
        print('%s: n = %d, counted depth %s' % (kind, n,
                                                counted_depth(a, kind, n)))
        made += 1
    for name in ('probe.txt', 'probe.ecil'):
        for d in (a.out_txt, a.out_bin):
            if os.path.exists(os.path.join(d, name)):
                os.remove(os.path.join(d, name))
    print('cap seeds: %d of %d kinds at cap %d' % (made, len(KINDS), a.cap))
    return 0 if made == len(KINDS) else 1


if __name__ == '__main__':
    sys.exit(main())
