#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
"""Time and memory curves of `edg-cir` against nesting depth (SEC-1-5).

The runner of the M6.1d measuring protocol (cir_src/doc/plans/
M6.1d-nesting-depth-constant-arrays.md, "Measuring protocol").  Rerun it at
every LLVM pin bump (project.md section 5) and compare with the tables of
cir_src/doc/research/m6_depth_curves.md.

Three modes.

  depth-curves.py run SERIES SPEC...      (inside the cir-env container)
      Run each point RUNS times (default 5) and append one row per point to
      WORK/results/SERIES.tsv: the minimum and the maximum wall time, the
      peak RSS, the stage times of the fastest run (the decision uses the
      minimum), the maximum bracket depth `--stats` reports, and the load.
      SPEC = KIND:N[:EMIT[:LEVEL]], EMIT = obj (default), llvm, cir, ...,
      KIND+pack: a packed stream of independent nests of that kind (200 KB),
      LEVEL = 0 (default) to 3 (the -O level).  A kind stops at its first
      point that fails or exceeds the time limit (later points are skipped).
      Kinds: blocks_empty (gen-deep-blocks.py), the kinds of
      ecil-stress-gen.py (cleanup_chain is cxx_locals), and real_elseif /
      real_blocks / real_loops / real_try / real_cxx_blocks (streams of the
      front end: make them with `prep`).

  depth-curves.py prep KIND N...          (inside the container)
      Make the front-end streams of the real_* kinds: the C or C++ source of
      edg-cir-stress for depth N goes through cpfe-cir (2 GB stack) into
      WORK/streams/KIND_N.ecil; the front end's own time is printed.

  depth-curves.py box JOB [--cpus N] [--bin-dir DIR] ARGS...   (on clang4)
      Start `run ARGS` detached in a cir-env container pinned to the two
      hyperthreads of one idle physical core (--cpuset-cpus; --cpus 0:
      unpinned), `nice -n 10`,
      a 24 GiB memory cap, exit file ~/m61d-JOB.exit and log ~/m61d-JOB.log.
      The container has no network (a bridge address per container ran out on
  the shared host with 40 at once).  The exit file and log go to
  $DEPTH_CURVES_STATE (default ~).
  --tree DIR mounts that tree instead of this one.
  --mount HOST:CONTAINER adds a read-write mount (a work directory on
      tmpfs, outside the disk quota: --mount /tmp/m61d/work:/work, then
      `--work /work` in ARGS).
  --bin-dir DIR (a copy of build/cir's bin/ and lib/) is mounted
      read-only at /frozen: pass --cir /frozen/bin/edg-cir to time a frozen
      copy of the binary, which the spike's rebuilds cannot change.

  depth-curves.py render WORK/results/SERIES.tsv...
      Markdown tables and the ratio of the minimum wall time per doubling.

Options of `run` (before SERIES): --runs N, --limit SECONDS (600),
--stack-kb KB (256), --cir PATH, --asm PATH, --work DIR, --lift-cap yes|no
(default: pass --max-depth=0 when the binary has a depth limit, so that the
curves reach depths the default limit rejects).
"""
import csv
import os
import re
import resource
import signal
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, '..', '..'))
BUILD = os.path.join(ROOT, 'build', 'cir')

STAGES = ['decode+validate', 'emit', 'finish', 'verify', 'cir passes',
          'lower', 'codegen']
STRESS_KINDS = {'cleanup_chain': 'cxx_locals'}
REAL_KINDS = ('real_elseif', 'real_blocks', 'real_loops', 'real_try',
              'real_cxx_blocks')
HEADER = ['series', 'kind', 'N', 'emit', 'level', 'runs', 'rc',
          'min_wall_s', 'max_wall_s', 'min_cpu_s', 'rss_mib', 'depth'] + \
         [s.replace(' ', '_').replace('+', '_') + '_s' for s in STAGES] + \
         ['print_s', 'destroy_s', 'other_s', 'load_start', 'load_end',
          'note']


def real_source(kind, depth):
  """The C or C++ source of one real_* kind (edg-cir-stress shapes)."""
  if kind == 'real_elseif':
    lines = ['int f(int a) {', '  int r = 0;', '  if (a == 0) r = 1;']
    for index in range(1, depth):
      lines.append(f'  else if (a == {index}) r = {index + 1};')
    lines += ['  else r = -1;', '  return r;', '}',
              'int main(void) { return f(3) != 4; }']
  elif kind == 'real_blocks':
    lines = ['int f(void) {', '  int x = 0;']
    for index in range(depth):
      lines.append('  ' * (index + 1) + '{ x++;')
    for index in range(depth, 0, -1):
      lines.append('  ' * index + '}')
    lines += ['  return x;', '}', f'int main(void) {{ return f() != {depth}; }}']
  elif kind == 'real_loops':
    lines = ['int f(int a) {', '  int r = 0;']
    for index in range(depth):
      lines.append('  ' * (index + 1) + 'while (a > 0) {')
    lines.append('  r = 1; break;')
    for index in range(depth, 0, -1):
      lines.append('  ' * index + '}')
    lines += ['  return r;', '}', 'int main(void) { return f(0); }']
  elif kind == 'real_try':
    lines = ['int f(int a) {', '  int r = 0;']
    for index in range(depth):
      lines.append('  try {')
    lines.append('  if (a) throw 1; r = 1;')
    for index in range(depth):
      lines.append('  } catch (int) { r = 2; }')
    lines += ['  return r;', '}', 'int main() { return f(0) != 1; }']
  elif kind == 'real_cxx_blocks':
    lines = ['int g;', 'struct T { T() { ++g; } ~T() { --g; } };',
             'int f() {']
    for index in range(depth):
      lines.append('  ' * (index + 1) + '{ T t;')
    for index in range(depth, 0, -1):
      lines.append('  ' * index + '}')
    lines += ['  return g;', '}', 'int main() { return f(); }']
  else:
    sys.exit('unknown real kind ' + kind)
  return '\n'.join(lines) + '\n'


class Config:
  """Settings of `run` and `prep`, from the command line."""

  def __init__(self):
    self.runs = 5
    self.limit = 600
    self.stack_kb = 256
    self.cir = os.path.join(BUILD, 'bin', 'edg-cir')
    self.asm = os.path.join(BUILD, 'tools', 'ecil-asm', 'ecil-asm')
    self.work = os.path.join(ROOT, '.tmp', 'depth-curves')
    self.lift_cap = None   # None: probe the binary; True/False: forced

  def parse(self, argv):
    """Consume the leading options; return the rest."""
    rest = list(argv)
    while rest and rest[0].startswith('--'):
      name, _, value = rest.pop(0).partition('=')
      if not value:
        value = rest.pop(0)
      if name == '--runs':
        self.runs = int(value)
      elif name == '--limit':
        self.limit = int(value)
      elif name == '--stack-kb':
        self.stack_kb = int(value)
      elif name == '--cir':
        self.cir = value
      elif name == '--asm':
        self.asm = value
      elif name == '--work':
        self.work = value
      elif name == '--lift-cap':
        self.lift_cap = value not in ('0', 'no', 'false')
      else:
        sys.exit('depth-curves.py: unknown option ' + name)
    return rest


PACK_BYTES = 200000


def gen_text(cfg, kind, n):
  """The ecil-asm text of a generator kind at depth n."""
  if kind == 'blocks_empty':
    cmd = [sys.executable, os.path.join(HERE, 'gen-deep-blocks.py'), str(n)]
  else:
    cmd = [sys.executable, os.path.join(HERE, 'ecil-stress-gen.py'),
           STRESS_KINDS.get(kind, kind), str(n)]
  return subprocess.run(cmd, stdout=subprocess.PIPE, check=True,
                        text=True).stdout


def assemble_size(cfg, text, name):
  """Assemble text to WORK/streams/name.ecil; return the path and size."""
  streams = os.path.join(cfg.work, 'streams')
  txt = f'{streams}/{name}.txt'
  out = f'{streams}/{name}.ecil'
  with open(txt, 'w') as handle:
    handle.write(text)
  subprocess.run([cfg.asm, txt, '-o', out], check=True)
  os.unlink(txt)
  return out, os.path.getsize(out)


def pack_text(text, copies):
  """text with its function `f` (FUNC_BEGIN 30) repeated: copies functions in
  all, each with its own declaration (an independent nest each)."""
  lines = text.split('\n')
  if any(l.startswith('  STATIC_INIT_BEGIN ') for l in lines) and not any(
      l.startswith('  FUNC_BEGIN ') for l in lines):
    return pack_globals(lines, copies)
  user = [i for i, l in enumerate(lines) if l == '  FUNC_BEGIN 30 0']
  begin = user[0] if user else next(
      i for i, l in enumerate(lines) if l.startswith('  FUNC_BEGIN '))
  first_id = lines[begin].split()[1]
  decl = next(i for i, l in enumerate(lines)
              if l.startswith(f'  DECL_FUNC {first_id} '))
  end = next(i for i in range(begin, len(lines)) if lines[i] == '  FUNC_END 0')
  body = lines[begin:end + 1]
  decls, funcs = [], []
  max_g = max(int(l.split()[1]) for l in lines
              if l.startswith(('  DECL_', '  TY_')))
  max_s = max(int(l.split()[1]) for l in lines if l.startswith('  STR '))
  for k in range(1, copies):
    fid, sid = max_g + k, max_s + k
    parts = lines[decl].split()
    parts[1] = str(fid)
    parts[-1] = str(sid)
    decls += [f'  STR {sid} "f{k}"', '  ' + ' '.join(parts)]
    funcs += [f'  FUNC_BEGIN {fid} 0'] + body[1:]
  return '\n'.join(lines[:decl + 1] + decls + lines[decl + 1:end + 1] + funcs
                   + lines[end + 1:])


def pack_globals(lines, copies):
  """lines with the dynamic initializer of the global g0 (STATIC_INIT_BEGIN
  302, kind gland and gtern: a unit with no function body) repeated: copies
  variables in all, each with its own initializer nest."""
  begin = next(i for i, l in enumerate(lines)
               if l.startswith('  STATIC_INIT_BEGIN '))
  end = next(i for i in range(begin, len(lines))
             if lines[i] == '  STATIC_INIT_END')
  var_id = lines[begin].split()[1]
  decl = next(i for i, l in enumerate(lines)
              if l.startswith(f'  DECL_VAR {var_id} '))
  max_g = max(int(l.split()[1]) for l in lines
              if l.startswith(('  DECL_', '  TY_')))
  max_s = max(int(l.split()[1]) for l in lines if l.startswith('  STR '))
  decls, inits = [], []
  for k in range(1, copies):
    gid, sid = str(max_g + k), max_s + k
    parts = lines[decl].split()
    parts[1], parts[-1] = gid, str(sid)
    decls += [f'  STR {sid} "g{k}"', '  ' + ' '.join(parts)]
    for l in lines[begin:end + 1]:
      inits.append(l.replace(f'STATIC_INIT_BEGIN {var_id} ',
                             f'STATIC_INIT_BEGIN {gid} ')
                   .replace(f'GREF {var_id}', f'GREF {gid}')
                   if l.startswith(('  STATIC_INIT_BEGIN', '  GREF')) else l)
  return '\n'.join(lines[:decl + 1] + decls + lines[decl + 1:end + 1] + inits
                   + lines[end + 1:])


def stream_for(cfg, kind, n):
  """The .ecil file of a kind at depth n, made on first use (None if a real
  stream is missing)."""
  streams = os.path.join(cfg.work, 'streams')
  os.makedirs(streams, exist_ok=True)
  out = f'{streams}/{kind}_{n}.ecil'
  if os.path.exists(out):
    return out
  if kind in REAL_KINDS:
    return None
  if kind.endswith('+pack'):
    # A packed stream: independent functions, each one nest of the kind at
    # depth n, about PACK_BYTES in all (one nest if it is larger).
    base = kind[:-5]
    text = gen_text(cfg, base, n)
    _, size_1 = assemble_size(cfg, pack_text(text, 1), f'{base}_{n}')
    _, size_2 = assemble_size(cfg, pack_text(text, 2), f'{base}_{n}_2')
    per_copy = max(size_2 - size_1, 1)
    copies = max(1, round((PACK_BYTES - (size_1 - per_copy)) / per_copy))
    out = f'{streams}/{kind}_{n}.ecil'
    assemble_size(cfg, pack_text(text, copies), f'{kind}_{n}')
    print(f'packed {base} {n}: {copies} nests of {per_copy} bytes',
          file=sys.stderr)
    return out
  text = f'{streams}/{kind}_{n}.txt'
  if kind == 'blocks_empty':
    cmd = [sys.executable, os.path.join(HERE, 'gen-deep-blocks.py'), str(n)]
  else:
    cmd = [sys.executable, os.path.join(HERE, 'ecil-stress-gen.py'),
           STRESS_KINDS.get(kind, kind), str(n)]
  with open(text, 'w') as handle:
    subprocess.run(cmd, stdout=handle, check=True)
  subprocess.run([cfg.asm, text, '-o', out], check=True)
  os.unlink(text)
  return out


def cap_flags(cfg):
  """['--max-depth=0'] when the binary has a depth limit (it answers
  --print-default-max-depth): the curves measure the library at depths the
  limit would reject.  A binary without the limit takes no flag."""
  if cfg.lift_cap is None:
    probe = subprocess.run([cfg.cir, '--print-default-max-depth'],
                           capture_output=True)
    cfg.lift_cap = probe.returncode == 0 and probe.stdout.strip().isdigit()
  return ['--max-depth=0'] if cfg.lift_cap else []


def run_once(cfg, stream, emit, level, series):
  """One edg-cir run: (rc, wall, rss_kib, cpu, stderr text)."""
  def prepare():
    limit = cfg.stack_kb * 1024
    resource.setrlimit(resource.RLIMIT_STACK, (limit, limit))
    os.setsid()

  err_path = os.path.join(cfg.work, f'last.{series}.err')
  start = time.time()
  with open(os.devnull, 'wb') as null, open(err_path, 'wb') as err:
    proc = subprocess.Popen(
        [cfg.cir] + cap_flags(cfg) + ['--stats', f'--emit={emit}',
                                      f'-O{level}', '-o', '/dev/null', stream],
        stdout=null, stderr=err, preexec_fn=prepare)
    while True:
      pid, status, usage = os.wait4(proc.pid, os.WNOHANG)
      if pid != 0:
        rc = os.waitstatus_to_exitcode(status)
        break
      if time.time() - start > cfg.limit:
        os.killpg(proc.pid, signal.SIGKILL)
        _, status, usage = os.wait4(proc.pid, 0)
        rc = 124
        break
      time.sleep(0.05)
  wall = time.time() - start
  with open(err_path, errors='replace') as handle:
    text = handle.read()
  return rc, wall, usage.ru_maxrss, usage.ru_utime + usage.ru_stime, text


def parse_stats(text):
  """The numbers of the --stats notes (NaN where a note is missing)."""
  nan = float('nan')
  result = {'stages': [nan] * len(STAGES), 'depth': nan, 'print': nan,
            'destroy': nan}
  m = re.search(r'stats: decode\+validate ([\d.]+) ms, emit ([\d.]+) ms, '
                r'finish ([\d.]+) ms, verify ([\d.]+) ms, cir passes '
                r'([\d.]+) ms, lower ([\d.]+) ms, codegen ([\d.]+) ms', text)
  if m:
    result['stages'] = [float(x) / 1000 for x in m.groups()]
  m = re.search(r'max bracket depth (\d+), print ([\d.]+) ms', text)
  if m:
    result['depth'] = int(m.group(1))
    result['print'] = float(m.group(2)) / 1000
  m = re.search(r'stats: destroy ([\d.]+) ms', text)
  if m:
    result['destroy'] = float(m.group(1)) / 1000
  return result


def fmt(value, digits=3):
  """A number for the TSV (nan stays nan)."""
  return str(value) if isinstance(value, int) else f'{value:.{digits}f}'


def do_run(cfg, series, specs):
  """Mode run."""
  os.makedirs(os.path.join(cfg.work, 'results'), exist_ok=True)
  out = open(os.path.join(cfg.work, 'results', series + '.tsv'), 'a')
  if out.tell() == 0:
    out.write('\t'.join(HEADER) + '\n')
    out.flush()
  dead = set()
  for spec in specs:
    parts = spec.split(':')
    kind, n = parts[0], int(parts[1])
    emit = parts[2] if len(parts) > 2 else 'obj'
    level = int(parts[3]) if len(parts) > 3 else 0
    row = {name: '' for name in HEADER}
    row.update(series=series, kind=kind, N=n, emit=emit, level=level)
    key = (kind, emit, level)
    if key in dead:
      row['note'] = 'skipped (a smaller size did not finish)'
    else:
      try:
        stream = stream_for(cfg, kind, n)
      except (subprocess.CalledProcessError, OSError) as error:
        stream = None
        row['note'] = 'no stream: ' + str(error)
      if stream is None and not row['note']:
        row['note'] = 'no stream (run prep)'
      if stream is not None:
        measure(cfg, series, stream, row)
        if str(row['rc']) not in ('0', ''):
          dead.add(key)
    out.write('\t'.join(str(row[name]) for name in HEADER) + '\n')
    out.flush()


def measure(cfg, series, stream, row):
  """Fill row from cfg.runs runs of stream; the fastest run gives the
  stage times."""
  runs = []
  load_start = os.getloadavg()[0]
  for _ in range(cfg.runs):
    result = run_once(cfg, stream, row['emit'], row['level'], series)
    runs.append(result)
    if result[0] != 0:
      break
  row['load_start'] = f'{load_start:.0f}'
  row['load_end'] = f'{os.getloadavg()[0]:.0f}'
  row['runs'] = len(runs)
  bad = [r for r in runs if r[0] != 0]
  if bad:
    rc, _, _, _, text = bad[0]
    row['rc'] = rc
    last = text.strip().splitlines()[-1][:80] if text.strip() else ''
    row['note'] = 'TIMEOUT' if rc == 124 else \
        'OOM-killed (rc -9, container cap)' if rc == -9 else \
        f'rc={rc} {last}'
    row['rss_mib'] = f'{max(r[2] for r in runs) / 1024:.0f}'
    return
  best = min(runs, key=lambda r: r[1])
  stats = parse_stats(best[4])
  row['rc'] = 0
  row['min_wall_s'] = fmt(best[1], 2)
  row['max_wall_s'] = fmt(max(r[1] for r in runs), 2)
  row['min_cpu_s'] = fmt(min(r[3] for r in runs), 2)
  row['rss_mib'] = f'{max(r[2] for r in runs) / 1024:.0f}'
  row['depth'] = fmt(stats['depth'])
  for name, value in zip(STAGES, stats['stages']):
    row[name.replace(' ', '_').replace('+', '_') + '_s'] = fmt(value)
  row['print_s'] = fmt(stats['print'])
  row['destroy_s'] = fmt(stats['destroy'])
  row['other_s'] = fmt(best[1] - sum(stats['stages']) - stats['destroy'], 2)


def do_prep(cfg, kind_and_sizes):
  """Mode prep: front-end streams of the real_* kinds."""
  kind, sizes = kind_and_sizes[0], kind_and_sizes[1:]
  streams = os.path.join(cfg.work, 'streams')
  src_dir = os.path.join(cfg.work, 'src')
  os.makedirs(streams, exist_ok=True)
  os.makedirs(src_dir, exist_ok=True)
  cxx = kind in ('real_try', 'real_cxx_blocks')
  # The front end of the cir-env tree: the release build if present.
  for name in ('gcc-release-cir', 'gcc-cir'):
    env_file = os.path.join(ROOT, 'build', name, 'environment.sh')
    if os.path.exists(env_file):
      break
  else:
    sys.exit('depth-curves.py: no build/gcc-release-cir or build/gcc-cir')
  env = os.environ.copy()
  for size in sizes:
    path = os.path.join(src_dir, f'{kind}_{size}' + ('.cpp' if cxx else '.c'))
    with open(path, 'w') as handle:
      handle.write(real_source(kind, int(size)))
    out = os.path.join(streams, f'{kind}_{size}.ecil')
    if os.path.exists(out):
      os.unlink(out)
    env['EDG_CPFE_DEFAULT_OPTIONS'] = '--ecil_output=' + out
    start = time.time()
    rc = subprocess.run(
        ['bash', '-c', 'source ' + env_file + '; export ECCP_LIBDIR='
         '$EDG_CIR_RT_LIBDIR CPFE=$CPFE_CIR; ulimit -s 2097152; '
         'exec timeout 1800 ' + os.path.join(ROOT, 'util', 'eccp.sh') + ' -S '
         + ('--c++17 ' if cxx else '--c11 ') + os.path.basename(path)],
        cwd=src_dir, env=env, stdout=subprocess.DEVNULL,
        stderr=subprocess.STDOUT).returncode
    size_bytes = os.path.getsize(out) if os.path.exists(out) else -1
    print(f'{kind} {size} fe rc={rc} {time.time() - start:.1f} s '
          f'size={size_bytes}')


def idle_cores():
  """Physical cores of this host as lists of hyperthread ids, idlest
  first (two reads of /proc/stat one second apart)."""
  def snapshot():
    cpus = {}
    with open('/proc/stat') as handle:
      for line in handle:
        if re.match(r'cpu\d+ ', line):
          f = line.split()
          values = [int(x) for x in f[1:]]
          cpus[int(f[0][3:])] = (values[3] + values[4], sum(values))
    return cpus
  first = snapshot()
  time.sleep(1)
  second = snapshot()
  busy = {}
  for cpu in second:
    idle = second[cpu][0] - first[cpu][0]
    total = second[cpu][1] - first[cpu][1]
    busy[cpu] = 1.0 - idle / total if total else 1.0
  siblings = set()
  for cpu in second:
    path = f'/sys/devices/system/cpu/cpu{cpu}/topology/thread_siblings_list'
    with open(path) as handle:
      ids = tuple(int(x) for part in handle.read().strip().split(',')
                  for x in ([int(part)] if '-' not in part else
                            range(int(part.split('-')[0]),
                                  int(part.split('-')[1]) + 1)))
    siblings.add(ids)
  return sorted(siblings, key=lambda ids: max(busy[i] for i in ids))


def do_box(argv):
  """Mode box: a pinned, detached container job on clang4."""
  job = argv.pop(0)
  ncores = 1
  bin_dir = None
  mounts = []
  tree = os.path.abspath(ROOT)
  while argv and argv[0] in ('--cpus', '--bin-dir', '--mount', '--tree'):
    name = argv.pop(0)
    value = argv.pop(0)
    if name == '--cpus':
      ncores = int(value)
    elif name == '--mount':   # HOST:CONTAINER, read-write
      mounts += ['-v', value]
    elif name == '--tree':    # the tree to mount (default: this one)
      tree = os.path.abspath(os.path.expanduser(value))
    else:
      bin_dir = os.path.abspath(os.path.expanduser(value))
  cores = idle_cores()[:ncores]
  cpus = ','.join(str(i) for ids in cores for i in ids)
  pin = ['--cpuset-cpus', cpus] if cpus else []
  state = os.path.expanduser(os.environ.get('DEPTH_CURVES_STATE', '~'))
  exit_file = f'{state}/m61d-{job}.exit'
  log = f'{state}/m61d-{job}.log'
  if os.path.exists(exit_file):
    os.unlink(exit_file)
  mount = ['-v', f'{bin_dir}:/frozen:ro'] if bin_dir else []
  docker = ['docker', 'run', '--rm', '--user', f'{os.getuid()}:{os.getgid()}',
            '-e', 'HOME=/tmp', '--network', 'none'] + pin + ['--memory', '24g',
            '--memory-swap', '24g', '--name', f'cir-lib-m61d-{job}',
            '-v', f'{tree}:/edg/workspace', '-w', '/edg/workspace'] + mount + mounts + \
           ['ghcr.io/edgcpp/cir-env:latest', 'nice', '-n', '10', 'python3',
            '/edg/workspace/cir_src/scripts/depth-curves.py', 'run'] + argv
  quoted = ' '.join("'" + a.replace("'", "'\\''") + "'" for a in docker)
  subprocess.Popen(['nohup', 'bash', '-c',
                    f'{quoted}; echo $? > {exit_file}'],
                   stdout=open(log, 'w'), stderr=subprocess.STDOUT,
                   stdin=subprocess.DEVNULL, start_new_session=True)
  print(f'started cir-lib-m61d-{job} on cpus {cpus or "any"}; exit file {exit_file}')


def do_render(paths):
  """Mode render: markdown tables."""
  cols = ['kind', 'N', 'emit', 'level', 'runs', 'min_wall_s', 'max_wall_s',
          'rss_mib', 'depth', 'verify_s', 'cir_passes_s', 'lower_s',
          'codegen_s', 'print_s', 'destroy_s', 'other_s', 'load_start',
          'load_end', 'note']
  print('| ' + ' | '.join(cols) + ' |')
  print('|' + '---|' * len(cols))
  rows = []
  for path in paths:
    with open(path) as handle:
      rows += list(csv.DictReader(handle, delimiter='\t'))
  for row in rows:
    print('| ' + ' | '.join(row.get(c, '') for c in cols) + ' |')
  print('\nRatio of the minimum wall time per doubling:\n')
  print('| kind | emit | level | ratios |')
  print('|---|---|---|---|')
  groups = {}
  for row in rows:
    if row.get('rc') == '0':
      groups.setdefault((row['kind'], row['emit'], row['level']),
                        []).append(row)
  for (kind, emit, level), items in groups.items():
    items.sort(key=lambda r: int(r['N']))
    ratios = []
    for a, b in zip(items, items[1:]):
      if float(a['min_wall_s']) > 0 and int(b['N']) == 2 * int(a['N']):
        ratios.append('%.1f' % (float(b['min_wall_s']) /
                                float(a['min_wall_s'])))
    print(f'| {kind} | {emit} | {level} | {" ".join(ratios)} |')


def main():
  if len(sys.argv) < 2 or sys.argv[1] in ('-h', '--help'):
    print(__doc__)
    return
  mode, rest = sys.argv[1], sys.argv[2:]
  cfg = Config()
  if mode == 'run':
    rest = cfg.parse(rest)
    do_run(cfg, rest[0], rest[1:])
  elif mode == 'prep':
    do_prep(cfg, cfg.parse(rest))
  elif mode == 'box':
    do_box(rest)
  elif mode == 'render':
    do_render(rest)
  else:
    sys.exit('depth-curves.py: unknown mode ' + mode)


main()
