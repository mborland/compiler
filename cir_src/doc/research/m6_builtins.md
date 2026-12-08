# M6.2 measurements: builtins, FORTIFY, throw scopes, link errors

The record of what M6.2 measured, kept because the session notes are
deleted when the next session is planned. Measured against the LLVM pin
`2d6f180e7dbad81db52f5163a34502c1b8058012` (the `cir-env` image, Fedora
43: gcc and g++ 15.3.1, clang and clang++ 21.1.8, the pinned `clang
-fclangir` 24git, glibc 2.42), on clang4, 2026-12-07. Section 5 of
`project.md` lists what to measure again at a pin bump; the numbers below
are the baseline for that.

## 1. S2: `__builtin_object_size`

Source: a probe of 55 rows (local array; first, middle, last and nested
member arrays; global array and struct; `malloc(n)`, `malloc(24)`,
`malloc(sizeof S)`; a pointer parameter; the same with a null argument;
null), each with `+8`, `+n`, `&a[n]` and `&a[40]` where they apply. Per
row, static and dynamic, types 0 to 3: 8 numbers. Compilers: gcc and g++,
clang and clang++ 21, the pinned `clang -fclangir` (C and C++), the pin
without `-fclangir`; at -O0 and -O2. Every binary ran and printed its
table.

- **Agreement.** g++ equals gcc and clang++ equals clang. `-fclangir`
  equals clang 21 equals the pin without `-fclangir`, in all 55 rows at
  both levels. The CIR path gets its answers as classic clang does: the
  AST evaluator folds what it can, subobject answers included, and only
  the rest becomes `cir.objsize` and then `llvm.objectsize`.
- **What `cir.objsize` alone gives** (the library has no AST evaluator).
  The pointer was hidden from the evaluator with `(flag ? p : p)`. Clang
  21 and `-fclangir` agree again at both levels.
  - Types 0 and 2 equal the front end's answer in every shape with a
    known object (40, 24, 21, 32, 12 ...), at -O0 and -O2.
  - Type 3 is 0 for every pointer the evaluator did not fold: both
    CodeGens emit the constant for type 3, `cir.objsize` has no such
    mode. Type 1 is the whole-object maximum (40 for `s.a`, 24 for
    `s.m`, 21 for `s.m+3`, 12 for `s.tail`).
  - `malloc(24)` is known at -O2 only (24 24 24 0; unknown at -O0, as
    classic clang). A dynamic `malloc(n)` is 48 at -O2, unknown at -O0.
    A pointer parameter is unknown (-1 -1 0 0) at both levels.
  - Dynamic with a variable offset (`a+n`, `&a[n]`, `garr+n`, `s.m+n`):
    37, 37, 37, 0 and 21 21 21 0 for types 0 to 2, at both levels; static
    gives -1 -1 0 0. Null gives -1 -1 0 0, static and dynamic.
- **Where gcc and clang disagree** (clang's answers are the reference).
  At -O0 gcc gives -1 for type 1 and 0 for type 3 on a pointer plus a
  constant into a known object (`a+8`: gcc 32 -1 32 0, clang 32 32 32
  32), on `malloc(S)->member` and a parameter's `ps->m`, and on a dynamic
  `&a[n]`. At -O2 gcc is more precise for a variable offset (`a+n`,
  `garr+n`, `malloc(24)+n`: 40, 40, 24 where clang says -1), and gives
  24 for a `malloc(24)` type 3 and 48 for a dynamic `malloc(n)` type 3
  where clang gives 0; gcc gives 21 for `s.m+3` type 3 where clang gives
  7 (gcc over-estimates a minimum). C and C++ do not differ in either
  compiler.
- **O3's shapes (M6.2b).** Clang's front end folds, and `cir.objsize`
  cannot, one family: a member array, an element of one, or a constant
  offset into one, for type 1 and type 3, and type 3 of any pointer into
  an object. Type 1 of `s.a`, `s.m`, `ps->m+3` is 16, 10, 7 in clang (the
  member's size minus the offset); the library gives the whole-object
  bound (40, 24, 32) for a known object and -1 for a parameter. Type 3
  folds to 40 for `&a`, 16 for `s.a`, 7 for `s.m+3`, 12 for the last
  member array `s.tail` (type 1 of it is -1, the flexible-array rule);
  the library gives 0. The library's difference always points the safe
  way (a larger maximum, a smaller minimum), so "never under-estimate a
  maximum, never over-estimate a minimum" holds without O3; O3 only
  recovers protection. glibc's string wrappers use type 1 at levels 2 and
  3, so a `strcpy` past a member array but inside the object aborts under
  gcc and clang and not here (the F1 case 19 of section 2).
- **Dead block.** A `cir.objsize` (max, nullunknown, dynamic; and min)
  and a `cir.is_constant` after `cir.trap` (a block with no
  predecessors): `clang -fclangir` at -O0, -O1 and -O2 builds an object;
  the LLVM has the `llvm.objectsize` and `llvm.is.constant` calls in the
  unreachable block. `llc` at -O0 and -O2 on the same shape written by
  hand, once with the entry ending in `unreachable` and once branching to
  the block, succeeds: the intrinsics in an unreachable block are not
  selected, there is no abort. The library's lit test
  `object-size-dead-block` covers the same shape through `--emit=obj`.
- **Row consequence.** `builtins.object_size` is `partial`: types 0 and 2
  and the dynamic forms agree with clang; types 1 and 3 of member arrays
  do not until O3 lands.

## 2. S3: FORTIFY as glibc 2.42 writes it

Source: the 28 fortified headers, preprocessed with `gcc` and `g++ -O2
-D_FORTIFY_SOURCE={0,1,2,3} -E`, and 23 run cases through gcc, g++ and
clang 21.

- **Builtins the wrappers use** (above level 0). C:
  `__builtin___{memcpy,memmove,memset,snprintf,sprintf,stpcpy,stpncpy,
  strcat,strcpy,strncat,strncpy,vsnprintf,vsprintf}_chk`. C++ adds
  `__builtin___mempcpy_chk` and the glibc C++ overloads
  `__builtin_{index,rindex,strchr,strrchr,strpbrk,strstr,memchr}`. All are
  in the writer's libc builtin name list.
- **`__builtin_object_size`:** 245 uses at levels 1 and 2 in C (272 in
  C++); at level 3 the same uses are `__builtin_dynamic_object_size`.
  `memcpy`, `memmove`, `memset`, `bcopy`, `bzero`, `explicit_bzero`,
  `fread`, `pread`, `read`, `recv` and the `wmem*` functions use type 0
  (50 uses). Everything else (the `str*`, `stp*`, the printf family, the
  `wcs*`, `getcwd`, `readlink`, `realpath` ...) uses type 0 at level 1 and
  type 1 at levels 2 and 3 (195 uses).
- **`__builtin_constant_p`:** 160 uses in C (187 in C++) in 37 (44)
  wrapper bodies, as `constant_p(len) && ...` conditions that select the
  checked call, and `constant_p(__builtin_object_size(...))` in the alias
  wrappers. The writer answers 0, so the alias wrappers take the `__X_chk`
  run-time path. At level 2 in C the operand classes of its 162 uses are
  73 plain parameters, 76 that contain an object-size call (which gives
  0) and 12 divisions by `sizeof`; the payoff of answering them is glibc's
  fast path, a performance matter with no row.
- **`__builtin_va_arg_pack`:** 16 uses in C (23 in C++) in 12 wrappers at
  level 2: `dprintf fprintf fwprintf mq_open open openat printf snprintf
  sprintf swprintf syslog wprintf` (C++ adds `open64 openat64 asprintf
  __asprintf obstack_printf`); level 1 has 7. `__builtin_va_arg_pack_len`
  has 10 uses (16 in C++) in `open`, `openat` and `mq_open` and their 64
  forms; they select the `__*_too_many_args` and `__*_missing_mode`
  errors, 6 `__attribute__((error))` declarations in C (10 in C++).
  `__warnattr` has 34 uses in C (38 in C++): the `__X_chk_warn`
  redeclarations, reachable only when `constant_p` is true.
- **Alias wrappers** (a gnu_inline body that calls `__X_alias`, which is
  `__asm__("" "X")`, a call of its own symbol): 46 names in C (53 in C++):
  `confstr fgets fgetws fread getcwd gethostname getgroups mbstowcs
  open openat poll pread read readlink realpath recv recvfrom swprintf
  wcstombs wmemcpy` and others of the same kind. They stay declarations.
  75 always_inline gnu_inline wrapper bodies exist at level 2 and 3 in C
  (65 at level 1; 102 in C++).
- **The gcc bar, per level** (23 run cases at -O2, one process each;
  clang 21 gives the same table). Level 0: nothing aborts. Level 1:
  overflowing `memcpy` (variable and constant length), `memset`, `strcpy`,
  `strncpy`, `strcat`, `stpcpy`, `sprintf`, `snprintf` with a length above
  the object, `memset` past the last member array and `memmove` abort.
  Level 2 adds a `strcpy` past a member array that stays inside the object
  (type 1). Level 3 adds a heap overflow whose size is known only at run
  time (the dynamic form). In-bounds calls and a `memcpy` past a member
  array inside the object never abort.
- **Which wrappers each theme covers.** The 13 plain `__builtin___*_chk`
  forwards (`memcpy memmove memset stpcpy stpncpy strcat strcpy strncat
  strncpy bcopy bzero`, C++ `mempcpy`) and `vsnprintf vsprintf` need
  `object_size` only (theme F, landed). The 12 or 13 `va_arg_pack`
  wrappers are theme V (M6.2b).
- **The three gaps of `hardening.fortify`** (partial since M6.2, planned
  M6.2b; the tests `hardening-fortify-mem-str`, `hardening-fortify-alias`
  and `hardening-fortify-alias-gap` pin them):
  1. Type 1 of a member array at levels 2 and 3: `cir.objsize` has no
     subobject, and glibc asks inside its own wrapper, where the
     front-end fold of section 1 is out of reach.
  2. The printf family (`sprintf`, `snprintf`, `printf` ...): their
     wrappers use `__va_arg_pack`, which has no mapping, so the
     wrapper bodies are dropped (silently: they are in a system header, so
     there is no warning) and an overflowing call is not checked (M6.2b,
     section 6).
  3. The alias wrappers: in-bounds calls of 15 of them run (`read pread
     fgets fread getcwd gethostname readlink realpath confstr mbstowcs
     wcstombs recv poll wmemcpy wcscpy`), but an overflow aborts under
     gcc and clang for all and under CIR (both configurations, levels 2
     and 3) only for `fread`, `fgets` and `recv`; `read`, `getcwd`,
     `gethostname`, `readlink` and `mbstowcs` do not abort.
- **A library fix F1 found.** At -O2 LLVM turned calls of `memcpy`,
  `memmove` and `memset` into intrinsics by name before the always_inline
  fortify wrapper was inlined, so no `__memcpy_chk` ran. A kept
  inline-only body that is always_inline (glibc's fortify wrappers are
  always_inline gnu_inline) now gets the `nobuiltin` function attribute (a
  direct call takes its callee's), which is clang's rule for its inline
  builtins. A plain extern inline function such as `atoi` or `tolower`
  keeps its body without the attribute (lit test `inline-only-nobuiltin`).
  Before the R2 round the attribute was set on every kept inline-only body.

## 3. TS: a run of throws in one block

Source: the `x_throw_seq N` kind of `scripts/ecil-stress-gen.py` (N
groups `FULLEXPR_BEGIN THROW_BEGIN .. THROW_END FULLEXPR_END` in one
block, C++ exception header; the counted depth stays 2) through
`scripts/depth-curves.py box` on clang4: one physical core, 24 GiB cap, no
network, `nice -n 10`, `--emit=obj -O0`, 3 runs per point, minimum wall
time.

| N | wall s | lower s | RSS MiB |
| ---: | ---: | ---: | ---: |
| 1,024 | 0.05 | 0.031 | 52 |
| 2,048 | 0.10 | 0.065 | 58 |
| 4,096 (the cap) | 0.25 | 0.142 | 67 |
| 8,192 | 0.45 | 0.330 | 88 |
| 16,384 | 1.35 | 1.115 | 130 |
| 32,768 | 10.42 | 9.936 | 223 |

Ratio per doubling: 2.0, 2.5, 1.8, 3.0, 7.7.

Reading: linear up to the cap, then steeper than quadratic, all of it in
the CIR-to-LLVM lowering (`lower`: 1.1 s at 16,384, 11.5 s at 32,768 in a
second run); decode, emit, verify and the CIR passes stay linear and
under 0.2 s. Each throw gets its own free-the-exception cleanup
(`materialize_throws`), so N cleanup scopes with exception edges sit in
one function. About 1 MB of stream (30,000 throws) costs about 10 s, 2 MB
about 100 s. The cost is in the upstream lowering (the family of SEC-D3-2),
not in the validator or the emitter. A fix is a per-function budget on
cleanup scopes or throws (M6.1e, with the writer mirror) or one shared
cleanup for sequential throws of a block (an emitter change, a shape
different from clang's). It belongs to the register as slow compilation of
hostile input with no preemption (decision 66).

## 4. LE: the 27 link-error tests

Source: cir-config's re-run of the 27 corpus tests (21 C, 6 C++) from a
scratch test home, at the corpus's -O0 and again with -O2 added. Every
one calls an undefined function in code the optimizer is meant to delete
(`link_error`; `link_failure` in `builtin-noret-1` and `-2`; mangled
`_Z10link_errorv` in three C++ tests, `_Z2fnv` in
`gnu-inline-global-redecl`, `_Z8ext_funci` in `declared_type02`). Two C
tests (`pr27302`, `pr27302-2`) are run tests, so the link error shows as
FAIL(COMPILE).

Classes, with the counts of cir-config's table:
- **(a) 23** tests that gcc's front end folds by constant folding even at
  -O0: libm builtins of constant arguments (`pow`, `exp`, `atan`,
  `copysign`, `fmod`, `frexp`, `modf`, `logb`, `roundeven`, `sin`),
  comparison builtins (`isgreater`, `isless` ...), integer and
  address-comparison identities, `__builtin_constant_p` of constants.
- **(b) 2** that need `__builtin_constant_p` to answer 1 where the writer
  answers 0: `__builtin_constant_p(__builtin_fma(1.0, 1.0, 1.0))` in
  `builtin-math-8` (shared with (a)) and an address constant in the C++
  `tree-ssa/builtin1`.
- **(c) 4** of another kind: `builtin-noret-1` and `-2` (code after
  `abort`, `exit`, `_exit` and `_Exit` is dead in gcc at every level and
  kept at -O0), `declared_type02` (passes the address of an undefined
  function to an unused parameter; g++ -O0 fails to link it too) and
  `gnu-inline-global-redecl` (a gnu_inline function with a later plain
  `extern` redeclaration: no body at -O0).

At -O2, 19 of the 27 pass (the LLVM optimizer folds them); 8 still fail:
`builtin-frexp-1`, `builtin-logb-1`, `builtin-math-4` (the writer drops
`main` for the unmapped `__builtin_gammaf_r`), `builtin-math-8`,
`builtin-modf-1`, `builtin-sin-mpfr-1` (LLVM folds with the host libm and
misses the correctly rounded last bit, probably), `pr27302-2` (the
signed-overflow comparison family, probably the missing `nsw`) and
`tree-ssa/builtin1`.

Summary: the 27 tests are one idiom, and they fail at -O0 by construction,
not by a defect of a builtin. The first lever is the corpus: pass the
`dg-options` -O2 of the 5 tests that name it and compare gcc's torture
tests at -O2 as well. The residue is folds of `frexp`, `modf`, `logb` and
`sin` for constant arguments, the signed-overflow family,
`__builtin_constant_p` of a constant `fma` and of an address constant, the
unmapped `gamma_r` builtins, the noreturn-builtin dead code (the writer
could stop emitting code after a call that cannot return) and the
gnu_inline redeclaration. A front-end constant folder for libm and
comparison builtins would clear class (a) at every level; it is a larger
item than M6.2 and stays triage. None of the 27 is blocked by themes O,
A, L, N or P.

## 5. Theme X spike: the cheap GNU builtins

Source: cir-config's probes with the pinned `clang -fclangir` at -O0 and
-O2, linked against the image's glibc and run, with `-emit-cir` and
`-emit-llvm` checked to show that the CIR path was taken.

| builtin | CIR op at the pin | LLVM at -O2 |
| --- | --- | --- |
| `__builtin_prefetch(p[, rw[, loc]])` | `cir.prefetch read or write locality(N)` (defaults read, 3) | `llvm.prefetch.p0(p, rw, loc, 1)` |
| `__builtin___clear_cache(a, b)` | `cir.clear_cache %a, %b` | `llvm.clear_cache.p0` |
| `__builtin_return_address(n)` | `cir.return_address(%level : u32)` | `llvm.returnaddress.p0(i32 n)` |
| `__builtin_frame_address(n)` | `cir.frame_address(%level) : !cir.ptr<!u8i>` | `llvm.frameaddress.p0(i32 n)` |
| `__builtin_assume_aligned(p, a[, off])` | no op: `cir.assume %true align(p, a[, off])`, the result is p | `llvm.assume(i1 true) ["align"(p, a)]` |
| `__builtin_powi`, `powif`, `powil` | `cir.call_llvm_intrinsic "powi" %x, %n : (T, s32) -> T`, T double, float, `long_double<f80>` | `llvm.powi` |

All lowered and ran (return code 0; the return address is non-null at
levels 0, 1 and 2; `powi` gave 1024, 27 and 1024 on the probe values).
Levels 1 and 2 were reached through noinline chains; at -O2 the callers'
frames are not guaranteed to keep a frame pointer (as with gcc), and the
run was fine. The pinned clang warns `-Wframe-address` for a non-zero
level. `assume_aligned` stayed a writer-side identity (the writer drops
the assumption); the library has no id for it.

- **The frame level bound.** Clang's Sema requires the argument of
  `__builtin_return_address` and `__builtin_frame_address` to be a constant
  in 0..0xFFFF (`SemaChecking.cpp:3846-3862`); CIRGen builds a `u32`
  constant (`CIRGenBuiltin.cpp:2524-2543`), and the lowering is
  `llvm.returnaddress` and `llvm.frameaddress` (`LowerToLLVM.cpp:2601-2619`,
  an `i32` operand). x86 lowers `frameaddress(N)` as the frame register
  followed by N dependent loads, and `returnaddress(N > 0)` as
  `frameaddress(N)` plus the slot size and one load, so the cost is one
  load per level and the walk assumes a frame pointer in every frame;
  LLVM sets no bound. Clang's own limit is 65,535 and gcc has none, but
  ECIL's `ECIL_FRAME_LEVEL_MAX` is 255 (SEC-I1-5, see below); a larger
  constant is a writer diagnosis and an emitter format error.
- **Why 255: the cost of the level** (R2's finding SEC-I1-5, measured
  after it). A stream of N calls `sink(__builtin_frame_address(L))` in one
  function, N = 16,000 (about 200 KB of stream; 13 bytes a call at L of
  128 and above, 12 below), `edg-cir --emit=obj` on one pinned core:

  | level | stream | -O0 wall s | -O0 RSS MiB | -O2 wall s |
  | ---: | ---: | ---: | ---: | ---: |
  | 0 | 192 KB | 0.46 | 98 | 0.82 |
  | 8 | 192 KB | 1.23 | 145 | 0.84 |
  | 16 | 192 KB | 2.27 | 195 | 0.83 |
  | 32 | 192 KB | 4.43 | 288 | 0.93 |
  | 64 | 192 KB | 8.03 | 475 | 0.87 |
  | 128 | 203 KB | 15.7 | 851 | 0.86 |
  | 255 | 203 KB | 30.5 | 1,597 | 0.86 |

  The -O0 cost is linear in the level (about 0.12 s per level at 200 KB:
  one load per level for each call, in the x86 lowering of
  `frameaddress`) and linear in the calls (N = 1,000: 0.33 s; 4,000:
  2.6 s; 16,000: 30 s at level 255, so growth in N is above linear). -O2
  folds nothing but costs the same at every level. Clang -O0 on the same
  C source costs the same (255: 34 s, 1.6 GB; its Sema allows 65,535, and
  4,000 calls at that level took 10.6 s and 19 GB in both compilers). So
  the cost is LLVM's; 255 keeps a 200 KB stream at about 30 s and 1.6 GB,
  and 32 would keep it at 4.4 s and 0.3 GB.
- **`__builtin_setjmp` and `__builtin_longjmp` stay unsupported.** The
  eight corpus tests (`pr26983`, `setjmp-2`, `-3`, `-4` and the four of
  `stackalign`) were compiled with the pinned clang with and without
  `-fclangir`. Six are rejected by default by Sema before CIR (an
  incompatible `jmp_buf` pointer that gcc takes as a warning); with
  `-Wno-incompatible-pointer-types` all eight pass at -O0, and at -O2
  `setjmp-3`, `setjmp-4`, `stackalign/setjmp-3` and `stackalign/setjmp-4`
  abort (134) or hang. The CIR path (`cir.eh.setjmp`, `eh.longjmp`) gives
  exactly what the same clang gives without `-fclangir`, so ids for them
  would pass all eight at -O0 and four at -O2 whatever the library did.
  Reason not examined further: clang's `__builtin_setjmp` does not
  preserve across the longjmp at -O2 what gcc's does.

## 6. Inputs for M6.2b

### 6.1 P-4: the compact volatile form (cir-writer's note P0)

The four corpus tests `pr88598-1`, `-2`, `-4` and `-5` are vector tests
(`volatile v4si x1 = {...}`) and also fail for "a vector type"; ECIL
vectors are opaque until M6.G. They cannot be P1's acceptance tests. The
scalar regression is `p4-volatile-init.cpp`.

A flag cannot carry it: `INIT_CONST`, `INIT_ZERO`, `ZERO_BYTES(n)` and
`INIT_ZERO_BASE` have no flags operand, and an arity change is not
additive; only `AGG_INIT_BEGIN` has one. The design is one new 1.4 item,
a prefix opcode `VOLATILE_NEXT` (no operands, suggested 0xAA, minor 4):
it must be followed by `INIT_CONST`, `INIT_ZERO`, `ZERO_BYTES`,
`INIT_ZERO_BASE` or `AGG_INIT_BEGIN` (two in a row, or anything else, is a
format error). The next record performs its writes as volatile accesses;
before `AGG_INIT_BEGIN` it holds for every write of the block up to its
`AGG_INIT_END`. A 1.3 reader rejects the opcode. A block that mixes
volatile and plain members is made volatile as a whole.

Warning sites in `src/ecil_code.c` at `cd6d8023fe` (the callers of
`warn_volatile_init`) and what the writer sends today:
1. `begin_dynamic_aggregate`: a partially initialized aggregate with
   volatile parts (`= {}`, `{1}`): `AGG_INIT_BEGIN(t, ZERO_FILL)`.
2. `volatile_aggregate_to_walker`: more than `VOLATILE_LEAF_CAP` (256)
   volatile leaves: `INIT_CONST` of the whole constant.
3. The same function: a volatile union, member pointer, vector, complex or
   bit-precise element: `INIT_CONST`.
4. `warn_volatile_dest`: zero-initialization of a volatile aggregate:
   `INIT_ZERO` or `ZERO_BYTES(n)`.
5. `warn_volatile_dest`: a character array initialized by a string:
   `INIT_CONST` of `C_STRING`, or `AGG_SEL` and char stores.
6. `warn_volatile_whole`: a whole-object store (a class copy
   `volatile S s2 = s1`, a member function pointer): `STORE(INIT)` without
   the volatile flag. This needs no new item: `STORE` already carries
   `ECIL_ACCESS_VOLATILE` and the library passes it to `cir.copy` and
   `cir.store`; the writer only has to set it for class and member-pointer
   destinations.
7. `emit_agg_leaf_constant`: a volatile non-scalar element of a constant
   aggregate: `AGG_SEL` and `INIT_CONST`.
8. A member aggregate over 256 volatile leaves or with non-scalar
   elements: `INIT_CONST` sources.
Silent today, to audit: the zero before a constructor of a volatile class
(the callers of `emit_zero_object` and `emit_zero_data_size` under
`ctor_needs_zeroing`, and `INIT_ZERO_BASE`).

Library side: at the pin `cir.store`, `cir.load` and `cir.copy` have
`is_volatile` (`cir.copy` lowers to `llvm.memcpy` with the volatile flag);
`cir.libc.memcpy` and `cir.libc.memset` have none. So `INIT_CONST` passes
the flag to `store_value` (over 256 bytes the copy from a private
constant global becomes `cir.copy volatile`); `INIT_ZERO` stores the null
value volatile up to 16 bytes, then `cir.copy volatile` from a private
zeroinitializer global, or a loop of volatile stores above 64 KB to bound
rodata; `ZERO_BYTES` and `INIT_ZERO_BASE` do the same over n bytes;
`AGG_INIT_BEGIN` sets a frame flag that `agg_record` hands to the leaf
stores and the zero fill. Lit tests at -O0 and -O2 count `store volatile`
and volatile memcpy in `--emit=llvm`.

Writer side: send the prefix at sites 1 to 5, 7, 8 and the silent
zeroings when the destination has a volatile part; set the STORE flag for
site 6; the warnings and the 256-leaf cliff go. Tests: `p4-volatile-init`
as an -O2 run test with the stores counted, one run test and one lit test
per site, the warning tests rewritten to what still warns (vectors,
complex, bit-precise). Row `c89.volatile_init` becomes `yes` only if no
shape still warns; vectors keep it `partial` until M6.G. Size: about 5
slices (the contract S, the library M, the writer M).

### 6.2 Theme V: the W assessment (cir-writer's note X2, item 3)

W is the fallback for `__builtin_va_arg_pack`: the writer expands a call
of a variadic always_inline wrapper whose body is one `return` of a call
(or one expression statement) whose last argument is
`__builtin_va_arg_pack()`, and replaces `__builtin_va_arg_pack_len()` by
the count. Today the wrapper's body is dropped and the call goes to the
real function (`sprintf`): programs compile and link without the check.

- **Covered** (single statement): at level 2 in C `sprintf snprintf
  fprintf printf dprintf wprintf fwprintf` and `syslog` (8 of 12); at level
  1 `sprintf snprintf syslog` (3 of 7); the C++ extras `asprintf
  __asprintf obstack_printf`.
- **Not covered** (several statements): `open`, `openat`, `mq_open` and
  the 64 forms (`if (pack_len > 1) too_many_args(); if (constant_p(oflag))
  ...`), and `swprintf`.
- **Corpus tests:** `torture/pr86505` yes (nested expansion, rc 4);
  `torture/pr80122` no (three wrappers with a local and chained calls);
  `torture/pr70123` no (inline asm, M6.G); `va-arg-pack-len-1` (C and
  C++) no (needs dead-code removal of an `error` call); C++
  `ext/va-arg-pack-1` no (two returns).
- **FORTIFY cases W covers:** `sprintf` and `snprintf` over and in bounds
  (cases 14 to 17 of section 2); `open` without a mode no.
- **How:** the front end frees a function's IL when the function is
  written, so a call site cannot walk the wrapper's body. The writer
  captures the wrapper's records into a side buffer while it writes the
  definition and replays them at a call site: each named parameter becomes
  a fresh local initialized by the argument (`sprintf` uses `__s` twice),
  local ids are remapped, the pack marker is replaced by the call's
  remaining operands (CALL's nargs and variadic types adjusted), `pack_len`
  by a CONST_INT, nested wrappers are expanded recursively, and what
  cannot be expanded is diagnosed (a call through a pointer, a body that
  is not a single return, a wrapper defined after the call).
- **Size:** about 3 writer slices: capture and replay with the marker, the
  length and the id remapping; the call-site binding, evaluation order,
  nesting and diagnoses (the `writer-va-arg-pack-drop` test becomes a
  positive golden); tests (the F1 `sprintf` and `snprintf` abort at -O2,
  `pr86505`, run tests against gcc), documents and the row. No ECIL item,
  no library change: the expansion happens before the stream.

### 6.3 Theme P0 and the rest

Section 6.1 is the P0 design in full (the one-page condensed form). The
other M6.2b items that these measurements feed are O3 (type 1 and type 3
of member arrays, section 1) and the printf family (section 6.2).
