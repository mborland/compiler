# EDG ClangIR back end — project state (the living handoff)

This is the one document to read before working on the ClangIR (CIR) back
end. The binding requirements are in `brief.md`; this file is how the
project meets them. It replaces the session handoffs, which are archived
unchanged in `archive/` (historical, not required reading). Keep this file
current: each gate replaces §0 and §9 and updates §2 to §8. Do not append
history; git keeps it.

Tags: `H1`–`H4` cite the archived handoffs (`archive/handoff.md` …
`handoff_4.md`); "user" marks a user decision with its date.

## 0. State

**Branch** `cir`. Sessions never push it; the user's fork has `origin/cir`
at `dfa64056fa` (2026-12-07). Since 2026-12-07 it has its own git
worktree, `/Users/mattborland/Documents/compiler/.tmp/agent-cir`
(decision 65). The main checkout and the other worktrees
(`.tmp/agent-fix252`, where `cir` lived until M6.1d, and the
`.tmp/agent-pr*` ones) belong to other sessions: never touch them, and
never switch branches in the `cir` worktree. `main` is 102 commits past
the rebase point `cc408045d4` and has neither GH #525 nor GH #536; its
`il_def.h` changed (two "(IL CHANGE)" commits), so the next rebase needs
writer work. Run `git worktree list` first, and do not leave work
uncommitted or unstaged longer than needed (uncommitted edits were lost
on 2026-11-12, when the shared worktree was switched away and back).

| Gate | Commit | What it added |
| --- | --- | --- |
| R, M0, M1, M2 | `4afcc43a2c` `e20b6cbafd` `7ec98bca47` `9f45e8fc85` | Design and ECIL format; `BACK_END_TYPE`; cpfe-cir, writer and library skeleton; a C subset runs |
| M2.1, M3a, M3 | `70c0ac1300` `ae35b026f4` `9d442187de` | Refactors; the ECIL 1.0 C++ contract; core C++ |
| M3.1, M4a, M4 | `1075681800` `5d408774ba` `777b8afa0e` | Re-look items (ECIL 1.1); the ECIL 1.2 contract; virtual functions, RTTI, EH, member pointers |
| M4.1, M5p, M5a, M5 | `8c230eb5ee` `119d44a89b` `8f2ff27d96` `47f83f5db1` | -O plumbing; pin 2d6f180e; the ECIL 1.3 contract and C API 2; lazy emission, optimization facts, chunked lowering, writer speed |
| (answers) | `89c82d56e7` | The user's answers to H4 §8 |
| M5.1-docs, M5.1a, M5.1b, M5.1 | `f975af6b9d` `fed47acbbb` `ac210ca02b` `c9a459a718` | This document set; clang4 and the re-derived baselines; attr-diff facts, the -O0 always_inline inliner, the mangler and `__has_builtin` (ungated), CWG2387 under CIR; the size-based chunk decision, the guard-worker exit fix, the milestone gate |
| M6.0 | `e06b3419a0` | The M6 plan (§6); the support table `support/` (305 rows); the security model and audit schedule `security.md`; the §8 answers (decisions 51–56) |
| M6.R | `70b1a2e326` | The rebase onto `main` `cc408045d4`; main's image namespace and expectation inheritance for CIR; the CIR Changes entries as pending files; the re-derived baselines `m6r-base-*` |
| M6.1a | `40c1a4a04a` | The clang4 sandbox for the auditor and its guard; SEC-1 on Mythos and the findings register; the feature probes, negative tests and the libstdc++ header sweep (0 `unverified`); the `support-sweep` gate step; diagnoses for `__builtin_alloca_with_align` above 16 bytes, the array-of-class copy and `--set_flag=coroutines`; fixes for `__thread` TLS, designated bases, the parameter-63 nonnull and `C_STRING` element widths |
| (M6.1b plan), (P-7) | `8682542199` `b1c6c60d7c` `20c0f60e98` | The M6.1b plan and doc tidy; the cherry-pick of GH #525 (P-7, the user's fix on `fix/525`); its probe and docs |
| M6.1b | `82c454e70b` | SEC-1 triaged and the Mythos delta review `delta-m61a` (SEC-D1-1 to -4); the ECIL validator hardened inside 1.3 (expansion and slot budgets, layout and type rules, linear bracket walks, `max_depth`; `ecil_format.md` §13.1) with matching writer diagnoses; P-1 loud, P-4 and P-5 fixed (volatile initialization, array-of-class copies), P-8 (weak structors) and W4 (extern-template members) fixed; hooks gated, `-z nodelete`; lit in the gate; the UBSan preset; the fuzz harness (4 clean F-format core-hours); the pin inventory |
| (M6.1c plan) | `494414dfd5` | The M6.1c plan, written on 2026-11-13; the handoff tidy (the finished §6 rows shortened, the M6.1b plan and scratch deleted) |
| (GH #536), M6.1c | `b822310afb` `27fd29d4c6` | The user's fix for SEC-D1-2, cherry-picked. `_Float16`, `bfloat16` and `_Float128` constants and the suffixed `inf`/`nan`/`huge_val` builtins encoded; the `FBITS` rule; the ABI against g++ and clang (12 mixed-TU cases); 71 of 120 libstdc++ headers `yes`; the Mythos delta review `delta-m61b` and its fixes (SEC-D2-1 to -6: the constant-leaves and vtable-group budgets with writer mirrors); P-14 fixed; front-end defects P-9 to P-13 reported; the depth theme split off to M6.1d |
| (M6.1d plan) | `ac97af438e` | The M6.1d plan, written on 2026-11-27, with the answers of decision 63; the handoff tidy (the M6.1c plan, scratch and review snapshots deleted) |
| M6.1d | `171fe849bf` (docs follow-up `dfa64056fa`) | The nesting limit: a default of 4,096 on the counted depth (brackets, THROW, registered cleanups) by decisions 63 and 64, with its override (`--cir_max_depth`, `edg-cir --max-depth`, C API 3), exact in the writer; no scope for an empty block, sentinel ops, the library's array lowering, non-recursive destruction, a CIRSimplify guard; P-15 (chain slicing, zero-tail trim) and the over-aligned globals (P-16, P-19, P-20) fixed; W1 to W5; T1 to T3; the Mythos closure audit `close-m61d` (SEC-D3-1, -3, -4, -5 fixed; SEC-D3-2 to M6.1e) |
| (M6.1e plan) | `cd6d8023fe` | The M6.1e plan (`plans/`), written on 2026-12-07, with the answers of decision 65 (the exit budget; Mythos only in the windows M6.S2, M6.S3 and M6.12; the `cir` worktree); the handoff tidy (the M6.1d plan, scratch, review snapshots and patch copies deleted) |
| (features first) | (the commit that adds this row) | Decision 66 (user, 2026-12-07): the roadmap is re-ordered to raise the three headline numbers first (§6); M6.1e is shelved as the hardening session before the first Mythos window; a high finding that is only slow compilation of hostile input no longer preempts |
| (M6.2 plan) | (the commit that adds this row) | The M6.2 plan (`plans/M6.2-builtins.md`), written on 2026-12-07, with the answers of decision 67 (`__builtin_va_arg_pack` by a spike, the cheap GNU builtins and P-4's compact form below the cut line); P-21, the throw-scope measurement and the tooling items T2 and T3 struck from the shelved M6.1e plan |
| M6.2 | (the commit that adds this row) | ECIL 1.4 opens, additive, with builtin ids only (C API stays 3; `ecil_format.md` §14): the `ECIL_BUILTINS` table with a minor gate and an `nargs` check; `__builtin_object_size` and `__builtin_dynamic_object_size` to `llvm.objectsize` (id 18), `__builtin_alloca_with_align` with its alignment (19), prefetch, `__builtin___clear_cache`, return and frame address (level at most 255) and `powi` (22 to 26); `__builtin_constant_p` answered by the writer; the suffixed libm builtins of the extended floating types; the cheap GNU builtins of decision 67; the placement-new class operand (Boost container); the CAST bitcast rule; FORTIFY `partial` (`mem*`/`str*` abort at levels 1 to 3; three gaps, `security.md` §4); P-21 fixed; the throw-scope measurement (P-22); T1 to T4; cir-review R1 to R3 (SEC-I1-1 to -6). M6.2b split off (decision 59): `__builtin_va_arg_pack`, the constant_p left to the optimizer, the subobject object sizes |

M6.R rebased every commit above onto `main` and ended each subject with
` []` (main's commit policy; user, 2026-11-07), so their hashes changed.
The pre-rebase history is the local branch `cir-pre-m6r`; older documents
and the archive cite its hashes, and `git range-diff
43e10b90fc..cir-pre-m6r main..cir` maps them to the new ones. Only the
tip is gated: the intermediate rebased commits were not rebuilt, and their
messages describe evidence taken before the rebase.

**Format and toolchain.** ECIL **1.4**, opened at M6.2 (additive: the
builtin ids of `ecil_format.md` §14; it freezes at M6.12). 1.3 froze at M5;
M6.1d tightened its validation inside the freeze (the nesting limit,
§13.1). C API **3** (`EDG_CIR_API_VERSION`; M6.1d added `max_depth`).
llvm-project pin
`2d6f180e7dbad81db52f5163a34502c1b8058012` (`cir_src/LLVM_REVISION`), no
local patches.

**Host.** x86-64 work runs on `matt@clang4.cpp.al` (user, 2026-11-05).
The old box `192.168.1.167` is retired: its home directory was wiped on
2026-10-28, with the M5 trees, gate evidence and every baseline. M5.1
session 1 rebuilt the images and baselines on clang4.

**Numbers at M6.2** (clang4, §9): C corpus 1710/2561; C++ corpus
1487/1823 in both configurations; cir-suite 1042/1042 in both
configurations; support table 428 rows (`make_support.py --check --gate
M6.2`, 0 errors, 0 warnings); identity identical to `identity-m61c`.
Instructions on the six pinned units at -O0 against `m61c-base-perf.json`:
the front end within +0.07%, the library -0.85% to +0.40% (`chrono`);
the front end on the big synthetic units +0.22% (C) and +0.52% (C++), above
M6.1d's +0.14% and +0.31% and within the 2% limit (§9). Fuzzing on the final
`lib/format`: 1.0 F-format core-hour, 0 findings; F-full 0.5 core-hours
under ASan, no sanitizer report.

**Now:** M6.2 is done (2026-12-07; the table above, §9, and the register
in `security.md` §5). It split (decision 59): **next is M6.2b** (§6:
`__builtin_va_arg_pack`, the constant_p left to the optimizer, the
subobject object sizes, and P-4's compact form if the user places it
there), before M6.3 as the M6.2 plan said, unless the user answers §8
question 2 otherwise. It has no plan yet: its session plans first, from
`research/m6_builtins.md` (V's spike and W's estimate). The order is
features first (decision 66, user, 2026-12-07): M6.2b, M6.3, M6.6a,
M6.6b, M6.G, M6.7, M6.4a, M6.4b, and only then the hardening session
M6.1e, whose plan (`plans/M6.1e-cleanup-exits-finish-walks.md`, written on
2026-12-07) is shelved until just before the first Mythos window.
`cir-security` runs only in the windows M6.S2, M6.S3 and M6.12 (decision
65; `security.md` §3).

**The three headline numbers** (decision 66; every gate reports them):
support rows `yes` 317 of 428 (74%; M6.1d 294; about 30 rows are outside
M6, so at most about 93%); C corpus 1710 of 2561 (67%; M6.1d 1701; 481
also fail in the reference configuration, so at most 81%); C++ corpus
1487 of 1823 (82%; M6.1d 1481; about 190 also fail in the reference, so
at most 89%). Beside them: 10 of the 15 real-world units compile at -O0
and -O2 (M6.1d 6; `dev_tools/cir-realworld/`; the other 5 need M6.3 and
M6.6b). Of the about 370 CIR-specific C corpus failures and 148 C++ ones
at M6.2, inline assembly, vector types, `_Complex` and VLAs are the large
buckets (M6.G, M6.6a, M6.6b); M6.2b's builtins are at most 3 tests.

## 1. Map

| Topic | Where |
| --- | --- |
| Requirements | `brief.md` |
| Architecture and decision history per milestone | `design.md` (§2 components; §10–§16 are milestone logs) |
| The ECIL wire format | `ecil_format.md` (normative; `include/edg_cir/ecil_format.h` wins) |
| The FE writer | `writer.md` (§9.12 is the authoritative list of C++ gaps) |
| Research and measurements | `research/README.md` (index, live or historical) |
| Library sources | `cir_src/lib/{format,cirgen,abi,driver}`, C API `cir_src/include/edg_cir/edg_cir.h` |
| Writer sources | `src/ecil_*.{c,h}`, `src/cir_be.{c,h}`, CIR-gated hooks (§7) |
| How to build, run, test and gate | `cookbook.md` |
| Gate tooling | `dev_tools/bin/edg-cir-*`, filters `tests/.edgy/filters/cir-*.txt` |
| Executive summary deck (update only when the user asks; user, 2026-11-07) | `exsum/` (`exsum/README.md`) |
| What the back end supports (cppreference-style; the single source for docs and deck) | `support/` (`support/README.md`; rendered `support/support.md`, `doc/source/cir_support.inc` (included by `doc/source/cir_be.rst`), `exsum/support.svg`) |
| Threat model, the Mythos windows and their queue, findings register | `security.md` |
| Session plans (one per sub-milestone, from M6.1b) | `plans/` |
| Defect reports written for `main` | `reports/` (once upstreamed: `archive/reports/`) |

The scratch notes of M5.1 and of M6.0 to M6.1d (`.tmp/m51/`, `.tmp/m6/s0`
to `s5`) and the plans of those sessions were deleted when the next
session was planned (decision 59; M6.1d's on 2026-12-07). What M6.1e
needs from them is in `.tmp/m6/s6/inputs/` of the `cir` worktree (the
Mythos reports of SEC-1, `delta-m61b` and `close-m61d`, which are also
the input of SEC-2; the probe reproducers; the profile of SEC-D3-2's
site, the cap table and the curve data; the perf attribution of L1; the
plan lists them). `s6/inputs/` is carried until M6.1e and SEC-2 have run:
M6.2 reads it (the P-4 probe) and keeps its own notes in `.tmp/m6/s7/`.
A citation of older scratch anywhere in the tree or in
the archive is historical; what later sessions need is in this file, the
cookbook or the current plan.

## 2. Decisions

Keep these unless there is a reason to change them; changing one is a user
decision.

**Scope and architecture**
1. Only non-lowered IL. The FE sends the facts it computes; the library
   computes the Itanium mechanics and ports clang's vtable and VTT builders
   (`lib/abi`) (H1 §2.1, H3 §2.2).
2. Standard C++ first; GNU and then MSVC extensions later (brief).
3. Build isolation: `cir_src` is outside the FE CMake tree, found through
   `EdgCirConfig.cmake` and linked with `LINK_DEPENDS_NO_SHARED`; `cir_src`
   never includes `src/` headers and the FE never includes LLVM or MLIR
   headers (H1 §2.6).
4. The library never depends on FE macros; facts such as INLINE_HINT,
   EXTERN_C and NOTHROW travel in the stream (H4 §2.19).
5. `BACK_END_TYPE` with an enumeration, no new `BACK_END_IS_*` (brief, M0).
6. Every FE change is CIR-gated (`BACK_END_TYPE == BACK_END_TYPE_CIR`). The
   only approved exceptions are the M5.1 mangler fix and the
   `__has_builtin(__builtin_operator_new/delete)` values (user, 2026-11-05).
7. Concurrency: leave room, implement nothing (H4 §2.2).

**ECIL format**
8. Forward-only and pointer-free, post-order. Minor versions only add. The
   reader fails only on unknown opcodes, enum values, flags or required
   bits. Validation is strict; a writer contract violation is a format
   error (H1 §2.2).
9. Optional facts are supp keys, skippable, several per blob (1.3).
10. Dense G-ids and L-ids; the `ecil_id` prefix slot is reset by
    `clear_il_entry_prefix`; one G-id per symbol; a declaration is
    re-issued to change its type (H1 §2.4).

**Streaming and memory**
11. Each finished function is streamed from
    `check_for_done_with_memory_region` and freed only if the keep tests
    allow; a bitmap on `function_def_number` stops re-streaming;
    `MAINTAIN_NEEDED_FLAGS=0`, with GlobalDCE at every -O level (H1 §2.3).
12. Lazy emission: the library defers discardable bodies and replays the
    reachable ones at finish only. A missed edge is an error, never a
    silent undefined reference. `EAGER_BODIES` is the escape hatch and the
    mode for tools that compare every body (user; H4 §2.3).
13. Bounded memory: chunk design (a), output-identical (except the `.N`
    suffixes of LLVM-named local data at -O2, §4.6), behind a threshold; the CIR passes stay whole-module; a failed chunk is a
    diagnosed error; design (b) is rejected (user; H4 §2.4).
14. The default chunk decision is a size rule (M5.1): chunk when the
    emitted-body bytes (the reader offset minus the bodies lazy emission
    dropped) reach 1,250,000, which bounds the unchunked peak. Explicit
    values keep their body-count meaning: N bodies, 1 forces,
    `UINT32_MAX` never (user; H4 §2.5, M5.1 plan).

**Robustness**
15. Decoding, validation and emission run on a 256 MiB guard worker
    with an alternate signal stack, while the caller waits (the text said
    "the caller's thread" until M6.1b; `edg_cir.h` is corrected); the
    library is never unloaded (`-z nodelete`, M6.1b); diagnostics queued; crash recovery under one mutex; a
    poisoned session leaks on purpose (H1 §2.7, design §13).
16. Unsupported constructs are diagnosed, never guessed. An unreferenced
    discardable dropped function is a warning, other drops are errors,
    dropping a root is a `cir_error`; the reason travels in the stream
    (user; H2 §2.9, H3 §2.8).
17. Verifiers run only under `VERIFY_EACH` (H4 §2.18).

**ABI and semantics**
18. x86-64 SysV only. Plain signatures with records by value;
    CallConvLowering does sret and byval; an unprototyped call is a
    variadic bitcast plus an indirect call; `agg.tmp` plus one `__retval`;
    allocas at function entry (H1 §2.5, H2 §2.7).
19. Itanium names everywhere. Internal names are deterministic (`_ZL`,
    `_GLOBAL__N_1`, no mtime or cwd module id); the TU-local predicate
    forces internal linkage; late names are nil names plus `NAME_BIND`
    with a CHECKING re-mangle (user; H2 §2.3).
20. Linkage: `linkonce_odr` plus COMDAT; `weak_odr` for explicit
    instantiations; explicit specializations external; vague linkage on
    definitions only; dropping an external non-discardable definition is
    an error (H2 §2.4, design §11, §13).
21. Structors: one body under C2/D2; C1 is an alias, a C5 comdat plus
    alias, or a finish-time substitution; arrays and `new` use C1/D1; no
    C1→C2 canonicalization (H2 §2.5, design §12, H4 §2.17).
22. Cleanups are pushed after construction; conditional cleanups are
    flagged; `__retval` while a cleanup is open; a guarded NRVO cleanup
    (H2 §2.6).
23. Static initialization: `cir.local_init`, the global ctor and dtor
    regions, `_ZGV` guards, `UseInitArray`, clang's module order (H2 §2.8).
24. ABI ties follow clang (user), with two exceptions: object layout is
    the FE's (`vbase13`), and typeinfo names of TU-local types get the
    `*` prefix (H3 §2.3).
25. Where clang and g++ behave differently, follow classic clang: throw
    temporaries are destroyed during unwinding, the array element whose
    constructor threw, CWG 2176 (user; H3 §2.4).
26. `uwtable` on every function, C included (user; H3 §2.6).
27. `__builtin_is_pointer_interconvertible_with_class` on a
    non-standard-layout union is true (H3 §2.9).
28. Mangling: M5.1 fixes the dependent variable-template defect for every
    back end and uses g++'s `sr` form in GNU mode; clang's as-written form
    under clang mode is M6 (user, 2026-11-05). The ABI guard is
    `ABI_COMPATIBILITY_VERSION >= 701`, the release under development.
28a. CWG2387 (external linkage for const variable-template instances, as
    g++ 15 and clang give them) applies under CIR only, in GNU mode 15 and
    later; cpfe and cpfe-cp keep internal linkage (user, 2026-11-06; §5).

**Optimization and code quality**
29. -O: `--cir_opt_level=N` (0–3, CIR-gated) predefines `__OPTIMIZE__` and
    `__NO_INLINE__` by gcc's rules; eccp maps the -O forms (user; H4 §2.12,
    design §13).
30. Parity with clangir at the pin on the high-value attributes; where
    clangir lacks a fact we do not add it; the residue is reported, not
    gated (user; H4 §2.7).
31. attr-diff: checked RISK and MISSED rows are recorded as known entries
    so the step can pass (user; H4 §8 Q2).
32. Library function facts come from clang's `Builtins.inc` (unconditional
    letters U, c, r, n; glibc's cancellation points `fprintf`, `vprintf`,
    `vfprintf` are not nothrow), in a separate generated header; the FE's
    builtin tables are untouched (user; H2 §2.10, H4 §2.8).
33. Allocation elision follows clang: `builtin` on new-expression calls
    (user; H4 §2.9).
34. `used` → `llvm.compiler.used`; `used` static data members of class
    templates follow gcc (H4 §2.15).
35. Library builtins stay plain calls (`memcpy`, not `llvm.memcpy`); a
    possible M6 item (H4 §2.17).
36. The native macOS cpfe-cir sends no INLINE_HINT. Never record goldens
    on the Mac (H4 §2.16).
37. The generated C++ unit's S1 target applies at -O0 only (user; H4
    §2.10) and is 92% of M5a from M5.1 on: unchunked it measures 91.7%;
    the points over the old 90% are the cost of S2's facts (user,
    2026-11-06).

**Toolchain and configuration**
38. Pin an upstream llvm-project `main` SHA and bump early when it helps;
    no local llvm-project patches (work around in the library or
    diagnose); the G1–G8 workarounds stay (user; H2 §8 Q4, H3 §2.5, H4
    §2.6).
39. The toolchain is the Docker images `edgcpp/llvm-cir` → `edgcpp/cir-env`
    on the x86-64 host, where the runtime tests run (CallConvLowering is
    x86-64 SysV only) (user, 2026-10-09).
40. cpfe-cir defaults to `DEFAULT_INSTANTIATION_MODE=tim_used`; the test
    configs use the debug FE; `release-smoke` covers the shipping macros
    (user; H2 §2.12). The release FE macro pins come in three groups and
    are kept for the IL-semantic group (an `#error` guard enforces it) and
    decided one by one at M7 for the others (H3 §2.7).
41. Test runtime: libstdc++, libsupc++ and libgcc_s plus `edg_cir_rt`,
    never `edgrt`; gcc assembles and links; `DisableIntegratedAS` (H1
    §2.8).
42. Orphan killing and a 120 s per-program timeout are unconditional;
    cir-env uses EDG headers; Microsoft-mode variants are REQUIREMENTS NOT
    MET (user; H2 §2.11).
43. `--c` for C side files, in the CIR configurations only; edgdocker
    forwards `EDG_CPFE_DEFAULT_OPTIONS` only when set (user; H4 §2.11,
    §2.13).
44. The roughly 16 GNU builtins of v0 are accepted (user; H1 §8 Q1).

**M6 scope, support and security** (user, 2026-11-07)
51. `support/` is the single source of what the back end supports,
    rendered for the docs and the deck. Every gate:
    - updates the rows its change set affects;
    - runs `make_support.py --check --gate <id>`.

    `yes` needs a test that compiles and runs under CIR. Anything
    unproven is `unverified`. The thresholds are:
    - 0 `unverified` from M6.1a;
    - 0 `ignored` from M6.4a.
52. Threat model (`security.md` §1):
    - Source code and ECIL bytes are untrusted. The reader must be
      memory-safe on any bytes.
    - The facts in a well-formed stream are trusted like an object
      file's. A wrong fact may break the generated code, but never the
      library's memory safety.
    - The embedder and the environment are trusted. Release builds still
      carry no hook that writes files or skips the verifier.
    - Nothing is silently ignored.
53. Security audits:
    - **Agent.** `cir-security` runs on the Mythos model. It is read-only,
      except that it may run proof-of-concept inputs in a throwaway
      clang4 container.
    - **Schedule.** SEC-1 to SEC-4. Since decision 65 the agent runs
      only in the Mythos windows (M6.S2, M6.S3, M6.12). A change to the
      reader, validator, C API, crash recovery, file I/O or stream header
      (the standing trigger) made outside a window gets a delta review
      by cir-review, marked "non-Mythos (interim)", and joins the queue
      of the next window (`security.md` §3).
    - **Severity** (`security.md` §2–§3):
      - A critical or high finding that matches a scheduled gap (a
        support row or a §4 observation with `planned`) takes that gate
        as its disposition.
      - Any other critical finding, and any other high finding of
        memory safety or of wrong generated code, preempts the next
        session. A high finding that is only slow compilation or memory
        use on hostile or extreme input does not preempt: its
        disposition is the hardening session before the next Mythos
        window (decision 66).
      - Every M6.x gate needs 0 unscheduled open critical or high
        findings; M6.12 needs 0 at all.
      - A medium finding needs a user-accepted disposition.
    - **Fallback.** If Mythos is missing in a window, the window moves:
      ask the user. cir-review stands in only for the interim reviews
      between windows, marked "non-Mythos". SEC-4 must run on Mythos.
54. A GNU item enters M6 only if standard headers need it (the builtins,
    atomics, visibility) or it is silent today. A silent item must stop
    being silent: implement it where that is cheap, otherwise diagnose
    it. Other GNU items wait for the extensions phase (`Ext`), except
    vector types and inline assembly, which decision 66 brings forward,
    and the cheap builtins of decision 67.
55. M6 scope and order:
    - builtins first;
    - full debug info and the hardening flags are in M6;
    - coroutines and C++20 modules move to after M7 (they stay diagnosed
      or rejected);
    - the sub-milestones are in §6; their order is decision 66's.
56. The §8 answers (user, 2026-11-07):
    - **Rebase onto `main` first,** as M6.R before M6.1a.
    - **Changes.** The older CIR entries already in `src/Changes` (gates
      M0 to M5.1b) move into `src/pending_changes/*.txt` (in M6.R). Their
      GitHub tag stays open (`[]`) for now.
    - **RSS ceilings.** Tighten the C rows of the `rss` step to 1.25 times
      the M5.1 values. If the rebase's re-derived baselines move them, use
      those and report it.
    - **clang4 clean-up.** Remote `rm -rf` is denied to the agents and to
      the orchestrator: write a prune script and ask the user to run it.
    - **Mythos.** The model id is `claude-mythos-5-2` since 2026-11-12
      (`~/.claude/agents/cir-security.md`); SEC-1 ran on
      `claude-mythos-5-1`.
    - **Mangler defects** (§4.8: the lost qualifier of
      `C<T>::template tf<T>(x)`; `dn` where g++ writes `co`). Fix them
      for every back end, ungated as the M5.1 fix was, unless `main`
      already fixed them (check in M6.R; fix in M6.5).

**Process** (details in §7)
45. An Opus orchestrator, three Sonnet implementers with exclusive file
    ownership, and a read-only Opus reviewer (user; H1 §2.9). From M6,
    the Mythos auditor `cir-security` joins them (decision 53), since
    decision 65 only in the Mythos windows. From
    M6.1b the orchestrator also has a Fable advisor (the `advisor` tool;
    user, 2026-11-12); each plan names the points where it is called.
46. Only the orchestrator commits, once per reviewer-approved gate, on
    local `cir`; never push (user, confirmed each session; M5.1 plan).
47. Lean gates: per change the targeted checks; per gate the steps the
    change set can affect; the full gate only at milestones (user; H4
    §2.14).
48. Checkpoints run on a synced host tree; reviews read a frozen
    `build/review-snap-*` (H2 §2.13).
49. Prune anything not needed; anything we made may be deleted; never
    touch anyone else's files, trees or containers (user; H4 §8 Q4).
50. Each session fits one orchestrator context window; this file is the
    handoff (user, 2026-11-05).
57. Commit subjects follow main's policy (`edg-check-commit-messages`):
    they end in a tag list, `[]` until the work has a GitHub issue (user,
    2026-11-07; M6.R rewrote the 21 earlier subjects).
58. The cir-security sandbox (user, 2026-11-08): the agent reaches clang4
    only through the wrapper `edg-cir-sandbox`, whose `docker run` flags
    are fixed. A fail-closed PreToolUse guard
    (`~/.claude/hooks/cir-security-guard.py`) enforces that and confines
    its reads to the repository. It runs twice, as a user-level settings
    hook scoped to `agent_type` cir-security (user, 2026-11-08) and as the
    agent's frontmatter hook (which did not fire in the first tests, only
    after the definition reloaded); either one blocks. It logs every call
    with its mode.
    clang4's `authorized_keys` is unchanged: no forced-command key.
59. The answers of 2026-11-12 (user):
    - **Medium findings.** The proposed dispositions are accepted: P-2
      and P-3 go to M6.4a with their rows. SEC-1-6 (edgdocker's
      `--privileged`) stays as it is: it is not an issue, so it is closed
      and not triaged.
    - **Extended floating types.** `_Float16`, `_Float128` and `bfloat16`
      move from M6.7 to M6.1c, right after M6.1b (the orchestrator's
      recommendation, as the user asked).
    - **Splits.** A session that grows may be split without asking; the
      user hears about it at the gate.
    - **Front-end defects of every configuration** (P-7 was the first)
      are fixed by the user on `main` (report: `reports/`) and reach `cir`
      by a cherry-pick or the next rebase. CIR sessions do not fix them.
      P-7's state is its row in `security.md` §5.
    - **Plans and scratch.** Each session's plan is a tracked file in
      `plans/`, written by a planning session that also tidies the docs
      and deletes the scratch of the finished sessions. Nothing a later
      session needs may live only in scratch.
60. The answers of M6.1b (user, 2026-11-12):
    - **SEC-D1-2** (`__thread` variable templates): the user fixes it on
      `main`, as P-7 (decision 59; `archive/reports/SEC-D1-2-*`).
    - **No default bracket-depth cap.** `max_depth` stays unlimited by
      default; M6.1c removes the superlinear time of nested empty scopes
      and then sets a default from measured end-to-end time (SEC-1-5).
    - **M6.Pb: no bump.** The pin has what M6.2 to M6.9 need
      (`research/m6_pin_inventory.md`). Bump once, before the affected
      milestone, only if a spike fails against the pinned lowering.

61. The answers of the M6.1c planning session (user, 2026-11-13):
    - **The archive stays.** `archive/handoff*.md` are kept unchanged;
      the tidy shortens this file and deletes finished plans and scratch.
    - **Delta review.** M6.1b's reader, validator and emitter changes get
      the Mythos delta review `delta-m61b` in M6.1c (the standing
      trigger); M6.1c's own changes go to SEC-2.

62. The answers of M6.1c (user, 2026-11-13):
    - **GH #536** (SEC-D1-2, `__thread` variable templates) was
      upstreamed on `origin/fix/536`; it was cherry-picked onto `cir` as
      `b822310afb`. Reports whose fix is upstreamed move to
      `archive/reports/` (P-7 and SEC-D1-2 so far).
    - **P-9 to P-13** (front-end constant folding of the extended
      floating types, every configuration; `reports/`): High except P-13
      (Low); the user fixes them on `main`; scheduled M6.7 (row
      `cxx23.extended_floating_types`).
    - (Orchestrator, under decision 59.) The depth theme (D1 to D4,
      SEC-1-5) moved to M6.1d; the counted F-format fuzz uses a 20 s
      per-input limit, because a stream at the vtable-group bound costs
      about 3.5 s.
    - **Perf** (gate M6.1c): the library's +4 to +12% instructions over
      M6.R on real-world units (two walks at `finish`: M6.1c's
      symbol-use walk for SEC-D2-4 and M6.1b's second liveness pass) is
      accepted; the baseline becomes `m61c-base-perf.json` and the
      reduction is an M6.1d item. M6.1b alone was 2.4x to 9x slower on
      those units (its gate skipped perf); M6.1c removed that.

63. The answers of the M6.1d planning session (user, 2026-11-27):
    - **The depth cap's rule.** The default `max_depth` is the largest
      power of two at which a 200 KB stream packed with nests at the
      cap, of every nesting kind, finishes within 300 s (the best of 5
      pinned runs on clang4). The session asks only if no cap of 4,096
      or more qualifies. The 200 KB is SEC-1-5's own size; beyond it,
      time grows with the size of the stream.
    - **An override now, on the trusted side only.** `cpfe-cir
      --cir_max_depth=N`, `edg-cir --max-depth=N` and a `max_depth`
      field in the C API options (C API 3). No stream field carries the
      limit, because a hostile stream could then lift it. So ECIL 1.3
      stays frozen, and 1.4 still opens at M6.2.
    - (Planning, under decisions 53 and 59.) The plan times `edg-cir
      --emit=obj` at -O0 and at -O2 for the rule; if only -O2 fails it,
      the session asks the user. M6.1d runs one Mythos review, the
      closure audit `close-m61d`, on its first code-complete snapshot.
      If the session grows, the depth theme gates as M6.1d, and P-15's
      dense fix, the finish-time walks and the follow-ups that did not
      land become M6.1e.

64. The answers of M6.1d (user, 2026-11-28):
    - **-O2 does not gate the depth cap.** At -O2 LLVM's own passes are
      superlinear in nesting (nested real loops: 46.5 s at 500 deep in
      edg-cir, 50.5 s in the pinned clang -O2); the cap is set by -O0 and
      by the -O2 costs of CIR's own passes. LLVM's optimizer time on
      hostile deep nests is a documented limit shared with clang
      (`security.md` P-18).

65. The answers of the M6.1e planning session (user, 2026-12-07):
    - **Mythos only in named windows.** Mythos is not generally
      available. `cir-security` runs only in three audit sessions of
      their own: **M6.S2** (SEC-2; after M6.1e, decision 66), **M6.S3** (after M6.10:
      SEC-3) and **M6.12** (SEC-4). A window holds the audit on a frozen
      snapshot, its fixes, and a Mythos re-check of those fixes (at most
      two full runs and the re-check). Outside a window no session
      starts the agent, not even as a fallback: the standing-trigger
      areas get cir-review's interim delta review, and the delta joins
      the next window's queue (`security.md` §3). A critical or high
      finding fixed between windows reads "Fixed (M6.x; non-Mythos;
      closure at SEC-n)" until a window confirms it; M6.12 needs every
      such closure confirmed.
    - **SEC-D3-2: a budget, not a library flattening.** Jumps that leave
      cleanup scopes are bounded by a per-function exit budget, on the
      depth cap's pattern (enforced by the library on every consumer
      path, diagnosed first by the writer at the same value, raised only
      from the trusted side, C API 4, no stream field). Upstream's
      commit subjects show no fix through 2026-12-01 (its source after
      the pin was not read), and the library cannot reroute the jumps
      in place; its own copy of upstream's cleanup-scope
      flattening (about 1,000 lines of EH-sensitive code) stays an
      option for M6.5 if real code needs it.
    - **The limit is work per byte** of the function's stream plus a
      base, as the constant-expansion budget grows with the stream, not
      one fixed number per function: by the planning model a fixed
      number set by the 300 s rule allows about 1 s per function, which
      an ordinary large test body reaches. The default is the largest
      power of two at which every 200 KB stream at the budget finishes
      within 300 s at -O0 (decision 64 for -O2).
    - **Stop rule.** M6.1e stops and asks if a real-code function (the
      corpora, the header sweep, the real-world units) comes within 8x of
      the default, or if one of its realistic synthetic probes (a
      gtest-style body, an re2c-style lexer, a break-heavy switch) is
      rejected at the default; the probes' margins are reported either
      way.
    - **Upstream.** The session writes the report and a reproducer in
      `reports/`; the user files it with llvm-project.
    - **Checkout.** `cir` has its own worktree, `.tmp/agent-cir` (§0).
      The planning result is committed (signed, never pushed), as the
      earlier planning sessions' were.

66. Features first (user, 2026-12-07, before M6.1e was run):
    - **The goal.** "We only have 69% of features covered, 66% pass
      rate of the C corpus and 81% of the C++ corpus. I would prefer
      that we focus on maximizing this before digging into the weeds."
      M6.1a to M6.1d were mostly hardening sessions (from M5.1 to
      M6.1d the C corpus rose from 1663 to 1701 passes and the C++
      corpus from 1472 to 1481), and M6.1e would have moved none of the
      three.
    - **The order of M6** (the §6 table is in this order): M6.2
      builtins, M6.3 atomics, M6.6a `_Complex`, M6.6b other C gaps,
      M6.G GNU vector types and inline assembly, M6.7 standard C++ gaps
      (the user expects it to be a large session, so it comes after the
      others; it may split), M6.4a nothing silent, M6.4b hardening
      codegen; then M6.1e (the hardening session) and the Mythos window
      M6.S2; then M6.5, M6.8, M6.9, M6.10, M6.S3, M6.11, M6.12.
    - **M6.1e is shelved,** not dropped: its plan stays in `plans/` and
      runs just before M6.S2, after a short re-check of its facts
      against the tree of that day. Three of its items move to M6.2,
      because they are small or pay off at once: P-21, the measurement
      of the throw-scope hole (§5), and the gate-tooling items T2 and T3
      (no day or day32 when `identity` is identical; a `stress` area
      without the full perf step).
    - **SEC-D3-2 is deferred** with it: "slow on hostile input isn't as
      big a deal as miss compilation" (user). So a high finding that is
      only slow compilation or memory use on hostile or extreme input no
      longer preempts the next session; memory safety and wrong code
      still do (decision 53).
    - **Vector types and inline assembly come forward** from the
      extensions phase, as M6.G: they are the two largest reasons for
      CIR-specific corpus failures (126 and 101 tests at M5.1, nearly
      half of the C gap). This is an exception to decision 54 and to
      the brief's "standard C++ first", confirmed by the user: "Yes
      accelerate vector types and inline ASM so that we can have a
      higher pass rate. Perhaps after M6.6 before going down the big
      gaps in 6.7". M6.G starts with a spike against the pinned
      lowering; if the spike fails, the items go back to `Ext` and the
      user hears about it.
    - **Every gate reports the three headline numbers** and what the
      session moved (§0 has the values and the reachable ceilings).
    - **A session that would move none of them** (hardening, tooling,
      performance) is named as such when it is planned, and the user is
      asked before it is planned ahead of feature work.

67. The answers of the M6.2 planning session (user, 2026-12-07):
    - **`__builtin_va_arg_pack`.** glibc's fortified printf, sprintf and
      open wrappers use it, and neither clang nor LLVM at the pin has
      any mechanism for it. M6.2 spikes CIR's own expansion and lands it
      if it is contained; otherwise it moves to a split session M6.2b,
      and `hardening.fortify` gates as `partial` (the printf family).
    - **Cheap GNU builtins come forward,** below M6.2's cut line, as a
      further exception to decision 54, because the pin has the ops and
      the corpora have the tests: `__builtin_prefetch`,
      `__builtin___clear_cache`, `__builtin_assume_aligned`,
      `__builtin_frame_address` and `__builtin_return_address`, the
      `finite`, `powi`, `pow10` and `lfloor` families, and
      `__builtin_setjmp` and `__builtin_longjmp` if their spike passes.
      The planning added a plain `signbit` call (one corpus test). The
      list is closed; what does not land stays `Ext`.
    - **P-4's compact volatile form** stays in M6.2, below the cut line,
      design first; it moves to M6.2b with a split.
    - **Ownership** (granted with the plan; §7.1): the CIR-gated
      `__builtin_constant_p` fold flag in `src/target.c` is cir-writer's;
      the one re-record of every dump golden for the 1.4 version line is
      cir-config's, across the usual owners.
    - (Planning.) ECIL 1.4 opens with builtin ids only: C API stays 3,
      and no header field or feature bit is added. The FORTIFY bar is
      the image's gcc for which wrappers protect (`cpfe-cir` takes
      glibc's gcc path) and clang for the object-size answers.

### 2.1 Retired

| Was | Now |
| --- | --- |
| A no-exceptions v1 stream (H2 §2.2) | ECIL 1.2 exceptions (M4) |
| Prefer `release/24.x` (H1 §3) | Pin `main`, bump early (decision 38) |
| A libc flag in the FE builtin tables (H1 §8 Q3) | A separate generated header (decision 32) |
| Never commit `cir_design_guidance.md` (H1 §7) | Committed verbatim as `brief.md` (user, 2026-11-05) |
| Ask before deleting box trees that are not ours (H2 §8 Q1) | Decision 49; the old box is retired |
| The mangler issue is FE maintenance (H4 §4.2, §6) | CIR fixes it in M5.1 (decision 28) |
| Next: M5.1 or M6 (H4 §6) | M5.1 only (user, H4 §8 Q1) |
| attr-diff stays FAIL until the RISK rows are checked (H4 §4.1) | Decision 31 |
| REFS-driven lazy decode (design §3) | Library-side finish-only replay (decision 12); `REFS` stays specified and unused |
| The consumer drops C99 inline-only bodies (design §3) | available_externally at -O1 and up (H4 §1.2) |
| An unsupported construct is an error only if a definition references it and it is internal (design §3) | Decision 16 |
| A 60 s per-program timeout (H1 §3) | 120 s (decision 42) |
| Box `192.168.1.167`, the `cm-edgbox` socket | clang4 (§0, §3) |

## 3. Cookbook

Commands, gate steps, baselines, the lean-gate map and host hygiene are in
`cookbook.md`; read it on demand.

## 4. Known gaps

Items are one line each with their source; details live in the code and the
cited notes. A milestone id on an item is where §6 schedules it.

### 4.1 Diagnosed as unsupported (a named reason; the body or variable is dropped)

- **The nesting limit** (M6.1d, SEC-1-5): a function or variable whose
  counted depth (nested brackets, THROWs and objects with destructors alive
  at once; `ecil_format.md` §13.1) passes the limit, 4,096 by default,
  raised or removed with `--cir_max_depth=N` (0 = none). The writer's
  diagnosis names the option; the corpus reaches 80 at most.
- The C list: VLAs; `_Complex`, vector types, `_Atomic`, `_BitInt`
  bit-fields; inline asm, statement expressions, computed goto; the alias,
  ifunc, weakref, cleanup, constructor, destructor and init_priority
  attributes; builtins without a mapping (`__sync_*`, `__atomic_*`, the
  setjmp family, `__builtin_va_arg_pack` and `_len` (M6.2b)); the
  half-precision libm builtins other than the twelve computed exactly
  (`fma`, `sin`, `ldexp`, ...) and the `q` forms (M6.2 made the `f32` to
  `f64x` and `f128` forms calls of glibc's functions); a hexadecimal `_Float32` or
  `bfloat16` literal that reaches the writer (P-9: the front end keeps 0;
  M6.7); a
  wide string followed
  by elements, flexible-array-member initializers, a GNU range designator
  followed by more initializers (H1 §4; `ecil_type.c`, `ecil_code.c`,
  `ecil_const.c`).
- C++: `writer.md` §9.12 is the authoritative list (H2 §4); the M4-scope
  list is `research/il_to_ecil_map_m4.md` §13.2; library-side diagnoses
  and their tests are `research/m4_library_status.md` §2.
- How often (H3 §4, 528 C++ drop notes): vector 143, multiversioning 64,
  inline asm 56, float formats 37, vector builtins 22, alias/ifunc/weakref
  18, cleanup 17, address constants 11, init_priority 9, source_location 8,
  VLA 7, flexible-array init 7.
- Microsoft mode is skipped for cpfe-cir; native Windows edgy is
  unsupported (H1 §4, H2 §5; M7).
- A default member initializer that names another member through implicit
  `this`, in a non-constant aggregate initialization (local, `new`,
  return; designated or positional): "a reference to a parameter by
  position" (`ecil_code.c` `enk_param_ref` handles only
  `in_field_initializer`; found in M6.R, older than the rebase; M6.7).
- `__builtin_alloca_with_align` with an alignment that is not a
  constant, not a power of two or above 2^28 bytes (M6.2 sends a constant
  one; M6.1a had diagnosed everything above 128 bits). Since M6.2 also:
  `__builtin_return_address`/`frame_address` with a level that is not a
  constant or is above 255 (SEC-I1-5), `__builtin_prefetch` with a rw or
  locality that is not a constant, and a builtin call whose operand count
  or operand types do not match the builtin table (an implicitly declared
  builtin of an old `--gnu_version`).
- Four rarer copies of an array of class objects: a structured binding
  whose element copy constructor has default arguments, a structured
  binding whose source is not a glvalue, the GNU explicit array copy in a
  member initializer, and a lambda capture of an array that is not a local
  of the function or of the enclosing closure (M6.1b; row
  `cxx98.array_class_copy`, `partial`, M6.7). A lambda capture of a
  structured binding that names an array stops earlier, at a front-end
  internal assertion in C++20 (`expr.c` `make_initializer_for_lambda`;
  seen under CIR, other configurations not checked; for `main`, M6.1b). M6.1b fixed the common
  copies (P-5: implicit and defaulted copy and move constructors, lambda
  array captures, structured bindings of arrays).
- New limits since M6.1b (`ecil_format.md` §13.1), diagnosed by the
  writer before the library would reject the stream; valid source that
  compiled at M6.1a can now be diagnosed: constants whose expansion
  exceeds half of `ECIL_EXPAND_BASE` plus `ECIL_EXPAND_PER_BYTE` times the
  stream bytes (sparse initializers such as `int a[1<<26] =
  {[(1<<26)-1] = 1};`, large arrays of data-member pointers); an array
  constant over 2^31 elements that is not all zero; a pointer or array
  type chain deeper than 1024; virtual function slots over the same
  budget (a base with thousands of virtual functions under thousands of
  derived classes); integer constants of a `_BitInt` type. Since M6.1c
  (SEC-D2): a class hierarchy whose vtable group has more than about 2^20
  base subobjects or slots (two classes per level, 17 levels; a chain of
  about 2,000 dynamic classes), and constants counted by their leaves (a
  repeated aggregate is charged every repeat; the null constant of a
  record holding data-member pointers counts its vptr, virtual bases and
  padding).

### 4.2 Silent (not diagnosed)

- `section`, `transparent_union` and `ms_abi` are ignored on supported
  entities (H1–H3 §4; verified 2026-11-05). The fix is a declaration fact
  in a 1.x minor. (`used` was closed in M5: supp key 11.)
- Found in M6.0 (M6.4a unless noted):
  - The visibility attribute is ignored. The supp keys `esk_section` and
    `esk_visibility` exist (`ecil_format.h:732`), but the writer never
    sends them.
  - `regparm`, `stdcall` and `fastcall` are ignored, as gcc and clang
    ignore them on x86-64 (both warn). The silent ABI hazards are
    `ms_abi`, and `transparent_union` with a floating first member
    (review 1).
  - `setjmp`, `_setjmp`, `sigsetjmp` and `vfork` are plain calls without
    `returns_twice`. `__builtin_setjmp` is diagnosed.
  - `-D_FORTIFY_SOURCE` protects `mem*` and `str*` since M6.2, with three
    gaps (row `hardening.fortify`, planned M6.2b): the level-2 and level-3
    member-array checks see the whole object; the printf family and `open`
    are unprotected, because their `__va_arg_pack` wrappers are dropped
    without a warning (the drop is in a system header); and the alias
    wrappers `read`, `getcwd`, `gethostname`, `readlink` and `mbstowcs` do
    not abort (`research/m6_builtins.md` §2).
  - The zero before the constructor of a volatile class is a plain store,
    with no warning (found by M6.2's P0; P-4).
  - eccp passes `-g` only to the assembling gcc, so there is no source
    debug info and no warning (M6.4a warns; M6.8 implements).
  - eccp rejects other unknown `-f*` options (`-fwrapv`,
    `-fstack-protector*`, `-fcf-protection`, `-fPIE`) with "unknown
    option" (`util/eccp.sh:2341`): diagnosed, not silent.
- Found by the M6.1a probes (`security.md` §5): `#pragma STDC FENV_ACCESS
  ON` is not honored (P-1; a CIR `cir_warning` since M6.1b; M6.6b); the
  initialization of a volatile object that M6.1b does not store volatile
  (volatile aggregates above 256 volatile leaves, zero fills, class
  copies, member function pointers) warns (P-4; M6.2); a C++
  `extern thread_local` is accessed directly, not through its `_ZTW`
  wrapper, so the dynamic initialization of a variable defined in a g++
  object is skipped (row `cxx11.thread_local_dynamic`, M6.7);
  `scalar_storage_order` and `trivial_abi` get only the FE's "unknown
  attribute" warning (P-2, P-3; §8).
- `#pragma GCC unroll`, `ivdep` and `novector`: since main's GH #174 the FE
  binds them to the next loop (`pk_gcc_next_statement`) and no longer warns;
  the writer drops them, so only the hints are lost (the stream is
  byte-identical to the pragma-free source; M6.R;
  `gnu_lang.pragma_loop_hints`, M6.4a).

### 4.3 Approximations

- `__builtin_object_size` and `__builtin_dynamic_object_size` are
  `llvm.objectsize` of the whole object since M6.2: type 1 gives the whole
  object's maximum and type 3 answers 0, where clang folds the subobject
  in its front end (O3, M6.2b; `research/m6_builtins.md` §1). An operand
  with side effects or one that can trap is not evaluated and answers
  "unknown", as gcc.
- `__builtin_constant_p` answers 0 wherever it survives the front end (a
  constexpr function or constructor, a lambda in one, a function
  template), where gcc can answer 1 after inlining (C2, M6.2b).
  `__builtin_assume_aligned` is its pointer: the assumption is dropped.
- `-fwrapv` is not plumbed: only the `EDG_CIR_WRAPV` environment variable
  (`ecil_write.c:249-258`) (H1 §4).
- No debug info; with chunking it will need one `DICompileUnit` per TU
  (`chunk.cpp` `copy_attributes`) (H1 §4, H4 §4.2; M6).
- `_Float16` and `bfloat16` arithmetic rounds every operation
  (`FLT_EVAL_METHOD` 0, as the front end, g++ and clang advertise; clang's
  `-ffloat16-excess-precision=none`). gcc and clang compute these types in
  `float` by default, so results differ when an intermediate leaves their
  range or precision: `(int)((_Float16)1100*(_Float16)1100/(_Float16)1100)`
  is 1100 in gcc and clang and INT_MIN under CIR (measured in M6.1c; rows
  `c23.float_types`, `cxx23.extended_floating_types`).
  A bfloat16 signaling NaN passed by value is quieted at -O0 by the pinned
  LLVM's x86 lowering (`__truncsfbf2`). The front end folds some constant
  conversions wrongly in every configuration (P-9 to P-13, the user's
  fixes on `main`, M6.7).
- `gnu_inline` in GNU C++ is always inline-only: the IL cannot say whether
  the definition is `extern` (H2 §4).
- The writer streams every header inline function, referenced or not; lazy
  emission removes the library cost (H2 §4, H4 §1.1).

### 4.4 Builtins and library facts

- No mapping for `__atomic_*` (libstdc++ memory and regex, Boost format)
  or x86 `__builtin_ia32_addcarryx_u64`/`_sbb_u64` (Boost
  multiprecision), both M6.3. Boost algorithm stops at an address constant
  of integer type (M6.6b). `__builtin_setjmp`/`longjmp` stay unsupported:
  four of their eight corpus tests abort or hang at -O2 under the pinned
  clang's own lowering (M6.2's spike). `gamma*`, `drem*` and
  `significand*` have no mapping (outside decision 67's list).
  `lround`/`llround` of constants are not folded, so
  `torture/builtin-rounding-1` and `builtin-math-3` fail at every level.
- `isascii`/`toascii` get attributes from LLVM inference only (not in
  clang's table) (H4 §4.2).
- Sized delete: the FE picks `_ZdlPvm` or `_ZdlPv` differently from
  clangir in 27 probe cases; not traced beyond D0 (H4 §4.2). The array
  new-expression cleanup calls unsized `_ZdaPv` where clang calls
  `_ZdaPvm` (`ecil_code.c` around 6495-6540, L-c).
- An extern `thread_local` access is treated as possibly dynamically
  initialized (impure); a local one is not (H4 §4.2).
- Without exceptions the writer marks NOTHROW as clang does (M5.1b,
  `ecil_format.md` 12.6) except destructor declarations under C++
  `--no_exceptions`, which clang marks (the safe direction; M6).
- GNU `nonnull` attributes do not reach the nonnull mask, and `memcmp` is
  not in the generated table: 16 + 4 checked attr-diff rows (M6).
- `__has_builtin(__builtin_operator_new/delete)` is `201802L` in every
  clang mode (M5.1b); clang 18 to 22 confirmed, clang 6 and earlier
  returned 1, the first version is unconfirmed.

### 4.5 attr-diff after M5.1b

attr-diff passes with 0 unexplained gated differences (M5: 539). Fixed:
`this`/reference dereferenceable (L1), alwaysinline (W2, L2), nounwind on
C declarations (W1), `builtin` on `_Znwm`/`_ZdlPvm` (W4, with the harness
at `--gnu-version 150000` for the image's g++ 15.3.1), the `use_facet`
result `noundef` (B2). `tests/.edgy/filters/cir-attr-known.txt` holds the
checked rows (decision 31), each with its reason:

| Rows | Disposition |
| --- | --- |
| nounwind and noreturn only ours on `abort`, `exit`, `std::terminate`, `__cxa_bad_cast`, `_exit` (declarations and C++ call sites) | True facts clangir's declarations lack |
| Call-site nounwind and noreturn only ours, in C | C streams are nothrow everywhere (`ecil_format.md` 12.6) |
| `align 8` vs 16 on `llvm.memset`, `llvm.memcpy` alignment, `memcmp` nounwind, GNU `nonnull` on `_Rb_tree_insert_and_rebalance`, `dereferenceable(0)` on references to functions | We claim less (M6 for `nonnull` and `memcmp`, §4.4) |
| `builtin` and `noundef` on new42's `delete[]` | Structural: for a constant `new T[0]` we emit the constructor loop and its cleanup |
| dereferenceable only clangir (`_Base_manager` helpers) | Likely `final` classes; a `FINAL` flag is an M6 option |
| Residue (not gated; 1913 at M5) | callset 1805; sret spelling 58; noalias on `_Znwm` 34; cold 10; uwtable 6. L2 inlines always_inline bodies away at -O0, so the pinned units' only-clangir symbols rose from 114 to 181 |

### 4.6 Library

- `.N` suffixes under chunking: at -O2 about 1.7% of corpus streams (forced
  to one function per chunk) differ only in the numeric suffix of local
  data an LLVM pass names; the pinned units are byte-identical (H4 §4.2).
- clangir's D0 trap: the deleting destructor of a class with virtual bases
  is `llvm.trap` in clangir; ours is a real body (H4 §4.2).
- Library builtins stay plain calls (30 pair rows), decision 35.
- Structor variants: C1/D1 where clangir calls C2/D2 (542 rows); no C2 for
  implicit inline constructors; extra linkonce vtable or D0 for classes
  without a key function (H3 §5, H4 §4.1).
- Entry-block allocas lose slot reuse and scoped lifetime markers; `agg.tmp`
  plus one `__retval` costs a copy per aggregate call or return (waits on
  upstream CallConvLowering NRVO) (H1 §5).
- Nesting depth (M6.1d): bounded by the default limit of 4,096; under it a
  200 KB stream of any measured kind compiles within 300 s at -O0 (worst
  about 220 s), the curves and the cap table are
  `research/m6_depth_curves.md`. Left: LLVM's own -O2 passes on deep nests
  (P-18, accepted, decision 64), exits through many cleanup scopes
  (SEC-D3-2) and N sequential conditionals with temporaries in one full
  expression (one cleanup scope each; 217 s at 4,096): M6.1e.

### 4.7 Documented differences from g++ (clang-consistent)

Falling off a non-void C++ function traps; `return;` in a non-void
function returns an undefined value; init order of inline and template
statics follows clang; GNU mode does not extend the lifetime of a scalar
member of a temporary (`init/ref19`); C++17 assignment order follows the
standard; typeinfo of a class completed after a file-scope initializer's
first need is `linkonce_odr` where clang has internal; `link_error` tests
that need -O0 folding fail on the reference too (H2 §4, H3 §5). M6.2's LE:
the 27 CIR-specific `link_error` failures are that idiom (gcc folds the
calls away in its front end even at -O0; the library folds nothing at
-O0); 19 of them pass at -O2, and the rest need folds of constant
`frexp`, `modf`, `logb`, `sin`, `lround` and `__builtin_constant_p`
(`research/m6_builtins.md` §4). A front-end folder for libm and
comparison builtins would clear them at every level; it is not planned.

### 4.8 FE issues found

- NRV only for variables in the function's outermost scope (`opt/nrv23`,
  `nrv26`, `eh/return1`) (H3 §4).
- The FE does not fold an address constant through a cast
  (`init/addr-const1`); a lambda captures `this` where gcc does not
  (`cpp1y/pr61636-2`); `friend72`; ilp32 `abi/bitfield9`
  (`research/il_to_ecil_map_m4.md` §13.4).
- `cpp1z/elide2` (DR1697): the FE marks the member temporary as an
  expression temporary; the reference fails too (H2 §5).
- `ipa/pr64049-2`: the test's second source is missing; environment (H3 §4).
- Found by W-b (2026-11-05): EDG rejects a dependent `tref<vt<T>,T>`
  reference template argument that g++ and clang accept; an internal
  error at `folding.c:6477` (`binary_operation`) on `(&vtg<T> != nullptr)`.
  It also folds `vt<int>` to `Lb1E` inside dependent conditions and adds a
  spurious `ad` on `CT<T>::template cv<T>`.
  Also, in every mode: `C<T>::template tf<T>(x)` loses its qualifier in
  the mangled name, and a pseudo-destructor is `dn` where g++ writes `co`
  (M5.1b). `main` has not fixed
  either (checked in M6.R: `lower_name.c` unchanged; `dn` is a defect in
  GNU mode only, clang writes `dn` too); M6.5 fixes them (decision 56).
  A class-type NTTP object mangles as `tlK1S` where g++ writes `tl1S`
  (`A<S{3,4}>`, M6.R; M6.5).
- Found in M6.1a: the FE does not implement P0963 (structured bindings in
  conditions), C23 `constexpr` in C, `_Decimal32`, or attributes on
  structured bindings (their rows were removed); P-7, the `--c++26`
  reference bound to a reference parameter (fixed by GH #525;
  `security.md` §5; on `cir` as the cherry-pick `b1c6c60d7c`, which the
  next rebase drops if `main` has the same patch: the PR was rewritten as
  `78f9fbd67e` with the same `src/` patch, and M6.1b took its 13
  re-recordings);
  `__has_include(<stdarg.h>)` is false with the EDG include directory.
  An in-class defaulted or implicit member of an extern-template instance
  (`std::__shared_ptr<_Dir_stack>`'s copy constructor) was sent
  inline-only and never defined, an undefined reference at link time; it
  is defined since M6.1b (W4), and the library now reports a function the
  stream defines but whose body never arrives (decision 12).

## 5. Needs re-look

- **On every LLVM pin bump (M6.1d):** rerun `scripts/depth-curves.py` and
  the cap table; the sentinel canaries (`c-bottom-op`, `c-throws-nest`,
  `c-global-init-*`, `c-simplify-first-switch`) and the PIN BUMP note in
  `pipeline.cpp` (which passes hand op lists to the greedy driver);
  `array-lower-drift` against `lowerArrayDtorCtorIntoLoop`; the P2 oracle
  (`EDG_CIR_TEST_CHAIN_SLICE=1`) and `lowering-drift.test`.

**On every LLVM bump**
- Regenerate the library data and diff the NOTHROW set (H4 §5).
- Re-probe the INLINE_ONLY drop rule and the INLINE_HINT rules (CodeGen
  behavior probed at the pin) (H4 §5).
- `lowering-drift.test`: on failure read upstream's diff of
  `lowerDirectlyFromCIRToLLVMIR`, then update `lower_to_llvm_ir` and the
  chunk assumptions (H4 §5).
- Re-test the G1–G8 workarounds (`research/m4_library_status.md` §3) and
  the upstream watch: vtable 10000 virtuals 1.2 s; diamond 160 layers
  31.5 s and 4.2 GB; `new` chains 2500 17 s; unwind 4000 20 s; nested try
  500/1000/2000 = 1.5/13.8/208 s (CIRCanonicalize); override chain 2000
  26 s; FlattenCFG's array-element EH gap (`research/m4_stress.md`) (H3 §5).
- Route new upstream ops through `CIRCompat.h` (H1 §5).

**Facts the library cannot check** (`research/m4_library_status.md` §5)
- NOTHROW truthfulness (two sources: the FE predicates and the 231-name
  table; a wrong NOTHROW silently skips cleanups), NONTRIVIAL_ABI and
  NONTRIVIAL_DTOR, class facts against the source, linkage flags. Review
  whenever the writer changes them (H3 §5, H4 §5).
- User `pure`/`const` functions give `nounwind willreturn`; in C++ they can
  throw (clang does the same). `torture/pr101373` fails at -O0 for every
  compiler (H4 §5).

**Writer**
- The base-entry rule of a designated initializer (`ecil_const.c`
  178-207: base entries the FE lists after or between data members) is
  reached only with `--gnu_version` below 80000 in C++17 since main's GH
  #260 (`writer-cxx-designated-base-{last,mid}` run at 70400).
- The sampled name check (the first 2000 functions in full, then 1 in 16;
  `ECIL_CHECK_ALL_NAMES=1` for all) sees a mangler bug that only large TUs
  have late (H4 §5); the full check over the C++ corpus and two
  `bits/stdc++.h` units was clean after the M5.1b mangler change.
- The unit harness `unit/run_unit.sh` runs on clang4 only (headers lack
  `ec_cir_error` on the Mac, BSD `od`): `UNIT_BUILD=build/gcc-cir
  CXX=g++`. The stale `run_cases.sh` and `cases/` were deleted in M6.1b. `asm_cmp.sh` and `perf_ir.sh` default to 12 jobs.
- The prefix bit `ecil_inline_specifier`: if the local-class keep is ever
  narrowed, check `template_pattern_has_inline_specifier` (H4 §5).
- `loop_condition` drops a comma's left operands only when
  `expression_is_pure`; revisit if that changes (H4 §5).
- Region keeps cost about 17% of FE peak on the template TU and no single
  reason is removable (`research/m5_writer.md` §6). The C++17 purity rule
  spills more than needed (a cost, not a defect) (H2 §5).
- The `builtin_defs.h` generator does not regenerate from checked-in data
  (`research/builtin_table_regen.md`; FE maintenance) (H2 §5).
- Open question (M6.1b R1; M6.1c item C3): the writer sends `C_INT` on an
  opaque `_BitInt` type and the library reports it unsupported; should
  the writer diagnose it first?
- A C initializer differential fuzz against gcc (C11 6.7.9) was never done
  (H1 §5).

**Linkage**
- CWG2387, settled in M5.1b: under CIR, GNU mode 15 and later gives const
  variable-template instances external linkage, as g++ 15 and clang do
  (`GNU_CONST_VAR_TEMPL_INTERNAL`, `templates.c`); other configurations
  and older GNU modes keep internal linkage, and CIR writes no `L` for an
  internal instance in GNU mode. It stays CIR-only (decision 28a).

**Library**
- L2's call-site sort (`order_always_inline_uses`) is exercised only by
  the pinned chunk-identity runs; small lit streams already have use
  lists in program order (M5.1b).
- A new lowering that reads a callee's body must be told to the chunker
  (`inline_bodies_`, `chunk.cpp`; the catch-copy thunk is the one case)
  (H4 §5).
- `a_entity::op` points at erased operations after chunking; nothing
  dereferences it (H4 §5).
- Strict validation: the validator does not track operand types, so some
  contract checks live only in the emitter; dropped lazy bodies get only
  the reader's checks (H1 §5, H4 §1.1).
- Left unchecked by M6.1d's reviews and closure audit (they are in the
  queue of SEC-2, `security.md` §3): the alignment of byval arguments
  and whether chunked lowering keeps the attributes of globals (review
  R3, the P-20 area); chunked lowering of sliced chains; a build without
  LLVM assertions; a denser throws encoding.
- At -O2 the stream of SEC-D3-5's second shape (300 nested do-loops with
  18,000 switches) hits an LLVM SimplifyCFG assertion that crash recovery
  turns into a diagnosed error (exit 9; M6.1d). Not looked into; M6.10.
- A throw's cleanup scope (`materialize_throws`, `eh.cpp`) stays open
  after THROW_END while the validator stops counting the THROW: many
  throw statements in a row in one block may nest scopes that the depth
  cap does not count (found by reading, at the M6.1e planning). M6.2's TS
  measured it: real but beyond the depth cap's reach. N throws in a row
  keep the counted depth at 2; the time is linear up to about 4,096 throws
  and then grows 3× and 7.7× per doubling, all in the CIR-to-LLVM
  lowering (0.35 s at 200 KB, 10 s at about 1 MB; P-22, Medium; the fix
  is M6.1e's exit budget; `research/m6_builtins.md` §3).
- At every LLVM bump re-measure: S2's object-size table and the FORTIFY
  bar (`research/m6_builtins.md` §1, §2), the theme X lowering of
  `__builtin_setjmp`/`longjmp` (§5) and the frame-level cost behind
  `ECIL_FRAME_LEVEL_MAX` (SEC-I1-5); M6.2b's V (an inlining step for
  `__va_arg_pack`) must be checked against the new inliner.

**Tests and gates**
- The front end on the big synthetic units rose at M6.2 to +0.22% (C)
  and +0.52% (C++) over `m61c-base-perf.json`, from M6.1d's +0.14% and
  +0.31%. M6.2's new writer code costs 0 Ir there (callgrind: it runs
  only for builtin calls); the cause is not known (code layout of
  `do_call`, which grew, is a guess). An A/B callgrind against an M6.1d
  front end names it; do it in the next session that touches the
  writer's call path (M6.2b's C2), and before the 2% limit is near.
- `writer-cxx-constexpr-ctor-array-under` takes 47 to 56 s of its 180 s
  limit on clang4; it can fail on a loaded host (M6.1d).
- Since M6.R the CIR expectation files are deltas on `edg_x86_64` (main's
  expectation inheritance): an explicit `PASS` line where `edg_x86_64`
  fails and CIR passes, only for the cases the CIR configs run. Read them
  only through `edgtest.expectations` (`overlay_expectations`), never as
  full lists; a new reader that does reports PASS lines as failures.
- `imported/gnu/c/pr78468` is a stable FAIL(COMPILE) since M6.1a (the
  alloca diagnosis). A recording copy-back once dropped its line from
  `edg_x86_64_cir/imported.log`: check expectation diffs after every
  record.
- Pre-existing and unchanged by M6.1b (seen at its gate, left alone): the
  CIR mismatches `imported` `pragma-fenv_access-ms` (REQUIREMENTS NOT MET
  where a FAIL is expected) and `pragma-fp-warn` (OUTPUT MISMATCH where a
  FAIL is expected); a front-end assertion in `dr2867-2` (`il.c`
  `pop_object_lifetime_full`, with and without the M6.1b changes; for
  `main`).
- lit is not in the cir-env image. Since M6.1b (A3) the gate's `ctest`
  step mounts it read-only (`--lit-dir`, default
  `~/edg-cir-config/llvm-project/llvm/utils/lit`), configures each preset
  with `-DEDG_CIR_LIT`, and fails if lit did not run; the evidence shows
  the lit count per preset. Installing lit in the image waits for the
  next image rebuild.
- `src/error_msg.txt` is append-only, so `cir_error` and `cir_warning`
  renumber on every rebase (3601 and 3602 since M6.R). Refer to them by tag
  only.
- Writer goldens check structure only; semantic coverage comes from
  `cmp_run.sh`, probes and the corpus (H1 §5).
- Recordings over 100 KB have no output coverage; `_2p` expectations exist
  for the smoke list only (H1 §5).
- The excused-crash heuristic excuses an FE assertion the writer triggers
  inside shared FE code if the reference aborts there too (H2 §5).
- The `-j` flake of `slow-below-threshold` (random streams about +0.3%,
  about 68K instructions) was the detached guard worker's thread exit
  racing process exit under valgrind; fixed in M5.1 (the worker is never
  woken or destroyed at exit, `pipeline.cpp`). Any new detached thread
  needs the same care.
- LeakSanitizer noise: "Unable to get registers from thread" under
  `linux-cir-asan` in containers is ptrace noise (H4 §5).
- Keep these gate-tool properties: `rto-diff --documented` attributes only
  the exact documented status and variant; an `edg-cir-fe-facts` timeout
  fails; container labels are unique per run (H3 §5).

**Spec leftover** (H1 §5): the `va_list` role is never emitted.

## 6. Roadmap

### M6: remaining gaps and documentation

M6 is every gap that does not fit an earlier milestone, plus the user and
developer documentation (user, H2 §6). It was planned on 2026-11-07 in
the meta session M6.0. The scope and order are decision 55.

**Rules for the sub-milestones**

- **One session each**, about 18 to 22 sessions in all (the two audit
  sessions of decision 65 included). A session that overflows or grows
  splits into a/b without asking, and the user hears about it at its
  gate (decision 59).
- **Plans.** Each session runs from `plans/<id>-<name>.md`. Where a plan
  and the table below differ, the plan wins, and the gate updates the
  table.
- **Evidence.** Each gate updates the `support/` rows it changes
  (decision 51).
- **ECIL 1.4.**
  - The orchestrator owns it.
  - It opens at M6.2 with a reviewed contract change and stays
    additive.
  - Options that change meaning travel in the stream header (with a new
    C API version if needed). M6.1d's C API 3 is not one of them: the
    depth limit is a consumer setting, which no stream field may raise
    (decision 63).
  - It freezes at M6.12.
- **Order** (decision 66): features first. The rows below from M6.2 on
  are in running order. Each gate reports the three headline numbers of
  §0 and what it moved.
- **Rebase first** (decision 56). M6.R rebases `cir` onto `main`
  before any other M6 work. Its re-derived baselines replace
  `m51-base-*`.
- **Pin.** No planned bump (decision 60, after M6.1b's inventory). A
  milestone whose spike fails against the pinned lowering bumps once
  first and re-derives the baselines (the re-look list is §5).
- **Security.** The audits SEC-2 to SEC-4 run on Mythos in three
  windows only: the sessions M6.S2 and M6.S3 below, and M6.12
  (decision 65). No other session starts `cir-security`; each gate
  appends its standing-trigger delta to the queue in `security.md` §3,
  which also holds the policy (decision 53).

Done (what each added is the §0 table): M5.1 (2026-11-06), M6.0 (2026-11-07), M6.R and M6.1a (2026-11-08), M6.1b (2026-11-12), M6.1c (2026-11-13), M6.1d (2026-11-29), M6.2 (2026-12-07; §9). Next: M6.2b. The rows from M6.2 on are in the order they run (decision 66).

| Id | Theme | Items | Exit |
| --- | --- | --- | --- |
| M6.0 | Plan, support table, security model | Done 2026-11-07 (`e06b3419a0`) | Met |
| M6.R | Rebase onto `main` | Done 2026-11-08 (`70b1a2e326`). The two §4.8 mangler defects are not fixed on `main` (M6.5) | Met |
| M6.1a | Probes and negative tests; SEC-1 | Done 2026-11-08 (`40c1a4a04a`) | Met |
| M6.1b | SEC-1 triage, housekeeping, fuzzing | Done 2026-11-12 (`82c454e70b`). Left for later: SEC-1-5's downstream time and R3's follow-ups (M6.1c), the compact volatile aggregate form (M6.2), four array-copy shapes (M6.7), the F-full buckets (M6.10) | Met (4 clean F-format core-hours; the register is triaged) |
| M6.1c | Extended floating types; delta review | Done 2026-11-13 (`27fd29d4c6`). Left for later: the depth theme (M6.1d), the suffixed libm builtins (M6.2), the front-end defects P-9 to P-13 (the user; M6.7), P-15 (M6.1d) | Met (the sweep no longer fails on a floating constant; the delta review triaged) |
| M6.1d | Nesting depth (SEC-1-5); constant arrays (P-15) | Done 2026-11-29 (`171fe849bf`). Left for later: SEC-D3-2, the conditional-scope reuse, L1, the writer's zero-tail mirror and P-21 (M6.1e); P-17 (the user, `main`); P-18 (accepted, decision 64) | Met (a 200 KB stream packed at the limit compiles within 300 s at -O0; P-15 fixed) |
| (M6.Pb) | Dropped (user, 2026-11-12; decision 60) | No bump: the M6.1b inventory (`research/m6_pin_inventory.md`) found that the pin has what M6.2 to M6.9 need, and stack protectors and debug info are missing upstream too. A milestone whose spike fails against the pinned lowering bumps once first | Gate against the new baselines |
| M6.2 | Builtins the optimizer evaluates | Done 2026-12-07 (the commit that adds its §0 row; plan `plans/M6.2-builtins.md`, decision 67). ECIL 1.4 opened (ids 18, 19, 22 to 26; 17, 20 and 21 reserved for M6.2b). Landed: the must-land set (`__builtin_constant_p` expressible: the writer answers it); `__builtin_object_size` and `__builtin_dynamic_object_size` for whole objects; the cheap GNU builtins and theme X (prefetch, clear_cache, return and frame address, powi); `__builtin_setjmp`/`__builtin_longjmp` stay unsupported (4 of 8 corpus tests abort or hang at -O2 under plain clang). Left for later: V, C2/C3, O3 and P (M6.2b); the FORTIFY member-array and alias-wrapper gaps (no plan; §8); P-22 (M6.1e); P-25 (the user, `main`) | Met: support rows `yes` 294 → 317 (planned at most 321; `builtins.object_size` and `va_arg_pack` are M6.2b's); real-world units 6 → 10 of 15 (Boost container new; run-diff -O2 10 of 10); C corpus 1701 → 1710, C++ 1481 → 1487, 0 PASS to not-PASS; `hardening.fortify` `partial`; the sort kernel builds (codequality 0.99× clang's instructions) |
| M6.2b | Builtins, the rest (split from M6.2 at its call point 3, decision 59) | `__builtin_va_arg_pack` and `_len` (V: spike first; the writer-side expansion W is about 3 cir-writer slices and covers 8 of glibc 2.42's 12 printf-family wrappers, `research/m6_builtins.md` §6; the library-side candidate L was not spiked); `__builtin_constant_p` left to the optimizer (C2 in the writer, C3 `cir.is_constant` in the library; id 17 is reserved for it; it buys glibc's fast paths, not rows); the subobject object sizes (O3: type 1 member arrays and type 3 of known objects, the one-sided rule); P-4's compact volatile form if the user places it here (P0's design: one prefix opcode `VOLATILE_NEXT`) | Rows `builtins.va_arg_pack`, `builtins.object_size` (`yes` with O3) and, with V, the printf family of `hardening.fortify`; at most 3 corpus tests (`pr86505` with W; the other V tests need more). `hardening.fortify` keeps its member-array gap (gcc path: no writer fold reaches a wrapper's parameter) and the alias-wrapper gap unless the session plans them |
| M6.3 | Atomics | `__atomic_*`, `__sync_*`, C11 `_Atomic`, memory orders. `__builtin_clear_padding`. The x86 add-with-carry builtins. | The 12 headers planned M6.3 pass the sweep (`<atomic>`, `<thread>`, `<future>`, ...; `<regex>` also needs M6.7 items); the real-world units libstdc++ memory, Boost format and multiprecision build |
| M6.6a | `_Complex` | Arithmetic, conversions, the SysV ABI through CallConvLowering | `_Complex` rows green |
| M6.6b | Other C gaps | `#pragma STDC FENV_ACCESS ON` (diagnosed since M6.1b, P-1; row `c99.fenv_access`), VLAs, `_BitInt` parameters and bit-fields, a wide string followed by elements, address constants through casts, the `va_list` role. Optional: the "unsequenced" diagnostic. GNU range designators and flexible-array initializers are `Ext`. | Those rows green |
| M6.G | GNU vector types and inline assembly (brought forward from `Ext`, decision 66) | A spike first, against the pinned lowering: what upstream CIR has for vector types, their operators and builtins, and for inline assembly, and what ECIL 1.4 must carry. Then GNU vector types (`vector_size`, element access, operators, `__builtin_shuffle` and the conversions the corpus uses) and inline assembly (basic and extended `asm`, constraints, clobbers). The x86 intrinsic headers stay `Ext` unless the spike shows they come with the vector types. If the spike fails, both go back to `Ext` and the user hears about it | The spike's verdict; the rows `gnu_lang.vector_types`, `builtins.vector_ops` and `gnu_lang.inline_asm` green; the CIR-specific corpus failures for these two reasons (126 and 101 tests at M5.1) gone or diagnosed for a narrower reason |
| M6.7 | Standard C++ gaps | Namespace-scope `thread_local` with dynamic initialization, `std::source_location`, `__builtin_bit_cast`. The writer gaps the header sweep found: a class conditional that does not initialize a variable (`std::map`), a delegating constructor that does not call a constructor (`chrono`), an anonymous-union member with a destructor (`std::format`), an assignment to a class with reusable tail padding (`std::regex`). The gaps in `new (std::nothrow)` and array destroying delete (M6.1b fixed the common array-of-class copies, P-5; four rarer shapes stay diagnosed: a structured binding whose element copy constructor has default arguments or whose source is not a glvalue, the GNU explicit array copy, a lambda capture of an array that is not a local). Constant initialization of a `[[no_unique_address]]` member. (The extended floating types moved to M6.1c.) | Those rows green |
| M6.4a | Nothing silent | `section`, visibility and `transparent_union`: implement where cheap, otherwise diagnose; must-understand in 1.4. Diagnose `ms_abi`. `returns_twice` for the setjmp family and `vfork`. `-fwrapv` and `-fno-strict-overflow` as options. eccp warns on every gcc codegen flag it ignores (CIR-gated), for example `-g` until M6.8 and `-p`/`-pg`. | 0 `ignored` |
| M6.4b | Hardening codegen | `-fstack-protector*`, `-fstack-clash-protection`, `-fcf-protection`, `-ftrivial-auto-var-init`. If auto-var-init does not fit, ask the user about M7. | Hardening rows green, or diagnosed |
| M6.1e | Hardening: exits through cleanup scopes; finish walks | **Shelved** (decision 66): it runs just before M6.S2, after a re-check of its plan against the tree of that day. P-21, the throw-scope measurement and the tooling items T2 and T3 moved to M6.2 and were struck from its plan. Planned on 2026-12-07: `plans/M6.1e-cleanup-exits-finish-walks.md`. SEC-D3-2 (High) by a per-function exit budget, work per byte of the function (decision 65): K1 in `ecil_format.h`, the validator, the writer's exact mirror, `--cir_exit_work_per_byte` and C API 4, measured first (the exit curves and a profile of real code); the fix of the throw-scope hole of §5, if M6.2's measurement finds it real. The reuse of one conditional cleanup scope per full expression (`research/m6_cond_seq_design.md`: 217 s at 4,096 today). L1 (one shared liveness walk at `finish`, the M6.1c perf residue). The writer's zero-tail mirror (it over-charges trimmed tails). The upstream report for the user to file. No Mythos: cir-review's interim review, and the delta joins SEC-2's queue. May split: the scope reuse and L1 then become M6.1f | SEC-D3-2 "Fixed (M6.1e; non-Mythos; closure at SEC-2)" with no real code within 8x of the default; `cxx_cond_seq` at 4,096 under 60 s at -O0; iostream and circular_buffer within 1% of M6.R |
| M6.S2 | Mythos window 1: SEC-2 | A session of its own, with no feature work (decision 65). The semantics audit on Mythos, on a frozen snapshot: the builtins and facts of the feature sessions before it (M6.2, M6.3, M6.6a, M6.6b, M6.G, M6.7, M6.4a, M6.4b), and the queue of `security.md` §3 (the reader, validator, C API and pipeline changes since the `close-m61d` snapshot: M6.1c's, M6.1d's later ones, M6.1e's exit budget and C API 4, ECIL 1.4 as opened; what `close-m61d` did not cover; the fuzzer's findings). Then its fixes and a Mythos re-check of them, inside the window. Its planning session adds the id to `make_support.py`; the sandbox wrapper accepts the audit names `sec2` and, for the re-check, `delta-*` | The audit triaged; every "closure at SEC-2" row confirmed; 0 open critical or high findings without a scheduled disposition |
| M6.5 | Code quality, attributes, mangling | `llvm.mem*` intrinsics (revisits decision 35). GNU `nonnull` into the mask. `memcmp` facts. `FINAL`. The 27 `_ZdlPvm`/`_ZdlPv` cases and `_ZdaPvm`. Destructor NOTHROW under `--no_exceptions`. Extern `thread_local` purity. Clang-mode `sr`. The §4.8 mangler defects, fixed for every back end unless `main` already has them (decision 56). Route B of M6.1d (no `cir.scope` op for a block at all; it changes assembly, so it was left out there). If real code reaches M6.1e's exit budget and upstream has not fixed its cleanup-scope flattening: the library's own flattening (decision 65). | Fewer attr-diff checked rows; codequality 1.00× |
| M6.8 | Debug info I | Design first (library work; skippable supp keys; chunk identity, decision 13). Then `-g` in the stream header, line tables, one `DICompileUnit` per TU, `-fdebug-prefix-map`. | gdb steps through the smoke tests |
| M6.9 | Debug info II | Types, variables, scopes; a gdb harness | gdb prints locals and classes |
| M6.10 | Correctness and robustness | Csmith or YARPGen differential runs against gcc at -O0 and -O2. The C initializer differential fuzz (§5). Operand types in the validator; the M6.1b F-full buckets it closes: `type G-id N has no type object`, the "Cannot get layout of incomplete records" assertion, `IntType` `verifyInvariants`, two external entities with the same final name, F-full run 1's "no data layout for `!cir.func`" (its input was not kept), and from the final F-full run the "invalid bits set in bit enum" and `cast<Ty>` incompatible-type assertions. The F-full bucket of M6.1d, "function defined by the stream, no body emitted" (the decision-12 internal error; 8 hits in 1 core-hour). The SimplifyCFG assertion of §5. Whether the fuzz harness (`cir_src/fuzz/`) becomes a gate step. | No unexplained differences |
| M6.S3 | Mythos window 2: SEC-3 | A session of its own, as M6.S2. The format audit on Mythos: the reader delta of ECIL 1.4 (builtins, atomics, must-understand facts, the C gaps, debug supp keys), the M6.10 validator, the M6.4b hardening output, DWARF privacy, and the queue since M6.S2. Then its fixes and their Mythos re-check | The audit triaged; every "closure at SEC-3" row confirmed; 0 open critical or high findings without a scheduled disposition |
| M6.11 | Documentation | User guide in `doc/source/cir_be.rst` (use, options, the support table, diagnostics, limits, security); developer guide from `design.md` and `cookbook.md` | `make -C doc dirhtml SPHINXOPTS="-W"` passes; cir-review approves |
| M6.12 | Mythos window 3: SEC-4 and the M6 gate | The release audit on Mythos, its fixes and their Mythos re-check; every "closure at SEC-n" row confirmed; 1.4 freezes; the full milestone gate | Full gate; 0 open critical or high findings |

### M7: release and platforms

Microsoft mode, native Windows, the release FE macro pins (decision 40),
macOS universal and `-static` builds; AArch64 and other targets once
upstream CallConvLowering supports them (H1 §6, H2 §6). Also: what a
release build of `libedg_cir` is (then `EDG_CIR_TEST_HOOKS` defaults to
OFF).

### After M7

Coroutines (EDG's C-generating back end cannot do them either) and C++20
modules (`cpfe-cir` rejects `--modules`) (decision 55).

### Extensions

After standard C++: GNU extensions, then MSVC extensions (brief). Each
needs its own format addition and review (H1 §6, H2 §6).

## 7. Process

### 7.1 Team and ownership

Agent types: `cir-config`, `cir-writer`, `cir-lib` (Sonnet implementers),
`cir-review` (read-only Opus reviewer) and `cir-security` (read-only Mythos
auditor; started only in a Mythos window, decision 65), defined in
`~/.claude/agents/cir-*.md`. Continue an agent with
`SendMessage`. The definitions do not name the checkout: every brief gives
its absolute path (§0). The orchestrator's Fable advisor is the `advisor`
tool; it takes no parameters and reads the orchestrator's transcript.

| Owner | Files (exclusive write) |
| --- | --- |
| orchestrator | `cir_src/doc/{brief,project,design,ecil_format}.md`, `cir_src/doc/archive/**`, `cir_src/doc/{research/README.md,cookbook.md}`, the contracts `cir_src/include/edg_cir/{ecil_format.h,edg_cir.h}`, `cir_src/LLVM_REVISION`; outside the repo `~/.claude/agents/cir-*.md` and the memory notes |
| cir-config | `dev_tools/bin/{cpfe-cir-2p,edg-cir-*}`, the CIR files in `tests/.edgy/**`, `tests/expectations/edg_x86_64_cir*/**` and any non-CIR `tests/expectations/edg_x86_*` re-recording an approved ungated FE change needs, `bases/docker/cir-env/**`, `dev_tools/docker/{llvm-cir,cir-env}/**`, the CIR helpers in `dev_tools/pylibs/edgdocker/__init__.py`, the CIR hunks of `util/eccp.sh`, the CIR options in `src/cmd_line.{c,h}`, the clang4 trees and images, the pin inventory `cir_src/doc/research/m6_pin_inventory.md` (M6.1b) |
| cir-writer | `src/ecil_*`, `src/cir_be.*`, the CIR-gated FE hooks (`mem_manage.c`, `scope_stk.c`, `fe_wrapup.c`, `error.c`, `class_decl.c`, `decl_spec.c`, `decls.c`, `symbol_tbl.{h,c}`, `mem_tables.h`, the CIR helpers in `lower_name.c`, the triple call in `fe_init.c`, the `FENV_ACCESS` warning in `preproc.c` (M6.1b), the `__builtin_constant_p` fold flag in `target.c` (M6.2, decision 67)); in M5.1 also `attribute.c`, the `lower_name.c` mangler, the `macro.c` `__has_builtin` values (ungated) and the CWG2387 macro in `templates.c`; `dev_tools/builtins/generate-libc-builtins.py` and `src/builtin_libc_attrs.h`; `cir_src/test/writer/**`, `tests/tests/cir/writer/**`, the new mangling test under `tests/tests/edg/`, `cir_src/doc/writer.md` |
| cir-lib | `cir_src/**` except the orchestrator's files, `cir_src/test/writer/**` and the M6 carve-outs below (this includes the fuzz harness `cir_src/fuzz/**` and the UBSan preset, M6.1b; `research/m6_pin_inventory.md` is cir-config's); `tests/tests/cir/cirgen/**` |

M6 carve-outs (user, 2026-11-07; the `features/` split and the sandbox, 2026-11-08):

- **Orchestrator:** `cir_src/doc/{security.md,support/README.md}`, `cir_src/doc/{plans,reports}/**` (user, 2026-11-12) and `cir_src/doc/exsum/**` except `exsum/support.svg`; outside the repo `~/.claude/hooks/*cir_security*`, `~/.claude/hooks/cir-security-*` and the cir-security PreToolUse entry in `~/.claude/settings.json` (deleting it silently turns the guard off).
- **cir-config:**
  - `cir_src/doc/support/make_support.py` and its rendered outputs: `support.md`, `doc/source/cir_support.inc` and `exsum/support.svg`.
  - `doc/source/cir_*.rst`, `doc/source/_static/cir_support.css`, and the CIR lines in `doc/source/{conf.py,index.rst}`.
  - `tests/tests/cir/features/libstdcxx/**` and `cir_src/doc/support/libstdcxx.json` (user, 2026-11-08).
  - `dev_tools/bin/edg-cir-sandbox` and its install and scratch on clang4 (`~/cir-sec/`, `~/cir-sec-scratch/`).
  - In M6.2 only (decision 67): the one re-record of every dump golden under `tests/tests/cir/` for the ECIL 1.4 version line, across the usual owners.
- **cir-writer:** `cir_src/doc/support/cxx.json`; `tests/tests/cir/features/cxx/**` (user, 2026-11-08).
- **cir-lib:** the other `cir_src/doc/support/*.json`; `tests/tests/cir/features/{c,gnu,builtins,codegen,hardening,platforms}/**` (user, 2026-11-08).
- **cir-security** (read-only, Mythos; only in a Mythos window): nothing.

Changes entries: since M5.1 they follow main's workflow (user,
2026-11-06): one file per entry in `src/pending_changes/*.txt` (main's
`CONTRIBUTING.md` "Changes Entries"; checked with main's
`edg-collect-changes --check`), never a direct edit of `src/Changes`; one
CIR entry per gate, written by cir-config (cir-writer adds to it).
Ungated FE changes get their own ordinary entries written as release
notes. A CIR entry has no GitHub issue yet, so its tag block is `[]`,
which main's checker rejects until it names a `GH #N`. The older CIR
entries move into pending files in M6.R; their tags stay open (decision
56). Every `Changes` file and entry stays valid UTF-8.

### 7.2 Rules

- AGENTS.md and `doc/source/code_style.rst` apply (`cir_src` uses the EDG
  style adapted to C++17; MLIR calls stay camelCase).
- Implementers stop and report any question that changes the contract,
  changes FE behavior outside CIR gating, touches shared tooling, changes
  scope, or has more than one reasonable answer. The orchestrator batches
  these for the user.
- Prototypes and spikes stay out of every commit.
- Never touch the git stash or files another session left in the working
  tree; stage explicit paths only.

### 7.3 Reviews

- Every review reads a frozen snapshot under `build/review-snap-*`.
- Every slice and every hardening round gets an incremental review; fixes
  are re-reviewed; the final review covers only the delta since the last
  one.
- Run the ASan preset for every library change; measure the release FE.
- Outside a Mythos window (decision 65), a session that changes the
  reader, the validator, the C API, crash recovery, file I/O or the
  stream header gives one of its reviews a security part: cir-review's
  interim delta review, with the auditor's questions and its findings
  marked non-Mythos (`SEC-I<n>-k` in `security.md` §5). At the gate the
  orchestrator appends the delta to the next window's queue.

### 7.4 Context budget (every session)

- The orchestrator reads `brief.md` and this file (§6 holds the session's
  items and gate criteria); `cookbook.md` and anything else on demand, in
  line ranges.
- Assignments point at files and sections instead of pasting them.
- Agent reports are at most 40 lines (outcome, files changed, commands
  with one-line results, open issues); details go to
  `.tmp/<milestone>/s<N>/<agent>-<item>.md` (not committed).
- cir-review's report is at most one page; pass its path on, do not
  restate it.
- The orchestrator reads only the step table and summary of gate
  evidence; the owning agent triages its own failures.
- Long jobs run detached on clang4 with exit files; wait with a monitor,
  never by polling in the conversation.
- Per session: one gate commit (session 1 of M5.1: two), at most three
  reviews by cir-review, no run of cir-security outside a Mythos window
  and at most two full runs plus the re-check of the fixes inside one
  (decision 65), at most two fix rounds per assignment before asking the
  user. The
  advisor is called at the points the plan names, with the deciding facts
  stated in the conversation first.
- From M6, scratch notes go to `.tmp/m6/s<N>/` in the `cir` checkout
  (M6.2 is `s7`; `s6` is the shelved M6.1e's and holds the carried
  `inputs/`, §1). They are deleted when the next session is planned
  (decision 59): what must survive goes into a tracked doc at the gate.
- When context runs low: write `.tmp/<milestone>/s<N>/resume.md` (state, running
  jobs, next steps) and an "in progress" line in §0 first.
- Test budget (user, 2026-11-29: "we are doing wasteful amounts of testing"):
  each plan states its test budget up front. One corpus identity run per
  batch of fixes, not per fix; single runs unless a decision sits near a
  bar; the lean perf step for non-milestone gates; no day/day32 when
  identity proves every FE change CIR-gated; at most the planned reviews.
- Background waits always have a timeout, and an agent that stays
  "waiting on background work" for more than an hour gets checked on the
  host (M6.1d lost 16 h to a job that never started).

## 8. Open questions for the user

From M6.2's gate (2026-12-07; `.tmp/m6/s7/resume.md` has the detail):
1. **P-4's compact volatile form:** M6.2b or with M6.G? It moves no
   headline number (its corpus tests are vector tests).
2. **M6.2b:** its scope (§6) and its place (before M6.3, as the plan said,
   or later: it moves about 2 rows and at most 3 corpus tests).
3. **`hardening.fortify`'s member-array gap** has no planned fix: gcc
   answers glibc's type 1 query after inlining, which neither the writer
   nor LLVM's `objectsize` can. Re-plan it (`Ext`, M7) or accept it.
4. **The printf-family FORTIFY wrappers are dropped without a warning**
   (the drop is in a system header), so FORTIFY is silently off for them
   until M6.2b: make the drop audible now, or leave it for M6.4a
   ("nothing silent").
5. **Medium findings needing an accepted disposition:** P-22 (the
   throw-sequence slowdown, scheduled M6.1e) and, for the record, SEC-I1-1
   and SEC-I1-6 (both fixed in M6.2; closure at SEC-2).
6. **P-25** (`reports/`), a front-end defect for `main`.

Earlier answers: the M6.2 planning session answered M6.2's scope (decision
67); its plan lists what stops the session and comes back to the user (a
correct program that aborts under FORTIFY and cannot be fixed in two
rounds; a front-end defect of every configuration). The M6.1e planning
session answered SEC-D3-2 and the Mythos
schedule (decision 65). M6.1e may bring two back (its plan, "Risks and
stop conditions"): real code within 8x of the exit budget's default, or a
realistic probe rejected at it; and the throw-scope hole of §5, if
neither of its fixes fits inside the ECIL 1.3 freeze. When the user can
arrange Mythos, the next window is M6.S2, after the feature sessions
and M6.1e (decision 66).

## 9. Latest gate evidence

**M6.2** (lean gate, clang4, tree `m6r-int`, 2026-12-07 22:13 to 23:41
CET; evidence `m6r-int/.tmp/gate-860831a63160c1ade2d3487f49a34dda63536d48/`).
`edg-cir-gate-evidence --lean
writer,library,shared-src,tests,tests-triage,goldens,tooling,support,linkage,lazy,chunk,crashes,stress`
with `--changed-files` from `cd6d8023fe` (1264 files), on the index tree
`860831a631` streamed to the box (no extraction on the Mac), against
`identity-m61c`, `m6r-base-status`, `m61d-base-asm`, `m61c-base-cpp-asm` and
`m61c-base-perf.json`; 28 steps.

- **Green, 26 of 28:** build, identity (720 files over 4 presets
  identical), isolation, cir-suite (1042/1042 in both configurations),
  corpus (1710/2561, 0 crashes, 0 PASS to not-PASS), modes, stress,
  writer-stress, ctest (5 presets with lit: 361 of 362, `tee-hook-off` is
  unsupported where the hooks are on; the release preset 348, its 14 hook
  tests unsupported), perf (lean, the six pinned units at -O0: the front end
  within +0.07%, the library -0.85% to +0.40%, the largest being
  `libstdcxx/chrono`'s 90.16 to 90.52 million; the limit is 2%), cpp-corpus
  (1487/1823 in both configurations, 0 PASS to not-PASS), cpp-modes,
  cpp-writer-stress, cpp-stress, poison, crash-sweep (0 problems), symbols,
  mixed-tu (118/118 with g++ and clang), m4-stress, opt-corpus (the -O2
  "worse" counts of M6.1d, 14 C and 8 C++; FAIL to PASS 70 C and 8 C++, a
  superset of M6.1d's: the new four are three object-size folds and
  `sibcall-6`), tools-test (402), lazy-identity, chunk-identity, chunk-rss
  (52.0% against 55%), slow-below-threshold (+0.0021%), support-sweep
  (`--gate M6.2`, 0 errors, 0 warnings).
- **Attributed (red by design, the pre-registered classes):** asm-diff
  2530 identical, 17 differ (the object-size tests
  `builtin-(dynamic-)object-size-7/8/9/12-16` and `pr39343`: `llvm.objectsize`
  folds at -O0), 17 newly compile (`builtins-55`, `-57`, `pr28796-1`, `-2`,
  `pr78468`, `store_merging_19`, `builtin-integral-1`, `builtin-math-3`,
  `builtin-minmax-1`, `builtin-round-roundevenf128`, `builtin-rounding-1`,
  `type-generic-1`, `builtin-prefetch-1`, `builtins-52`, `builtins-64`,
  `pr19402-2`, `sibcall-6`); cpp-asm-diff 1952 identical, 0 differ (P-21's
  class is empty: no corpus file throws a type aligned above 16), 6 newly
  compile. The baselines `m62-base-asm`, `m62-base-cpp-asm` and
  `m62-base-status` were cut from this evidence (`cookbook.md`).
- **Newly compiling, still failing** (none is wrong output): nine C tests
  fail to link on gcc's unfolded `link_error` calls (`pr28796-1`,
  `builtins-52`, `-55`, `-57`, `builtin-integral-1`, `builtin-math-3`,
  `builtin-minmax-1`, `builtin-round-roundevenf128`, `builtin-rounding-1`;
  `research/m6_builtins.md` §4); `sibcall-6` aborts at -O0 as g++ -O0 does
  (it needs the tail call) and passes at -O2.
- **Tests that became PASS** (none stopped): C `builtin-dynamic-object-size-12`,
  `builtin-object-size-12`, `builtin-prefetch-1`, `builtins-64`, `pr19402-2`,
  `pr28796-2`, `pr78468`, `store_merging_19`, `torture/type-generic-1`; C++
  `cpp1y/constexpr-86524`, `cpp1z/aligned-new2`, `opt/pr102970`,
  `torture/pr103266`, `torture/type-generic-1`, `tree-ssa/pr112711`.
- **After the gate, same tree:** codequality (10 of 10 kernels build,
  `sort` included; 0.99x clang's instructions, 1.01x its text); the 15
  real-world units: 10 compile at -O0 and -O2 (Boost container new), and
  `edg-cir-run-diff -O2` passes on all 10; the unit streams are the size of
  batch 1's (no growth to attribute); the big front-end rows
  (`edg-cir-perf --only big,cxx --levels 0,2` against `m61c-base-perf.json`):
  the front end (`2p-fe`) +0.221% on the big C unit and +0.518% on the
  C++ one at -O0 (+0.219% and +0.517% at -O2), against M6.1d's +0.14% and
  +0.31% on the same baseline: the writer's new per-call work costs about
  0.1 and 0.2 points more, within the 2% limit. Not attributed: a
  callgrind of the big C++ unit (567 million Ir) puts 0 Ir in M6.2's new
  writer helpers (they run only for a builtin call, and the unit has
  none); `do_call` is 2.76% inclusive (§5). Measured
  with the `measure_big` code of `edg-cir-perf` for the `2p-fe` row only:
  the full run (library rows included) was stopped after 50 minutes on a
  host at load 230; the plan asks only for the front-end rows, and the
  lean perf covers the library.
- **The commit's tree** differs from `860831a631` only in the tool
  defaults (the new baselines; tools-test 402) and docs.
- **Fuzzing, outside the gate:** F-format 1.0 core-hour (9.8 million
  executions) on `lib/format` of `fa25d18f5e`, 0 findings (`lib/format`
  did not change after it); F-full 0.5 core-hours under ASan on
  `22dbfd9be2` (81,920 runs), no sanitizer report, no timeout, only
  M6.10's known buckets.
- **Hardening runs:** F1 (the FORTIFY `mem*`/`str*` probes abort at levels
  1 to 3 in both configurations, in-bounds runs pass), F2 (both corpora with
  `-D_FORTIFY_SOURCE=2` on batch 1's tree `9b8146f4eb`: no abort, no status
  change), F3 (15 alias
  wrappers in bounds; 5 do not abort on overflow, `security.md` §4).
- **Reviews:** R1, R2 and R3 (cir-review, approve with follow-ups; all
  follow-ups done; SEC-I1-1 to -6 in `security.md` §5, closure at SEC-2).
  No Mythos (decision 65): M6.2's delta is in SEC-2's queue.
