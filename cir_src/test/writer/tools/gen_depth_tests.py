#!/usr/bin/env python3
'''Generate the tests of the writer's depth limit (M6.1d, D3).

For each family of constructs one source nests the family's construct, and a
pair of tests is written to tests/tests/cir/writer:

  writer-depth-<family>-run.sft.cpp       --cir_max_depth=D: compiles and runs
  writer-depth-<family>-negative.sft.cpp  --cir_max_depth=D-1: diagnosed

D is the most brackets the stream of the source has open after any record
(the opener table ECIL_BRACKET_OPENERS), measured here from the stream that
the front end writes with no limit: the validator's quantity, which the
writer's counter must equal.  edg-cir --stats prints the same number as
"max bracket depth" (or "max nesting depth"); --edg-cir BIN checks the two against each other.

  gen_depth_tests.py --cpfe-cir BIN --ecil-dump BIN --edg-base DIR [--out DIR]
                     [--edg-cir BIN] [--only FAMILY]

The pair at the library's default limit (writer-depth-default-*) is generated
by --default, from ECIL_MAX_DEPTH_DEFAULT in ecil_format.h (macro-generated
nesting, so the sources stay small).
'''
import argparse
import os
import re
import subprocess
import sys
import tempfile
import textwrap

OPENERS = {'BLOCK', 'IF', 'WHILE', 'DO', 'FOR', 'SWITCH', 'TERN', 'LAND', 'LOR',
           'AGG_INIT', 'C_AGG', 'CLEANUP', 'FULLEXPR', 'STATIC_INIT', 'MEMINIT',
           'ARRAY_CTOR', 'ARRAY_DTOR', 'TRY', 'THROW'}
CLOSERS = {'BLOCK_END', 'IF_END', 'WHILE_END', 'DO_END', 'FOR_END',
           'SWITCH_END', 'TERN_END', 'LAND_END', 'LOR_END', 'AGG_INIT_END',
           'C_AGG_END', 'CLEANUP_BODY', 'FULLEXPR_END', 'STATIC_INIT_END',
           'MEMINIT_END', 'ARRAY_CTOR_END', 'ARRAY_DTOR_END', 'TRY_END',
           'THROW_END'}

HEADER_RUN = '''//type:rp
//options:--c++17 --cir_max_depth={limit}:--c++17 --cir_max_depth={limit} -O2
//use_system_includes: true
//require:BACK_END_TYPE 3
'''
HEADER_NEG = '''//type:fn
//options:--c++17 --gnu_version=150000 --g++ --diag_error=cir_warning --cir_max_depth={limit}
//require:BACK_END_TYPE 3
'''

HEADER_GOLDEN = '''//type:fp
//options:--c++17 --cir_max_depth={limit}
//require:BACK_END_TYPE 3
//script:edg-cir-ecil-dump
'''
HEADER_RUN_C = '''//type:rp
//options:--gcc --cir_max_depth={limit}:--gcc --cir_max_depth={limit} -O2
//use_system_includes: true
//require:BACK_END_TYPE 3
'''
HEADER_NEG_C = '''//type:fn
//options:--gcc --diag_error=cir_warning --cir_max_depth={limit}
//require:BACK_END_TYPE 3
'''

HEADER_DEFAULT_RUN = '''//type:rp
//options:--c++17:--c++17 -O2
//use_system_includes: true
//require:BACK_END_TYPE 3
'''
HEADER_DEFAULT_NEG = '''//type:fn
//options:--c++17 --gnu_version=150000 --g++ --diag_error=cir_warning
//require:BACK_END_TYPE 3
'''

N = 24


def nest_blocks(n, inner):
  return '{ ' * n + inner + ' }' * n


def family_blocks():
  return ('{n} nested blocks.',
          'int f(int x) {\n  %s\n  return x;\n}\n' %
          nest_blocks(N, 'x += 1;'), 'f(1)')


def family_elseif():
  chain = ''.join('if (x == %d) return %d;\n  else ' % (i, i) for i in range(N))
  return ('a chain of {n} else-if.',
          'int f(int x) {\n  %sreturn -1;\n}\n' % chain, 'f(%d)' % (N - 1))


def family_for():
  head = ''.join('for (int i%d = 0; i%d < 1; i%d++) ' % (i, i, i)
                 for i in range(N))
  return ('{n} nested for loops.',
          'int f(int x) {\n  %s x += 1;\n  return x;\n}\n' % head, 'f(1)')


def family_while():
  return ('{n} nested while loops.',
          'int f(int x) {\n  %s\n  return x;\n}\n' %
          (''.join('while (x < 0) ' for _ in range(N)) + 'x += 1;'), 'f(1)')


def family_do():
  return ('{n} nested do loops.',
          'int f(int x) {\n  %s\n  return x;\n}\n' %
          ('do { ' * N + 'x += 1;' + ' } while (0);' * N), 'f(1)')


def family_switch():
  return ('{n} nested switch statements.',
          'int f(int x) {\n  %s\n  return x;\n}\n' %
          ('switch (x) { default: ' * N + 'x += 1;' + ' }' * N), 'f(1)')


def family_ternary():
  chain = ''.join('x == %d ? %d : (' % (i, i) for i in range(N))
  return ('a chain of {n} conditional expressions.',
          'int f(int x) {\n  return %s-1%s;\n}\n' % (chain, ')' * N),
          'f(%d)' % (N - 1))


def family_land():
  return ('{n} nested && operators.',
          'int f(int x) {\n  return %s1%s;\n}\n' %
          ('x && (' * N, ')' * N), 'f(1)')


def family_lor():
  return ('{n} nested || operators.',
          'int f(int x) {\n  return %s0%s;\n}\n' %
          ('x == 99 || (' * N, ')' * N), 'f(1)')


def family_try():
  return ('{n} nested try blocks.',
          'int f(int x) {\n  %s\n  return x;\n}\n' %
          ('try { ' * N + 'x += 1;' + ' } catch (int) { x = 0; }' * N),
          'f(1)')


def struct_chain(n):
  text = 'struct S1 { int a; };\n'
  for i in range(2, n + 1):
    text += 'struct S%d { S%d s; };\n' % (i, i - 1)
  return text


def family_init_braces():
  return ('a constant initializer with {n} nested braces (C_AGG).',
          struct_chain(N) + 'S%d g = %s;\nint f(int x) { return g%s.a + x; }\n' %
          (N, '{' * N + '5' + '}' * N, '.s' * (N - 1)), 'f(1)')


def family_throw():
  expr = 'E(1)'
  for _ in range(N):
    expr = 'E((throw %s, 1))' % expr
  return ('a throw expression in the initializer of a throw expression, {n} '
          'deep (THROW is counted like a bracket).',
          'struct E { int v; E(int i) : v(i) {} };\n'
          'int f(int x) {\n  if (x > 100) throw %s;\n  return x;\n}\n' %
          expr, 'f(1)')


def family_agg_init():
  return ('a local aggregate with {n} nested braces and a run-time value '
          '(AGG_INIT).',
          struct_chain(N) + 'int f(int x) {\n  S%d v = %s;\n  return v%s.a;\n}\n' %
          (N, '{' * N + 'x' + '}' * N, '.s' * (N - 1)), 'f(7)')


def family_dtor_locals():
  body = ''.join('{ D d%d(%d); ' % (i, i) for i in range(N)) + 'x += 1;' + \
         ' }' * N
  return ('{n} nested blocks, each with a local that has a destructor.',
          'static int live;\nstruct D { int v; D(int i) : v(i) { ++live; } '
          '~D() { --live; } };\nint f(int x) {\n  %s\n  return x + live;\n}\n'
          % body, 'f(1)')


def family_dtor_block():
  body = ''.join('D d%d(%d); ' % (i, i) for i in range(N))
  return ('{n} local objects with destructors in one block (each is a '
          'registered cleanup until the block ends).',
          'static int live;\nstruct D { int v; D(int i) : v(i) { ++live; } '
          '~D() { --live; } };\nint f(int x) {\n  %s\n'
          '  return x + live;\n}\n' % body, 'f(1)')


def family_temporaries():
  terms = ' + '.join('D(%d).v' % i for i in range(N))
  return ('{n} temporaries with destructors in one full expression (each is '
          'a registered cleanup until the full expression ends).',
          'static int live;\nstruct D { int v; D(int i) : v(i) { ++live; } '
          '~D() { --live; } };\nint g(int v) { return v + live; }\n'
          'int f(int x) {\n  return g(%s + x);\n}\n' % terms, 'f(1)')


def family_static_locals():
  body = ''.join('{ static int s%d = g(x + %d); x += s%d; ' % (i, i, i)
                 for i in range(N)) + ' }' * N
  return ('{n} nested blocks, each with a static local that is initialized '
          'at run time.',
          'int g(int v) { return v & 1; }\nint f(int x) {\n  %s\n  return x;\n}\n'
          % body, 'f(1)')


def family_member_init():
  chain = ''.join('x == %d ? %d : (' % (i, i) for i in range(N))
  return ('a member initializer that holds {n} nested conditional '
          'expressions.',
          'struct M { int a; M(int x) : a(%s-1%s) {} };\n'
          'int f(int x) { M m(x); return m.a; }\n' % (chain, ')' * N),
          'f(%d)' % (N - 1))


def family_array_ctor():
  dims = 8
  return ('an array with 8 dimensions of class objects (ARRAY_CTOR, '
          'ARRAY_DTOR).',
          'static int live;\nstruct D { int v; D() : v(1) { ++live; } '
          '~D() { --live; } };\nint f(int x) {\n  D a%s;\n  return x + live;\n}\n'
          % ('[2]' * dims), 'f(0)')


def family_mixed():
  return ('a function that mixes try, loops, switch, conditional operators, '
          'destructor locals, static locals and member initializers.',
          'static int live;\n'
          'struct D { int v; D(int i) : v(i) { ++live; } ~D() { --live; } };\n'
          'int g(int x) { return x & 3; }\n'
          'int f(int x) {\n  D d(1);\n'
          '  for (int i = 0; i < x; i++) {\n'
          '    try {\n      while (x > 2) {\n        switch (x) {\n'
          '          case 3: x = x && g(x) ? 2 : 1; break;\n'
          '          default: { D e(2); x--; }\n        }\n      }\n'
          '    } catch (int) {\n'
          '      do { x = x || g(x); } while (x > 3);\n    }\n  }\n'
          '  return x + live;\n}\n'
          'struct S { int a; D d; S() : a(1), d(2) {} };\n'
          'int h() {\n  static S s;\n'
          '  static const int t[2][2] = {{1, 2}, {3, 4}};\n'
          '  return s.a + t[1][1];\n}\n', 'f(5) + h()')


def family_init_nested():
  return ('nested aggregates of three levels initialized with run-time '
          'values (AGG_INIT), and as a constant (C_AGG).',
          'struct P { int a[2]; };\nstruct Q { P p[2]; };\n'
          'struct R { Q q[2]; int z; };\nint g(int v) { return v + 1; }\n'
          'R gr = { { {{ {{1, 2}}, {{3, 4}} }}, {{ {{5, 6}}, {{7, 8}} }} }, '
          '5};\n'
          'int f(int x) {\n'
          '  R r = { { {{ {{1, x}}, {{g(x), 3}} }}, '
          '{{ {{5, 6}}, {{7, 8}} }} }, 4};\n'
          '  int k[2][2] = {{x, g(x)}, {3, 4}};\n'
          '  return r.z + k[1][1] + r.q[0].p[1].a[0] + gr.q[1].p[1].a[1];\n'
          '}\n', 'f(1)')


CUBE = '{{{1, 2}, {3, 4}}, {{5, 6}, {7, 8}}}'


def family_const_in_function():
  return ('a constant of 3 nested braces built inside {n} nested blocks (the '
          'nesting of the constant counts on top of the blocks).',
          'int f(int x) {\n  %s\n  return x;\n}\n' %
          nest_blocks(N, 'int a[2][2][2] = %s; x += a[1][1][1];' % CUBE),
          'f(1)')


def family_static_local_const():
  return ('a static local constant inside {n} nested blocks (the constant is '
          'sent ahead of the body, where only its own nesting counts).',
          'int f(int x) {\n  %s\n  return x;\n}\n' %
          nest_blocks(N, 'static const int a[2][2][2] = %s; '
                         'x += a[1][1][1];' % CUBE), 'f(1)')


def c_struct_chain(n):
  text = 'struct S1 { int a; };\n'
  for i in range(2, n + 1):
    text += 'struct S%d { struct S%d s; };\n' % (i, i - 1)
  return text


def family_c_init_braces():
  return ('a constant initializer with {n} nested braces (C_AGG), in C.',
          c_struct_chain(N) + 'struct S%d g = %s;\n'
          'int f(int x) { return g%s.a + x; }\n' %
          (N, '{' * N + '5' + '}' * N, '.s' * (N - 1)), 'f(1)')


def family_c_array_init():
  return ('a constant array with 6 dimensions (C_AGG), and a run-time array '
          'with 4 (AGG_INIT), in C.',
          'int cube[2][2][2][2][2][2] = %s;\n'
          'int f(int x) {\n  int k[2][2][2][2] = %s;\n'
          '  return cube[1][1][1][1][1][1] + k[1][1][1][1] + x;\n}\n' %
          ('{' * 6 + '9' + '}' * 6, '{{{{x, 2}, {3, 4}}, {{5, 6}, {7, 8}}}, '
           '{{{1, 2}, {3, 4}}, {{5, 6}, {7, 8}}}}'), 'f(1)')


C_FAMILIES = {
  'c-blocks': family_blocks, 'c-elseif': family_elseif,
  'c-for': family_for, 'c-const-in-function': family_const_in_function,
  'c-init-braces': family_c_init_braces, 'c-array-init': family_c_array_init,
}

FAMILIES = {
  'mixed': family_mixed, 'init-nested': family_init_nested,
  'const-in-function': family_const_in_function,
  'static-local-const': family_static_local_const,
  'blocks': family_blocks, 'elseif': family_elseif, 'for': family_for,
  'while': family_while, 'do': family_do, 'switch': family_switch,
  'ternary': family_ternary, 'land': family_land, 'lor': family_lor,
  'try': family_try, 'throw': family_throw, 'init-braces': family_init_braces,
  'agg-init': family_agg_init, 'dtor-locals': family_dtor_locals,
  'dtor-block': family_dtor_block, 'temporaries': family_temporaries,
  'static-locals': family_static_locals, 'member-init': family_member_init,
  'array-ctor': family_array_ctor,
}


def assemble(name, family, c_mode):
  '''(description, source for a run test, source for a negative test).'''
  desc, code, call = family()
  desc = desc.replace('{n}', str(N))
  text = ('Depth limit (M6.1d): %s  The writer counts the brackets of the '
          'stream exactly as the library does.  The run test sets '
          '--cir_max_depth to the depth of this source and must compile and '
          'run; its negative twin sets it one less and is diagnosed.' % desc)
  intro = ''.join('// %s\n' % line for line in textwrap.wrap(text, 76))
  run = intro + '#include <stdio.h>\n' + code + \
        ('int main(void) {\n  printf("%%d\\n", %s);\n  return 0;\n}\n' % call
         if c_mode else
         'int main() {\n  printf("%%d\\n", %s);\n  return 0;\n}\n' % call)
  neg = intro + code + ('int use(void) { return %s; }\n' % call if c_mode
                        else 'int use() { return %s; }\n' % call)
  return desc, run, neg


def front_end_stream(args, source, limit, c_mode):
  '''Run the front end on source; return (ecil path, output text).'''
  fd, path = tempfile.mkstemp(suffix='.ecil')
  os.close(fd)
  with tempfile.NamedTemporaryFile('w', suffix='.c' if c_mode else '.cpp',
                                   delete=False) as f:
    f.write(source.replace('#include <stdio.h>',
                           'int printf(const char *, ...);' if c_mode else
                           'extern "C" int printf(const char *, ...);'))
    src = f.name
  command = [args.cpfe_cir, '--edg_base', args.edg_base,
             '--c11' if c_mode else '--c++17', '--ecil_output=' + path]
  if limit is not None:
    command.append('--cir_max_depth=%d' % limit)
  proc = subprocess.run(command + [src], capture_output=True, text=True)
  os.unlink(src)
  return path, proc.stdout + proc.stderr


def scope_regions(args):
  '''{opcode name: (closes, opens)} from ECIL_SCOPE_REGIONS in ecil_format.h.'''
  with open(args.format_header) as f:
    text = f.read()
  block = text[text.index('#define ECIL_SCOPE_REGIONS'):]
  block = block[:block.index('\n\n')]
  return {m.group(1).upper(): (int(m.group(2)), int(m.group(3)))
          for m in re.finditer(r'X\((\w+),\s*(\d+),\s*(\d+),', block)}


def stream_depth(args, path):
  '''The most the validator counts after any record, per frame: the open
  pairs of ECIL_BRACKET_OPENERS plus the registered cleanups (a cleanup that
  is not an exit cleanup, from its CLEANUP_BODY to the close of the scope
  region that was innermost there; CLEANUP_END does not end it).'''
  text = subprocess.run([args.ecil_dump, path], capture_output=True,
                        text=True)
  if text.returncode != 0:
    sys.exit('ecil-dump rejected the stream: ' + text.stderr)
  regions = scope_regions(args)
  brackets = peak = 0
  levels = []          # the region level of each registered cleanup
  region_level = 0
  begins = []          # the kinds of the open CLEANUP_BEGINs
  for line in text.stdout.splitlines():
    if line.startswith('frame '):
      brackets = region_level = 0
      levels = []
      begins = []
      continue
    parts = line.split()
    op = parts[0] if parts else ''
    if op.endswith('_BEGIN') and op[:-6] in OPENERS:
      brackets += 1
    elif op in CLOSERS:
      brackets -= 1
    closes, opens = regions.get(op, (0, 0))
    for _ in range(closes):
      while levels and levels[-1] == region_level:
        levels.pop()
      region_level -= 1
    region_level += opens
    if op == 'CLEANUP_BEGIN':
      begins.append(int(parts[1]))
    elif op == 'CLEANUP_BODY':
      kind = begins.pop() if begins else 0
      if kind != 4 and region_level > 0:
        levels.append(region_level)
    peak = max(peak, brackets + len(levels))
  return peak


def write_drop_then_keep(args):
  '''A function over the limit is dropped and the next ones are kept.  A
  stream golden (edg-cir-ecil-dump): a dropped function with external linkage
  is an error of the library, so the program cannot be run.'''
  text = textwrap.fill(
      'Depth limit (M6.1d): a function that passes the limit is dropped, and '
      'the functions after it are kept: the counter starts again at 0 for '
      'each function (no drift).  deep nests 20 blocks (depth 21, over the '
      'limit of 10); shallow, after and main are under it and '
      'are in the stream.  A dropped function with external linkage '
      'is an error of the library, so this is a stream golden, not a run '
      'test.', 76, initial_indent='// ', subsequent_indent='// ')
  body = ('int g(int v) { return v + 1; }\n\n'
          'int deep(int x) {\n  %s\n  return x;\n}\n\n'
          'int shallow(int x) { { x = g(x); } return x; }\n\n'
          'int after(int x) {\n'
          '  if (x) { while (x > 3) { x = x - 1; } }\n  return x + 1;\n}\n\n'
          'int main() { return shallow(1) + after(5); }\n'
          % nest_blocks(20, 'x = g(x);'))
  out = os.path.join(args.out, 'writer-depth-drop-then-keep.sft.cpp')
  with open(out, 'w') as f:
    f.write(HEADER_GOLDEN.format(limit=10) + text + '\n' + body)


def default_limit(args):
  '''ECIL_MAX_DEPTH_DEFAULT from ecil_format.h (never a literal here).'''
  with open(args.format_header) as f:
    match = re.search(r'#define\s+ECIL_MAX_DEPTH_DEFAULT\s+(\d+)u', f.read())
  if match is None:
    sys.exit('ECIL_MAX_DEPTH_DEFAULT not found in ' + args.format_header)
  return int(match.group(1))


def macro_nest(n):
  '''(macro definitions, an expression of n nested blocks around "BODY").'''
  top = max(n.bit_length() - 1, 0)
  defs = '#define B1(x) { x }\n'
  for k in range(1, top + 1):
    defs += '#define B%d(x) B%d(B%d(x))\n' % (1 << k, 1 << (k - 1),
                                              1 << (k - 1))
  expr = 'BODY'
  for k in range(top + 1):
    if n & (1 << k):
      expr = 'B%d(%s)' % (1 << k, expr)
  return defs, expr


def write_default_pair(args):
  '''The run test at the library's default limit and its negative twin: a
  function with exactly D, and with D + 1, brackets (macro-generated).'''
  limit = default_limit(args)
  for kind, header, blocks in (('run', HEADER_DEFAULT_RUN, limit - 1),
                               ('negative', HEADER_DEFAULT_NEG, limit)):
    defs, expr = macro_nest(blocks)
    text = textwrap.fill(
        'Depth limit at the library default (M6.1d): a function of %d '
        'nested blocks inside its own body block, made by macros, so %d '
        'brackets are open at the deepest point.  The limit is '
        'ECIL_MAX_DEPTH_DEFAULT (%d when this was generated); the run test '
        'is exactly at it and compiles and runs, the negative twin is one '
        'over and is diagnosed.  Regenerate with gen_depth_tests.py '
        '--default when the constant changes.' %
        (blocks, blocks + 1, limit), 76, initial_indent='// ',
        subsequent_indent='// ')
    body = defs + 'int f(int x) {\n  %s\n  return x;\n}\n' % \
           expr.replace('BODY', 'x += 1;')
    if kind == 'run':
      body = '#include <stdio.h>\n' + body + \
             'int main() {\n  printf("%d\\n", f(1));\n  return 0;\n}\n'
    else:
      body += 'int use() { return f(1); }\n'
    out = os.path.join(args.out, 'writer-depth-default-%s.sft.cpp' % kind)
    with open(out, 'w') as f:
      f.write(header + text + '\n' + body)
  print('default limit %d' % limit)


def library_depth(args, path):
  '''The "maximum bracket depth" that edg-cir --stats reports, or None.'''
  proc = subprocess.run([args.edg_cir, '--stats', '--emit=cir', '-o',
                         os.devnull, path], capture_output=True, text=True)
  match = re.search(r'max(?:imum)? (?:bracket|nesting) depth\D*(\d+)',
                    proc.stdout + proc.stderr)
  return int(match.group(1)) if match else None


def main():
  ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
  ap.add_argument('--cpfe-cir', required=True)
  ap.add_argument('--ecil-dump', required=True)
  ap.add_argument('--edg-base', required=True)
  ap.add_argument('--out', default='tests/tests/cir/writer')
  ap.add_argument('--only')
  ap.add_argument('--edg-cir',
                  help='check the depth against edg-cir --stats')
  ap.add_argument('--default', action='store_true',
                  help='write only the pair at the library default')
  ap.add_argument('--format-header',
                  default='cir_src/include/edg_cir/ecil_format.h')
  args = ap.parse_args()
  if args.default:
    write_default_pair(args)
    return
  write_drop_then_keep(args)
  jobs = [(name, family, False) for name, family in FAMILIES.items()]
  jobs += [(name, family, True) for name, family in C_FAMILIES.items()]
  for name, family, c_mode in jobs:
    if args.only and name != args.only:
      continue
    desc, run, neg = assemble(name, family, c_mode)
    path, text = front_end_stream(args, run, None, c_mode)
    depth = stream_depth(args, path)
    if args.edg_cir:
      reported = library_depth(args, path)
      if reported != depth:
        sys.exit('%s: the dump gives depth %d, edg-cir --stats gives %s' %
                 (name, depth, reported))
    os.unlink(path)
    # The twin one below the limit must drop the function or variable.
    p0, t0 = front_end_stream(args, run, depth - 1, c_mode)
    if 'cir_max_depth' not in t0:
      sys.exit('%s: no diagnosis at depth %d' % (name, depth - 1))
    os.unlink(p0)
    p1, t1 = front_end_stream(args, run, depth, c_mode)
    if 'cir_max_depth' in t1:
      sys.exit('%s: diagnosed at depth %d' % (name, depth))
    os.unlink(p1)
    ext = 'c' if c_mode else 'cpp'
    for kind, header, body, limit in (
        ('run', HEADER_RUN_C if c_mode else HEADER_RUN, run, depth),
        ('negative', HEADER_NEG_C if c_mode else HEADER_NEG, neg,
         depth - 1)):
      out = os.path.join(args.out, 'writer-depth-%s-%s.sft.%s' %
                         (name, kind, ext))
      with open(out, 'w') as f:
        f.write(header.format(limit=limit) + body)
    print('%-20s depth %d' % (name, depth))


if __name__ == '__main__':
  main()
