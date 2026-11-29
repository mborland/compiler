#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
"""F-full fuzzing (M6.1b L7): `edg-cir --emit=cir` on mutated small real streams.

Run inside cir-env from the tree root, after build/cir-asan (the ASan preset,
hooks on) and build/cir-format exist:

  python3 cir_src/scripts/fuzz_full.py JOBS SECONDS [--seeds DIR] [--out DIR]
         [--max-seed-kb 24] [--timeout 30] [--seed N] [--cap-seeds DIR]

Each job mutates seed streams (the mutator of fuzz/fuzz_driver.cpp) and runs
the ASan `edg-cir` with EDG_CIR_NO_GUARD=1.  That hook skips the crash guard
of the stream consumption only (`consume_guarded`): the pipeline (verify,
passes, lowering) stays guarded, so a crash there is still recovered and
reported as an internal error (exit 9, "internal crash"), not as a signal.
ASan runs with abort_on_error=1, and sanitizer output is classified before
the exit status is looked at (a sanitizer report must never be bucketed as a
diagnosis).  Every run is classified by a signature taken from stderr and its
exit status:

  ok            exit 0
  diag          exit 1..8 (a format, verify, unsupported ... diagnosis: fine)
  internal      exit 9: "internal error" (a library check; reported, with its message)
  assert        an LLVM/MLIR assertion, UNREACHABLE or LLVM ERROR (signature:
                the condition and file:line; M6.10 buckets, validator-accepted
                streams: the SEC-1-4 class)
  asan          an AddressSanitizer report in cir_src code: a FINDING
  timeout       longer than --timeout seconds with a shallow input: a FINDING
  timeout-deep  longer than --timeout seconds with an input that nests more
                than a quarter of the default depth limit (`edg-cir
                --print-default-max-depth`): the time of SEC-1-5 under the
                cap, not a hang.  The depth is the `max bracket depth` of
                `edg-cir --emit=none --stats` on the input (M6.1d)

--cap-seeds DIR (M6.1d D4) adds the streams of DIR (make_cap_seeds.py: one
nest of every kind at the default depth limit) to the seeds with no size
limit; one run in ten mutates one of them, and --max-len is raised to the
largest of them.  The depth cap is the library default (edg-cir is run
without --max-depth).

The first input of every signature is saved to OUT/<bucket>-<n>.ecil and the
buckets are printed at the end (and written to OUT/buckets.txt).
"""
import argparse, collections, glob, os, random, re, subprocess, sys, time
import concurrent.futures as cf

FRAME_HDR = 8

def frame_spans(b):
    out, at = [], 16
    while at + 8 <= len(b):
        n = int.from_bytes(b[at + 4:at + 8], 'little')
        end = at + 8 + n
        if end > len(b) or n > (1 << 28):
            break
        out.append((at, end))
        at = end
    return out

INTERESTING = [0, 1, 2, 0x7e, 0x7f, 0x80, 0x81, 0xbf, 0xc0, 0xc1, 0xdf, 0xe0, 0xfe, 0xff, 0x10, 0x20]

def mutate(d, seeds, rng, max_len):
    d = bytearray(d)
    for _ in range(rng.randint(1, 4)):
        if not d:
            d.append(rng.randrange(256)); continue
        k = rng.randrange(11)
        if k == 0: d[rng.randrange(len(d))] ^= 1 << rng.randrange(8)
        elif k == 1: d[rng.randrange(len(d))] = rng.randrange(256)
        elif k == 2: d[rng.randrange(len(d))] = rng.choice(INTERESTING)
        elif k == 3: i = rng.randrange(len(d)); d[i] = (d[i] + rng.choice((1, 255))) & 255
        elif k == 4: del d[rng.randrange(len(d)):]
        elif k == 5:
            i = rng.randint(0, len(d)); d[i:i] = bytes(rng.randrange(256) for _ in range(rng.randint(1, 8)))
        elif k == 6:
            i = rng.randrange(len(d)); del d[i:i + rng.randint(1, 8)]
        elif k == 7:
            i = rng.randrange(len(d)); n = rng.randint(1, 32); chunk = d[i:i + n]
            j = rng.randint(0, len(d)); d[j:j] = chunk
        elif k == 8:
            sp = frame_spans(d)
            if sp:
                a, b = rng.choice(sp)
                if rng.randrange(2): d[b:b] = d[a:b]
                else: del d[a:b]
        elif k == 9:
            other = rng.choice(seeds); th = frame_spans(other); mine = frame_spans(d)
            if th:
                a, b = rng.choice(th); at = rng.choice(mine)[0] if mine else len(d)
                d[at:at] = other[a:b]
        else:
            other = rng.choice(seeds)
            if other:
                f = rng.randrange(len(other)); at = rng.randrange(len(d))
                for q in range(rng.randint(1, 16)):
                    if at + q < len(d) and f + q < len(other): d[at + q] = other[f + q]
    return bytes(d[:max_len])

def signature(rc, err):
    text = err.decode('latin1')
    m = re.search(r"Assertion `(.*?)' failed", text)
    f = re.search(r'([\w/.+-]+\.(?:cpp|h|inc)):(\d+)', text[text.find('Assertion'):] if m else '')
    if m:
        return 'assert', re.sub(r'\d+', 'N', m.group(1))[:140] + (' @' + os.path.basename(f.group(1)) if f else '')
    m = re.search(r'UNREACHABLE executed at ([^\s:]+):(\d+)', text)
    if m: return 'assert', 'UNREACHABLE @' + os.path.basename(m.group(1)) + ':' + m.group(2)
    m = re.search(r'LLVM ERROR: (.*)', text)
    if m: return 'assert', 'LLVM ERROR: ' + re.sub(r'\d+', 'N', m.group(1))[:140]
    m = re.search(r'AddressSanitizer: (\S+)', text)
    if m is None and 'runtime error:' in text:
        r = re.search(r'runtime error: (.*)', text)
        return 'asan', 'UBSan: ' + re.sub(r'\d+', 'N', r.group(1))[:100]
    if m is None and 'LeakSanitizer' in text:
        return 'asan', 'LeakSanitizer'
    if m:
        fr = re.search(r'#\d+ 0x\w+ in (.*?) (/\S*cir_src/\S+)', text)
        return 'asan', m.group(1) + (' ' + fr.group(1)[:80] if fr else '')
    m = re.search(r'internal (?:error|crash)[^:\n]*: ?(.*)', text)
    if rc == 9 or m:
        return 'internal', re.sub(r'\d+', 'N', (m.group(1) if m else 'rc9'))[:140]
    if rc is not None and rc < 0 or rc in (134, 139):
        return 'assert', 'signal %s' % rc
    return 'other', 'rc %s' % rc

def timeout_bucket(path, env, default_depth):
    """('timeout-deep', depth) when the input that timed out nests more than a
    quarter of the default depth limit, else ('timeout', '')."""
    try:
        p = subprocess.run(['build/cir-asan/bin/edg-cir', '--emit=none', '--stats',
                            '-o', '/dev/null', path], stdout=subprocess.DEVNULL,
                           stderr=subprocess.PIPE, timeout=60, env=env)
        m = re.search(rb'max bracket depth (\d+)', p.stderr)
    except subprocess.TimeoutExpired:
        m = None
    if m and int(m.group(1)) * 4 > default_depth:
        return ('timeout-deep', 'depth class %d' % (int(m.group(1)).bit_length()))
    return ('timeout', '')

def worker(args):
    jid, seconds, seeds, out, timeout, seed, max_len, default_depth, cap_seeds = args
    env = dict(os.environ)
    env.update(EDG_CIR_NO_GUARD='1', LD_LIBRARY_PATH='build/cir-asan/lib',
               ASAN_OPTIONS='detect_leaks=0:abort_on_error=1:allocator_may_return_null=0:'
                            'max_allocation_size_mb=3072:hard_rss_limit_mb=6144')
    rng = random.Random(seed * 1000 + jid)
    stats, first = collections.Counter(), {}
    pool = seeds + cap_seeds
    t0 = time.monotonic(); n = 0
    path = os.path.join(out, 'work%d.ecil' % jid)
    while time.monotonic() - t0 < seconds:
        base = rng.choice(cap_seeds) if cap_seeds and rng.randrange(10) == 0 else rng.choice(seeds)
        data = mutate(base, pool, rng, max_len)
        with open(path, 'wb') as f: f.write(data)
        n += 1
        try:
            p = subprocess.run(['build/cir-asan/bin/edg-cir', '--emit=cir', '-o', '/dev/null', path],
                               stdout=subprocess.DEVNULL, stderr=subprocess.PIPE, timeout=timeout, env=env)
            rc, err = p.returncode, p.stderr
        except subprocess.TimeoutExpired:
            rc, err = 'timeout', b''
        if rc == 'timeout': bucket = timeout_bucket(path, env, default_depth)
        elif (b'AddressSanitizer' in err or b'LeakSanitizer' in err or
              b'runtime error:' in err):
            bucket = signature(rc, err)           # a sanitizer report first
        elif rc == 0: bucket = ('ok', '')
        elif isinstance(rc, int) and 1 <= rc <= 8: bucket = ('diag', 'rc %d' % rc)
        else: bucket = signature(rc, err)
        stats[bucket] += 1
        if bucket[0] not in ('ok', 'diag') and bucket not in first:
            first[bucket] = data
    return n, stats, first

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('jobs', type=int); ap.add_argument('seconds', type=int)
    ap.add_argument('--seeds', default='.tmp/fuzz/seeds_full')
    ap.add_argument('--out', default='.tmp/fuzz/out_full')
    ap.add_argument('--max-seed-kb', type=int, default=24)
    ap.add_argument('--timeout', type=int, default=30)
    ap.add_argument('--seed', type=int, default=1)
    ap.add_argument('--max-len', type=int, default=1 << 16)
    ap.add_argument('--cap-seeds', default=None)
    a = ap.parse_args()
    os.makedirs(a.out, exist_ok=True)
    seeds = []
    for p in sorted(glob.glob(os.path.join(a.seeds, '*.ecil'))):
        if os.path.getsize(p) <= a.max_seed_kb * 1024:
            seeds.append(open(p, 'rb').read())
    if not seeds: sys.exit('no seeds in ' + a.seeds)
    cap_seeds = []
    if a.cap_seeds:
        for p in sorted(glob.glob(os.path.join(a.cap_seeds, '*.ecil'))):
            cap_seeds.append(open(p, 'rb').read())
        if not cap_seeds: sys.exit('no seeds in ' + a.cap_seeds)
        a.max_len = max(a.max_len, max(len(x) for x in cap_seeds) + 4096)
    default_depth = int(subprocess.run(['build/cir-asan/bin/edg-cir', '--print-default-max-depth'],
                                       capture_output=True, text=True, check=True).stdout)
    print('%d seeds (+%d at the cap), %d jobs, %d s each (%.2f core-hours)' % (len(seeds), len(cap_seeds), a.jobs, a.seconds, a.jobs * a.seconds / 3600))
    total, stats, first = 0, collections.Counter(), {}
    with cf.ProcessPoolExecutor(a.jobs) as ex:
        for n, s, f in ex.map(worker, [(j, a.seconds, seeds, a.out, a.timeout, a.seed, a.max_len, default_depth, cap_seeds) for j in range(a.jobs)]):
            total += n; stats.update(s)
            for k, v in f.items(): first.setdefault(k, v)
    lines = ['runs %d' % total]
    for i, (b, c) in enumerate(sorted(stats.items(), key=lambda kv: -kv[1])):
        name = ''
        if b in first:
            name = '%s-%d.ecil' % (b[0], i)
            open(os.path.join(a.out, name), 'wb').write(first[b])
        lines.append('%8d  %-9s %s  %s' % (c, b[0], b[1], name))
    text = '\n'.join(lines)
    open(os.path.join(a.out, 'buckets.txt'), 'w').write(text + '\n')
    print(text)

if __name__ == '__main__':
    main()
