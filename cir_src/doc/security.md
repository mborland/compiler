# Security of the CIR back end

This file holds the threat model, the audit schedule and the findings
register of the ClangIR (CIR) back end. The orchestrator owns it. Its
policy is project.md decisions 52 and 53. Reproducers and proof-of-concept
inputs stay in `.tmp/m6/` and are never committed.

## 1. Threat model

| Asset or input | Trust | Requirement |
| --- | --- | --- |
| Source code compiled by `cpfe-cir` | Untrusted | Neither the FE writer nor the library corrupts memory, recurses without bound, or hangs without bound on any input the FE accepts. Unsupported constructs are diagnosed (decision 16), never guessed. |
| ECIL bytes given to the reader (a two-process `.ecil` file, or `edg_cir_process_*`) | Untrusted as bytes | The reader and validator are memory-safe on arbitrary bytes. Malformed input is a format error, never undefined behavior. |
| Facts in a well-formed ECIL stream (NOTHROW, nonnull, noundef, dereferenceable, `CAST_NONNULL`, linkage) | Trusted, like the contents of an object file | A wrong fact may make the generated code wrong. It must never make the library memory-unsafe. The writer's facts are reviewed whenever it changes them (project.md §5). |
| The embedder of `libedg_cir` and the process environment | Trusted | Release builds still carry no hook that writes files or skips the verifier. The C API states its lifetime rules, including whether the library may be unloaded. |
| Generated code | Its users rely on it | No construct and no hardening flag is silently ignored: it is honored, or it is diagnosed. Hardening reaches parity with the distribution defaults (M6.4b). |
| The toolchain and the gate tooling | Trusted after review | The pinned llvm-project SHA; base images pinned by digest; scripts that run tests on clang4 confine them (timeouts, orphan killing, no network where possible). |

Not in scope: denial of service by inputs that are legitimately huge (the
upstream scaling limits in project.md §5 are tracked as performance items);
a malicious embedder; Microsoft mode and other targets until M7.

## 2. Severity rubric

| Severity | Meaning | Examples |
| --- | --- | --- |
| Critical | Memory corruption or code execution reachable from untrusted source or ECIL bytes; a silent miscompile that removes a safety check in correct programs | A reader out-of-bounds write; a wrong `nonnull` that deletes a null check |
| High | A silent miscompile of a correct program that does not remove a check | Missing `returns_twice` on `setjmp`; an `ms_abi` or `transparent_union` call with the wrong ABI; a wrong memory order |
| High | Memory-safety read, unbounded resource use from small inputs, a hardening flag silently ignored, or a crash recovery that hides corruption | An out-of-bounds read in the validator; `-D_FORTIFY_SOURCE` giving no protection without a warning |
| Medium | Robustness or hardening gaps that need an unusual setup or a trusted party's mistake | A debug environment hook that writes a file in release builds |
| Low | Defense in depth | Storing an explicit end bound where an invariant already holds |

Each finding gets a CWE id where one fits.

## 3. Audits

The auditor is the agent `cir-security` (`~/.claude/agents/cir-security.md`,
on the Mythos model; the user supplies the model id). Mythos is not
generally available: since project.md decision 65 (user, 2026-12-07) the
agent runs only in the three **Mythos windows** of the table below, and
no other session starts it. Its scope:

- It reads a frozen `build/review-snap-*` and never edits anything.
- It may build and run proof-of-concept inputs only in a throwaway
  container on clang4. The container runs from the `cir-env` image, with
  `--rm --network none`, CPU and memory caps, under `nice -n 10`, on a
  copy of the snapshot. It never touches shared trees or other people's
  containers.
- **Before SEC-1 (M6.1a), the sandbox becomes a wrapper on clang4.**
  Membership in the docker group is root-equivalent on that shared host, so
  instructions alone are not enough. cir-config owns the wrapper
  (`dev_tools/bin/edg-cir-sandbox`), and the agent may call only it.
  - Enforcement (user, 2026-11-08; project.md decision 58): a PreToolUse
    guard (`~/.claude/hooks/cir-security-guard.py`, the orchestrator's; it
    runs as a user-level settings hook scoped to `agent_type` cir-security
    and as the agent's frontmatter hook, and either one blocks) allows
    only Read, Grep and Glob inside the repository, plus a restricted local
    `grep`, since this harness has no Grep or Glob tools (paths checked as
    Claude Code expands them: no `~`, no `..`, no surrounding white space,
    known input keys only), a few read-only commands, and exactly one ssh
    form that calls the wrapper, and only while the orchestrator's flag
    file `cir-security-sandbox.enabled` exists. It logs every call. Its
    fixtures are `~/.claude/hooks/test_cir_security_guard.py`; canaries
    prove it before each audit. clang4's `authorized_keys` is unchanged.
  - Limits of the guard. It fails closed on its own errors and has its
    own 10 s time limit, but a hook *timeout* lets the call through, and a
    call whose hook input carries no `agent_type` is not checked (both are
    Claude Code behavior). An allowed call still goes through the normal
    permission checks. The audit log is the cross-check.
  - The wrapper takes no docker options from its caller. A PoC script
    arrives on stdin; each run gets a fresh directory, and the wrapper
    reads results back without following symlinks. The container has two
    mounts: the built snapshot (read-only) and the run's own work
    directory. A run is killed when the scratch filesystem's free space or
    inodes run low or the run's growth passes its cap.
  - Flags: `--rm --network none --pids-limit --cap-drop ALL --security-opt
    no-new-privileges --user --init`, CPU and memory caps, and a `timeout`
    inside the container, so a killed client cannot orphan it.
  - Mounts: no docker.sock. Two host mounts: the built snapshot
    (read-only) and the run's work directory; the toolchain is the
    image's own.
  - It documents how the snapshot reaches clang4.
- It reports each finding confirmed, with its reproducer.

**The windows.** A window is a session of its own, with no feature work:
the audit on a frozen snapshot, its fixes, and a Mythos re-check of those
fixes, all inside the window (at most two full runs and the re-check).
If Mythos is missing when a window is due, the window moves: ask the
user. cir-review does not stand in for a scheduled audit, and SEC-4 must
run on Mythos.

| Audit | When | Scope |
| --- | --- | --- |
| SEC-1 Baseline | At the start of M6.1a, on a snapshot of the rebased tree (after M6.R); triaged in M6.1b | The whole surface: the reader and validator; the C API (lifetime, dlclose); crash recovery (decision 15: audit it, do not change it); file I/O and environment hooks; trusted facts; the FE writer on untrusted source (count truncation, recursion); `util/eccp.sh` and `cpfe-cir-2p`; the gate tooling on clang4; the supply chain |
| SEC-2 Semantics | Mythos window 1: the session M6.S2, after the feature sessions and M6.1e (project.md decision 66) | The queue below; the builtins and facts of M6.2 and M6.3 (`llvm.is.constant`, `llvm.objectsize`, memory orders, `__builtin_clear_padding`); the M6.1c reader and validator changes (M6.1b's are reviewed in M6.1c, `delta-m61b`); M6.1d's reader, validator, C API and pipeline changes made after the snapshot of its closure audit (`close-m61d`: the sentinel function, the registered-cleanup count, the slice checks); the fuzzer's findings |
| SEC-3 Format | Mythos window 2: the session M6.S3, after M6.10 | The queue since M6.S2; the reader delta of ECIL 1.4 (builtins, atomics, must-understand facts, the C gaps, debug supp keys); the M6.10 validator; the M6.4b hardening output; DWARF privacy (paths, prefix maps) |
| SEC-4 Release | Mythos window 3: M6.12; it blocks the M6 gate | Everything since SEC-1; every "closure at SEC-n" row of §5; the security claims in the docs; the supply chain again |

**Between windows: the standing trigger.** These areas are the standing
trigger:

- the reader and validator;
- the C API;
- crash recovery;
- file I/O;
- the stream header.

A session outside a window that changes one of them gives one of its
cir-review reviews a security part, the *interim delta review*: the
auditor's questions on that delta, read statically from the review
snapshot, with no sandbox. Its findings enter §5 as `SEC-I<n>-k`, marked
"non-Mythos (interim)". At its gate the session appends the delta to the
queue below (the commit, the files, what the interim review did and did
not cover). A critical or high finding fixed between windows reads
"Fixed (M6.x; non-Mythos; closure at SEC-n)" until the window confirms
it.

**The queue for M6.S2 (SEC-2).** Not yet read by Mythos:

- M6.1c's reader and validator changes (`27fd29d4c6`; decision 61);
- M6.1d's reader, validator, C API and pipeline changes made after the
  snapshot of `close-m61d` (tree `f680f72de4`; in `171fe849bf`): the
  sentinel function, the registered-cleanup count, the slice checks
  (the fixes of SEC-D3-1, -3, -4 and -5 among them; reviews R2 and R3 of
  M6.1d covered them);
- what `close-m61d` did not cover: the gate-tooling diffs,
  `scripts/depth-curves.py`, a build without LLVM assertions, chunked
  lowering of sliced chains, a denser throws encoding; and what review
  R3 of M6.1d left unchecked: the alignment of byval arguments, and
  whether chunked lowering keeps the attributes of globals;
- the feature sessions before the window (project.md decision 66: M6.2
  (and M6.2b if it splits), M6.3, M6.6a, M6.6b, M6.G, M6.7, M6.4a,
  M6.4b), each appended at its gate, with ECIL 1.4 as it grows;
- M6.2's delta (appended at its gate; commit in project.md §0): ECIL 1.4
  as opened (the builtin table `ECIL_BUILTINS` with the `nargs` and minor
  gate in the validator; ids 18, 19 and 22 to 26 with their emitter
  checks; `ECIL_FRAME_LEVEL_MAX`), the reader and emitter files
  `lib/format/ecil_{schema,decode}.cpp`, `ecil_reader.h`,
  `lib/cirgen/{expr.cpp,CIRCompat.h,eh.cpp,globals.cpp}`, and the writer's
  object-size, alloca and builtin paths in `src/ecil_code.c`. cir-review's
  interim reviews R1 and R2 (non-Mythos) covered the reader and validator
  delta, the emitter checks and their bounds, the one-sided object-size
  rule and the unevaluated-operand rule (SEC-I1-1 to -5); they did not
  run anything, did not see the front end's IL shapes, and did not read
  LLVM's lowering of `llvm.objectsize` and `powi` beyond the source. The
  counted F-format fuzz (1 core-hour, 9.8 million executions) found
  nothing, and F-full (0.5 core-hour under ASan) only M6.10's buckets.
  R3 asked SEC-2 to read these semantics items too: the copy of a
  placement operand kept for the placement delete (`do_new_delete`); the
  half-precision bit operations and the libm conversions (`iround`,
  `irint`, the rounding family, the suffixed forms); the rule that puts
  `nobuiltin` on always_inline kept bodies; and the bitcast check of
  SEC-I1-6;
- M6.1e's delta, the last before the window (appended at its gate): the
  exit budget in the validator, the writer's mirror, the option and the
  C API version; the conditional-scope reuse; the decision-12 block
  after L1; the throw-scope fix, if there is one.

The earlier Mythos reports (SEC-1, `delta-m61a`, `delta-m61b`,
`close-m61d`) are the window's input; their findings are in §5.

**Policy.**

- **Scheduled gaps.** A finding that matches a gap already scheduled has
  that gap's planned gate as its disposition, and is tracked to it. The
  scheduled gaps are a support table row (`ignored`, `no` or
  `unverified`, with `planned`) or an observation in §4. Example: the
  `_FORTIFY_SOURCE` gap is High, and M6.2 closes it: for `mem*` and
  `str*` by real object sizes (done in M6.2), and for the printf family
  only with `__builtin_va_arg_pack`, which moved to M6.2b with the
  member-array and alias-wrapper gaps (the row `hardening.fortify` is
  `partial` since M6.2, planned M6.2b; §4).
- **Preemption.** Any other critical finding, and any other high finding
  of memory safety or of wrong generated code, preempts the next session.
  A high finding that is only slow compilation or memory use on hostile
  or extreme input does not (user, 2026-12-07, project.md decision 66:
  "slow on hostile input isn't as big a deal as miss compilation"): its
  disposition is the hardening session before the next Mythos window.
- **Gates.**
  - Every M6.x gate needs 0 open critical or high findings without a
    scheduled disposition.
  - The milestone gate (M6.12, the full gate) needs 0 open critical or
    high findings at all, and every "closure at SEC-n" confirmed by a
    window.
- **Medium findings** need a disposition the user accepts.
- Every fix gets a regression test, normally the reproducer turned into a
  test by the owning implementer.

## 4. Observations before SEC-1

These come from the M6.0 research (three Sonnet agents, checked by
cir-review). They are input for SEC-1, not findings.

| Area | Observation | First estimate |
| --- | --- | --- |
| Fuzzing | No fuzz harness exists. 491 fixture files test malformed input, but nothing mutates bytes. The harness must run with `EDG_CIR_NO_GUARD`, because crash recovery turns crashes into diagnostics (M6.1b). libFuzzer is not in the llvm-cir image; the `EDG_CIR_FORMAT_ONLY` build needs no LLVM. | High (missing assurance) |
| Validator | It does not track operand types, so some contract checks live only in the emitter (project.md §5). Memory safety on arbitrary bytes rests on the emitter, the always-on MLIR verifier and an assertions-enabled LLVM (M6.10). | Medium |
| Generated code | Since M6.2 `__builtin_object_size` is `llvm.objectsize` of the whole object, so `-D_FORTIFY_SOURCE` protects `mem*` and `str*` at levels 1 to 3 (`features/hardening/`); `hardening.fortify` is `partial` with three gaps, planned M6.2b: the type 1 (member array) checks of levels 2 and 3 see the whole object; the printf family and `open` are not protected, because their `__va_arg_pack` wrappers are dropped, silently since the warning is in a system header; and the alias wrappers `read`, `getcwd`, `gethostname`, `readlink` and `mbstowcs` do not abort (`fread`, `fgets` and `recv` do). There is no stack protector, CET or stack-clash protection (M6.4b). `-fwrapv` cannot be set from the command line (M6.4a). `section`, visibility, `transparent_union` and `ms_abi` are ignored without a diagnostic. `setjmp`, `sigsetjmp` and `vfork` get no `returns_twice` (M6.4a). eccp passes `-g` only to the assembler step, silently. eccp rejects other unknown `-f*` flags (`util/eccp.sh:2341`), which is diagnosed, not silent. | High |
| Environment hooks | `EDG_CIR_TEE` (`session.cpp:303`) opens any path with `fopen(path, "wb")` in every build. `EDG_CIR_NO_VERIFY` (`pipeline.cpp:487`) skips the verifier. Neither is behind `EDG_CIR_TEST_HOOKS`, whose default is ON; only `linux-cir-release` turns it off (M6.1b gates both; the default flips once M7 defines a release build). | Medium |
| C API | Nothing says "never dlclose" and there is no `-z nodelete`, but a detached worker thread and the process-global handlers outlive any session (M6.1b). The header says decoding runs on the caller's thread, while `session.cpp` decodes on the worker. | Medium |
| Crash recovery | It longjmps out of signal handlers (LLVM `CrashRecoveryContext`, decision 15), and it changes sigactions without atomicity. A poisoned session is leaked on purpose. | Audit item |
| Reader | `next_array_element` re-decodes elements that `decode_operand` already bounded (cir-review: safe). The 1 GiB `max_frame` buffers only as bytes arrive, so it cannot amplify memory. | Low |
| Supply chain | `edgcpp/dev-env:latest` and `fedora:43` are not pinned by digest. | Medium |
| Two-process files | `cpfe-cir-2p` uses `mktemp`. `src/ecil_sink.c` opens `--ecil_output` with `O_CREAT\|O_TRUNC` and no `O_NOFOLLOW`, which is normal for a compiler output path. | Low |

## 5. Findings register

SEC-1 ran on Mythos (`claude-mythos-5-1`) on 2026-11-08 against the M6.R
tree (`70b1a2e326`); its line numbers are those of the audited tree. Its
report is `.tmp/m6/s6/inputs/sec-1.md` in the `cir` checkout (carried
from session to session), beside the probe reproducers for P-1, P-2 and
P-4; its proof-of-concept runs (clang4
`~/cir-sec-scratch/sec1`, runs 1 to 4) became tests in M6.1b, and the
scratch was pruned after it. `P-n` are findings of the feature
probes (P-1 to P-8, M6.1a), of the M6.1c float probes and gate (P-9 to
P-13, P-15) and of review R2 of M6.1c (P-14). The proposed dispositions were triaged in M6.1b. The user accepted the
medium dispositions on 2026-11-12 (project.md decision 59). From M6.1b the
auditor runs on `claude-mythos-5-2`.

The M6.1b delta review `delta-m61a` (standing trigger) ran on
`claude-mythos-5-2` on 2026-11-12 against M6.1a (`40c1a4a04a`; the delta
from `70b1a2e326` in the library and the writer). It found SEC-1-1 and
SEC-1-2 fixed completely. Its findings are the `SEC-D1-k` rows; its line
numbers are those of `40c1a4a04a`, and its sandbox runs 1 to 3 (clang4
`~/cir-sec-scratch/delta-m61a/work`) were pruned after M6.1b; the inputs
that matter are tests or are quoted in the rows.

The M6.1c delta review `delta-m61b` (standing trigger; project.md decision
61) ran on `claude-mythos-5-2` on 2026-11-13 against M6.1b (`82c454e70b`;
the delta from `40c1a4a04a` in the library and the writer), statically and
then with sandbox runs 1 to 10 (clang4 `~/cir-sec-scratch/delta-m61b`,
pruned after M6.1c); its report is `.tmp/m6/s6/inputs/sec-delta-m61b.md`.
Its findings are the `SEC-D2-k` rows; its line numbers are those of
`82c454e70b`. The
reader and validator changes of M6.1c itself (the `FBITS` length rule,
the constant-leaves and vtable-group budgets) are reviewed by SEC-2 at
M6.4a; the default `max_depth` moved to M6.1d. Review R1 of M6.1c noted
for SEC-2 that `a_vcall_offset_map::add` and `find` (`abi_vtable.cpp`) are
linear, so the vcall offsets of one vtable cost O(n^2) in its slots (up to
65535) while the group budget charges n.

The M6.1d closure audit `close-m61d` (project.md decision 63) ran on
`claude-mythos-5-2` on 2026-11-28 against the first code-complete snapshot
(index tree `f680f72de4`, the delta from `ac97af438e`), statically and then
with sandbox runs 1 to 24 (clang4 `~/cir-sec-scratch/delta-close-m61d`; the
wrapper accepts only `sec*` and `delta-*` names), about 0.75 core-hours on
a build with LLVM assertions on (that scratch was pruned after M6.1d; the
audit's own streams and sources are gone). Its report is
`.tmp/m6/s6/inputs/sec-close-m61d.md` (scratch, carried from session to
session). Its findings are the `SEC-D3-k` rows (no Critical); its line
numbers are those of `f680f72de4`. The fixes made after the snapshot (the
sentinel function and its name, the registered-cleanup count, the slice
checks, the P-19 fix) were reviewed by R2 and R3 of M6.1d and go to SEC-2
for security.

| Id | Severity | CWE | Area | Summary | Status | Fixed in | Test |
| --- | --- | --- | --- | --- | --- | --- | --- |
| SEC-1-1 | Critical | CWE-121 | Library, ECIL bytes | `string_attribute` writes 16 bytes into a `uint64_t` for a `C_STRING` with 128-bit elements (`globals.cpp:978`); the validator accepts the stream; a release build exits 0 | Fixed (user, 2026-11-08) | M6.1a | `cir_src/test/cirgen/bad-c-string-int128.test`, `cir_src/test/format/fixtures/bad_c_string_int128.txt` |
| SEC-1-2 | Critical | CWE-758, CWE-476 | Library, trusted facts | The nonnull mask is shifted by 64 or more for a function with 64 or more parameters, so parameter 63 of a function that returns a reference gets `nonnull`; -O2 deletes its null check; reachable from C++ source (`signature.cpp:189`, `:326`) | Fixed (user, 2026-11-08) | M6.1a | `cir_src/test/cirgen/sec1-nonnull-param64.test`, `tests/tests/cir/cirgen/cxx-sec1-nonnull-param64.sft.cpp` |
| SEC-1-3 | High | CWE-770 | Library, ECIL bytes | `C_REPEAT` expands to the array count with no bound (`globals.cpp:1123`, `:1174`): a 134-byte stream requests 8 TiB | Fixed (M6.1b, L1): the validator bounds every selector by its array's count; the emitter charges a per-stream expansion budget (`ecil_format.md` §13.1); the writer diagnoses first | M6.1b | `cir_src/test/cirgen/bad-c-repeat-expansion-budget.test`, `bad-c-sel-sparse-budget.test`, `c-repeat-legit-and-sparse.test`, `cir_src/test/format/fixtures/bad_ref_c_sel_no_count.txt` |
| SEC-1-4 | High | CWE-20 | Validator | Unchecked layout numbers (alignments, bit-field widths, record alignment, locals of function type, zero initializers) reach LLVM assertions; a release `cir_src` build compiles out the header-inlined ones (`llvm::Align`, `APInt`), so there they are undefined behavior (raised from Medium by review R2) | Fixed (M6.1b, L2) for the layout numbers listed: alignment, bit-field, object-type and zero-value rules in the validator, `INIT_ZERO` in the emitter (`ecil_format.md` §13.1). The same class remains open beyond them: M6.1b's F-full fuzzing found five more LLVM/MLIR assertion signatures on validator-accepted streams, scheduled M6.10 (operand types in the validator; project.md §6) | M6.1b | `cir_src/test/format/fixtures/bad_ref_*` (alignment, bit-field, void and function types), `good_ref_layout_edges.txt`, `cir_src/test/cirgen/bad-cxx-init-zero-function.test` |
| SEC-1-5 | High | CWE-407 | Validator | No bracket-depth limit: a 200 KB stream of 100,000 nested blocks runs for more than 300 s (§2: unbounded resource use from a small input; raised from Medium by review R2) | Fixed (M6.1d) for nesting: the counted depth (brackets, THROW, registered cleanups; ecil_format.md §13.1) is capped at 4,096 by default on every consumer path by the rule of decisions 63 and 64; the writer diagnoses at the same depth (exact count from the K1 tables); raised only from the trusted side (`--cir_max_depth`, `edg-cir --max-depth`, C API 3). The 100,000-block reproducer is a format error in 45 ms. Library: no `cir.scope` for an empty block (Route A); dead sentinel ops first in the module so the canonicalizer and CIRSimplify do not climb from the innermost op (Route C); nested array construction lowered by the library; non-recursive destruction (D2); a CIRSimplify work guard. Cap table (packed 200 KB, best of 5 pinned, -O0): worst cxx_cond_seq 216.6 s, throws 184.5 s, cleanup_call 169.6 s, cxx_array_nest 144.5 s; 8,192 fails (throws 430 s). Residue: LLVM at -O2 (P-18, accepted) and exits through cleanup scopes (SEC-D3-2, M6.1e) | M6.1b (validator), M6.1d | `cir_src/test/cirgen/bad-depth-reproducer.test`, `depth-override.test`, `cleanup-depth-cap.test`, the sentinel canaries (`c-bottom-op`, `c-throws-nest`, `c-global-init-*`, `c-simplify-first-switch`), `d1-*`, `d2-*`; `tests/tests/cir/writer/writer-depth-*` |
| SEC-1-6 | Medium | CWE-250 | Gate tooling | edgdocker runs the test containers `--privileged` as root with the tree mounted (`edgdocker/__init__.py:451`; main's shared tooling) | Closed, not an issue: it stays as it is (user, 2026-11-12) | | |
| SEC-1-7 | Low | — | Validator, emitter | A name id 0 is "no name" to the validator but not to the emitter: a misleading internal error | Fixed (M6.1b, L4): a non-nil string id 0 is a format error | M6.1b | `cir_src/test/format/fixtures/bad_ref_sid_zero_local_name.txt`, `bad_ref_sid_zero_field_name.txt` |
| SEC-1-8 | Low | CWE-829 | Supply chain | `fedora:43` is not pinned in five Dockerfiles under `dev_tools/docker/` (§4) | Open (Low): pinned at the next image rebuild (`llvm-cir/Dockerfile` is ours; the others are main's) |  |  |
| SEC-1-9 | Low | — | Crash recovery | A poisoned session still destroys its reader (`session.cpp:320-349`) | Fixed (M6.1b, L4): a poisoned session leaks its reader, handler, emitter and module on purpose, all kept reachable | M6.1b | the ASan `capi_tests` (ctest) for the reader and handler; the emitter and module are allocated under `RunSafely`, which `lsan.supp` suppresses, so no test shows them reachable |
| P-1 | High | — | Generated code | `#pragma STDC FENV_ACCESS ON` is ignored without a diagnostic (row `c99.fenv_access`, `ignored`) | Fixed as a diagnosis (M6.1b, W2): a CIR-gated `cir_warning` at `#pragma STDC FENV_ACCESS ON`; honoring it is planned M6.6b (row `c99.fenv_access`, `no`) | M6.1b | `tests/tests/cir/writer/writer-c-fenv-access-negative.sft.c` |
| P-2 | Medium | — | Generated code | `scalar_storage_order` is ignored with only the FE's "unknown attribute" warning | Open; M6.4a (its row), accepted (user, 2026-11-12) | | |
| P-3 | Medium | — | Generated code | `trivial_abi` is ignored with only the FE's "unknown attribute" warning; the ABI differs from clang objects | Open; M6.4a (its row), accepted (user, 2026-11-12) | | |
| P-4 | High | — | Generated code | The initialization store of a volatile object is emitted non-volatile, so -O2 can drop it (row `c89.volatile_init`, `ignored`) | Fixed (M6.1b, W1) for scalars, volatile data-member pointers and automatic, temporary, `new` and member aggregates up to 256 volatile leaves; every other volatile initialization warns. The compact form for the rest was designed in M6.2 (one 1.4 prefix opcode before the initialization records; `research/m6_builtins.md` §6) and left out of it: its four corpus tests (`pr88598-1`, `-2`, `-4`, `-5`) are vector tests that wait for M6.G, so it moves no headline number; it runs in M6.2b or with M6.G, as the user decides at the M6.2 gate (row `c89.volatile_init`, `partial`). The design found a silent case: the zero before the constructor of a volatile class (`emit_zero_object` and `INIT_ZERO_BASE` under `ctor_needs_zeroing`) is a plain store and warns about nothing | M6.1b | `tests/tests/cir/writer/writer-cxx-volatile-init*.sft.cpp`, `writer-c-volatile-init.sft.c`, `writer-cxx-volatile-agg*.sft.cpp`, `cir_src/test/cirgen/c-volatile-init-store.test` |
| P-5 | High | — | Generated code | The implicit copy constructor of a class with an array of class objects calls the element copy constructor without its source (`struct S { std::string a[2]; }` copies crash) | Fixed (M6.1b, W3): implicit and defaulted copy and move constructors, lambda array captures and structured bindings of arrays copy element by element. Four rarer shapes stay diagnosed, planned M6.7 (row `cxx98.array_class_copy`, `partial`, which names them) | M6.1b | `tests/tests/cir/writer/writer-cxx-array-copy-run.sft.cpp`, `-capture-run`, `-default-arg-run`, the `writer-cxx-array-copy-*-negative` tests |
| P-6 | High | — | Generated code | Every GNU `__thread` variable was emitted without TLS (the FE records the keyword only as a declaration modifier), so a definition was one global shared by all threads; the support row's evidence did not use `__thread` | Fixed | M6.1a | `tests/tests/cir/writer/writer-gnu-thread-keyword.sft.cpp`, `writer-gnu-thread-keyword-c.sft.c` |
| P-7 | High | — | Front end (every configuration) | In `--c++26` mode a reference bound to a reference parameter gets the address of the parameter, not of its referent, in every configuration, the reference cpfe included. Found as a structured binding pack bound by reference (`auto &[...r]`, P1061; row `cxx26.structured_binding_packs`, `ignored`); the 2026-11-12 re-run showed that `const T3 &r = s;` is enough (`archive/reports/P-7-structured-binding-pack-by-reference.md`) | Fixed (user, 2026-11-12): GH #525, PR head `341b1c2757` (upstreamed as `origin/fix/525`; not yet on `main`; report archived 2026-11-13), cherry-picked onto `cir` as `b1c6c60d7c`. The fix is wider than the report: references to an `extern` reference and to one inside a static aggregate were wrong in every mode from C++11. The probe and both `gh-525` tests pass in `edg_x86_64_cir` and `edg_x86_64_cir_2p` on clang4 (2026-11-12, three tests only; no gate run) | Before M6.1b (cherry-pick) | `tests/tests/regressions/gh-525.sft.cpp`, `gh-525-negative.sft.cpp`, `tests/tests/cir/features/cxx/cxx26-structured-binding-packs.sft.cpp` |
| P-8 | High | — | Generated code | A constructor or destructor defined `__attribute__((weak))` gets no C1/D1 body: `apply_structors` (`globals.cpp`) handles only external, `weak_odr` and the discardable linkages, so up to M6.1a C1 became an `extern_weak` declaration, the link succeeded and `S s;` called address 0. M6.1b's decision-12 check turns it into an internal error. A gap in `ecil_format.md` 11.4 (found by review R2, 2026-11-12) | Fixed (M6.1b): for a weak pair C1/D1 is a weak alias of C2/D2 (`apply_structors`; chunked lowering keeps weak aliases); `ecil_format.md` 11.4 | M6.1b | `cir_src/test/cirgen/cxx-structors-weak.test` (runs at -O0 and -O2) |
| P-9 | High | CWE-681 | Front end (every configuration) | A hexadecimal floating literal of `std::float32_t` or `std::bfloat16_t` (`0x1.8p0f32`, `0x1.8p0bf16`) has the value 0: `store_hex_fp_value` stores these kinds as binary128 and they are read back as binary32; also `0x1.ffcp-15f16` is stored as `0x0200` (g++ `0x0400`). The reference cpfe prints the same values; before M6.1c CIR sent `_Float32 x = 0x1.8p0f32;` as 0 (`reports/P-9-hex-float-f32-bf16-literals.md`) | Open (front end): the user fixes it on `main` (decision 59); scheduled M6.7 (row `cxx23.extended_floating_types`; user, 2026-11-13). In CIR (M6.1c) an `f32` or `bf16` hex constant that reaches the writer is diagnosed; a use the front end folds first (`(float)0x1.8p0bf16`) and the half case stay silent (review R1) | M6.1c (CIR diagnosis) | `tests/tests/cir/features/cxx/cxx23-extended-floating-types-negative.sft.cpp` |
| P-10 | High | CWE-681 | Front end (every configuration) | A conversion of a constant to `std::bfloat16_t` is not rounded to bfloat16 (the front end holds bf16 as binary32), so folded results are wrong: `(int)(__bf16)1002` is 1002 (g++ 1000), `(__bf16)1.1f == 1.1f` is true. Narrowing a `double` or `_Float128` constant to `_Float16` rounds twice through binary32 (`(_Float16)1.00048828126` is `0x3c00`, g++ `0x3c01`). CIR cannot see either (`reports/P-10-bfloat16-and-half-constant-conversions.md`) | Open (front end): the user fixes it on `main` (decision 59); scheduled M6.7 (row `cxx23.extended_floating_types`); High for item 1 (item 2 alone would be Low; user, 2026-11-13) | | |
| P-11 | High | CWE-681 | Front end | An infinite or out-of-range constant converted to `_Float16` is 0 (`conv_host_fp_to_float16` treats any magnitude above 65504 as an error): `volatile _Float16 inf = __builtin_inf();` (warning "does not fit"), `_Float16 h = __builtin_inff();` (silent). The IL holds 0; CIR and the reference C configuration both fail the imported `float16-tg`, `-tg-2`, `-tg-3` at run time; only the reference C++ back end hides it (it re-emits the initializer) (`reports/P-11-constant-conversions-half-int128-snan.md`) | Open (front end): the user fixes it on `main` (decision 59); scheduled M6.7 with P-9 and P-10 (row `cxx23.extended_floating_types`; user, 2026-11-13) | | |
| P-12 | High | CWE-681 | Front end (every configuration) | A floating constant of 2^126 converted to `__int128` folds to a wrong value (`float`, `double`, `long double`, bf16; the reference cpfe too); imported `ext-floating14` fails at check 83 (same report) | Open (front end): the user fixes it on `main`; scheduled M6.7 (user, 2026-11-13) | | |
| P-13 | Low | — | Front end (every configuration) | A constant conversion between two types of the same format quiets a signaling NaN: `(_Float32)__builtin_nansf("")` folds to `0x7fe00000` (same report). Since M6.1c the CIR writer sends the front end's signaling-NaN bytes unchanged (it used to quiet f32 and f64 ones itself) | Open (front end): the user fixes it on `main`; scheduled M6.7 (user, 2026-11-13) | | |
| P-14 | High | — | Generated code | In the lowered form of an array constant (an element holds a pointer to a member function with a this-adjustment) the library listed only the entries the stream sent, so for an element that also holds a pointer to a data member the unlisted elements were zero bytes ("points to the first member") instead of null (-1): `struct P { void (C::*m)(); int S::*d; }; P a[4] = {{&C::g, &S::y}};` gave `a[1..3].d != nullptr` at -O0 and -O2. Pre-existing (the M6.1b library too); found by review R2 of M6.1c | Fixed (M6.1c): every element is listed when the element type has no zero form, as in the other form (`ecil_format.md` §13.1) | M6.1c | `cir_src/test/cirgen/cxx-lowered-array-null-data-member.test` |
| P-15 | High | CWE-407 | Library (upstream lowering) | A constant array of aggregates is translated to LLVM as an `insertvalue` chain, and `ConstantFoldInsertValueInstruction` rebuilds the whole array on every insertion (`ModuleTranslation::convertGlobalsAndAliases`; 99% of the time), so `lower` is O(N^2): an array of method-pointer records takes 6.6 s at 31,250 elements, 144 s at 125,000 and hours at 2,000,000, from a stream of about 600 bytes and a few lines of valid C++ under the writer's budget. M6.R and M6.1b have the same cost; the constant-leaves budget bounds memory, not this time (found by the M6.1c gate's crash-sweep, measured by cir-lib) | Fixed (M6.1d), measured per leaf kind (P0): plain records lower in bulk (2^21 leaves 4.5 s); the chain leaves (function pointers, indexed addresses, method pointers, non-null constant pointers) were quadratic (fnptr 265 s, mptr 367 s at 125,000). P2 moves any array `insertvalue` chain of more than 4,096 links, at any depth of the initializer, into private helper globals of 1,024 elements and builds the initializer once (LLVM IR identical to upstream with the threshold forced to 1, both corpora); P1 trims a lowered zero tail over 4,096 elements. At the bound: fnptr 46 s / 3.1 GiB, mptr 62 s / 4.75 GiB | M6.1d | `writer-cxx-method-pointer-repeat-under` and `writer-cxx-constexpr-ctor-array-under` (run tests again), `cir_src/test/cirgen/c-array-chain-leaves.test`, `c-array-chain-sliced.test`, `cxx-p1-*` |
| P-16 | High | — | Generated code | The unlowered form of an array constant with a zero tail of more than 8 elements becomes a packed LLVM struct (an array of the listed elements and a zero array), which has alignment 1, so a global of an over-aligned element type whose declaration carries no explicit alignment gets the struct's natural alignment instead of the type's: `struct alignas(64) S { int x; }; S a[100] = {{1}};` is emitted with `.p2align 4` instead of 6 (with an explicit `alignas` on the variable it is right). Silent wrong alignment on valid code (an ABI mismatch with g++ objects that rely on it). Pre-existing (the M6.1c library too); found by cir-lib while checking P1 in M6.1d | Fixed (M6.1d; a case of P-20, whose general fix replaced this one): the global gets the type's alignment when its constant has a split zero tail; 0 corpus files change | M6.1d | `cir_src/test/cirgen/p16-over-aligned-zero-tail` (run) |
| P-17 | High | — | Front end (every configuration) | A pointer to a member function of a non-primary base used as a default member initializer is stored with this-adjustment 0: `struct C : A, B {}; struct Q { int (C::*p)() = &C::g; };` (`g` in `B`) gives `(c.*q.p)()` on the `A` subobject, in the default configuration (generated C has `0L` against `8L` for a namespace-scope variable) and under CIR (`C_METHOD adj=0`); `reports/P-17-default-member-init-method-pointer-adjustment.md`. Found by cir-writer in M6.1d | Open (front end): for the user to fix on `main` (the standing rule for front-end defects of every configuration) | | |
| P-18 | High | CWE-407 | Upstream LLVM optimizer (-O2) | At -O2, LLVM's own passes are superlinear in the nesting of a stream under the depth cap: real nested loops (`for (...) { g(&x); ... }`) take 4.0 / 46.5 / 691 s at 250 / 500 / 1,000 deep in edg-cir and 4.5 / 50.5 / 783 s in the pinned clang -O2 (loop passes, `formLCSSARecursivelyImpl`); a 200 KB stream packed with nested array constructions at 4,096 deep runs more than 600 s, and deep conditional chains and throws spend 60 to 190 s in IPSCCP and other LLVM stages (M6.1d cap table, `research/m6_depth_curves.md`). CIR's own -O2 costs (CIRSimplify, the array lowering) were removed in M6.1d | Accepted (user, 2026-11-28, project.md decision 64): -O2 does not gate the depth cap; a documented limit shared with clang (M6.11 user guide), re-measured at every pin bump with `depth-curves.py` | | the residue rows of the M6.1d cap table |
| P-19 | High | — | Generated code | The lowered form of an array constant (an element holds a pointer to a member function with a this-adjustment) loses an over-aligned element type's alignment when the variable has no explicit alignment, as P-16 did in the unlowered form (`.p2align 4` for `alignas(64)`). Pre-existing; found by cir-lib checking P1, recorded by review R2 of M6.1d | Fixed (M6.1d; a case of P-20, whose general fix replaced this one): the lowered branch gives a variable without its own alignment the declared type's alignment when it is above 16 and above the lowered type's; 0 corpus files change | M6.1d | `cir_src/test/cirgen/cxx-p19-lowered-over-aligned.test` (run) |
| P-20 | High | — | Generated code | A global or static local of a type with an explicit `alignas` (on the type or on a member) and no alignment of its own got the alignment of its CIR type, not the declared one, in every form (P-16 and P-19 were two cases of it): `struct alignas(16) V { float x, y, z, w; }; V v = {1,2,3,4};` was aligned to 8 (g++ 16; a g++ object that loads it with `movaps` faults), `struct alignas(64) S { int x; };` globals, zero-initialized globals and static locals to 16, a record with an `alignas(32)` member to 16. The writer sends `DECL_VAR` align 0 for a type's alignment and the library set none. Pre-existing; found by review R3 of M6.1d, confirmed by cir-lib | Fixed (M6.1d): a definition with align 0 gets the declared type's alignment when it exceeds what the x86 back end gives the CIR type (`set_declared_alignment`; it replaces the P-16 and P-19 special cases); 6 C corpus files change, only by raised alignments | M6.1d | `cir_src/test/cirgen/cxx-overalign-globals.test` (run; with P-16's and P-19's tests) |
| P-21 | Low | — | Generated code | `THROW_BEGIN` assumed alignment max(type alignment, 16) for the `__cxa_allocate_exception` result (`eh.cpp:453-454` at M6.1d), but the runtime guarantees 16 (clang assumes 16, `getExnObjectAlignment`): an exception object of a type aligned above 16 could be accessed with instructions that assume more alignment than it has. Pre-existing; found by review R3 of M6.1d | Fixed (M6.2): the exception object's alignment is the constant 16. No corpus file throws a type aligned above 16 (M6.2's batch 1: the C++ asm comparison has no difference of this class) | M6.2 | `cir_src/test/cirgen/cxx-exn-object-align.test` |
| SEC-D3-1 | High | CWE-407 | Library | The Route C sentinel was planted only in the first function with a body, so a stream of global dynamic initializers (nested blocks in `STATIC_INIT`, or `?:` nested in the true arm) kept the canonicalizer's cubic climb: 24 nests of 4,095 blocks (197 KB) ran past 330 s (closure audit `close-m61d`; also review R1) | Fixed (M6.1d): the sentinels live in a private function first in the module under a name no module symbol has, erased after the passes (unconditionally: a use check walked the whole module, +3% instructions; a reference a pass might create would fail the verifier) | M6.1d | `c-global-init-blocks-canary`, `c-global-init-ternary-true-canary` |
| SEC-D3-2 | High | CWE-407 | Library (upstream CIR lowering) | Exits that leave cleanup scopes (`goto`, early `return`, `break` past N objects with destructors) cost about (N x E)^2 in `CIRFlattenCFG`'s cleanup-scope flattening: an 8.7 KB stream at depth 2 runs past 330 s; 200 destructor locals and 200 gotos in C++ take 28 s; the pinned `clang -fclangir` the same, classic clang 0.03 s. Not bounded by the depth cap (`close-m61d`) | Open, High; deferred with M6.1e, the hardening session that now runs just before M6.S2 (user, 2026-12-07, project.md decision 66: slow compilation of hostile input does not preempt feature work). The fix planned there: a per-function exit budget, work per byte of the function, with a writer mirror and a trusted-side override (user, 2026-12-07, project.md decision 65; upstream's commit subjects show no fix through 2026-12-01, and the library cannot reroute the jumps in place). Its fix will be verified without Mythos and closed by SEC-2 | | |
| SEC-D3-3 | High | CWE-407 | Validator, K1 | Active cleanups nest (one `cir.cleanup.scope` each) but were not counted: 19,900 cleanups with a call in each (199 KB, depth 1) ran past 330 s (`close-m61d`) | Fixed (M6.1d): registered cleanups count toward the depth (validator and an exact writer mirror, `ECIL_SCOPE_REGIONS`); packed at 4,096: 170-189 s; the corpus's highest counted depth is 80 | M6.1d | `cleanup-depth-cap.test`, `writer-depth-dtor-block-*`, `writer-depth-temporaries-*` |
| SEC-D3-4 | High | CWE-694, CWE-843 | Library (P2) | P2's helper globals were found again by name, so a global named like one (`__asm__("__edg_slice.A.0.0")`) was read and erased instead: a silent miscompile (A lost 1,024 elements), or an assertion or crash (`close-m61d`) | Fixed (M6.1d): unique names and a check of every helper before it is read or erased | M6.1d | `c-array-chain-slice-asm-label.test`, `c-array-chain-slice-name-clash.test` (also chunked) |
| SEC-D3-5 | Medium | CWE-407 | Library | The CIRSimplify work estimate did not bound the pass when the first listed op is deep: 193 KB took 129.5 s of CIR passes at -O2 (`close-m61d`) | Fixed (M6.1d): dead select, ternary and switch ops in the sentinel function: 1.0 s | M6.1d | `c-simplify-first-switch-canary` |
| P-22 | Medium | CWE-407 | Library (upstream CIR lowering) | N `throw` statements in a row in one block: the counted depth stays 2, but the time is linear only up to about 4,096 throws and then grows 3× and 7.7× per doubling, all of it in the CIR-to-LLVM lowering (at 200 KB, about 6,400 throws, 0.35 s; 32,768 throws, about 1 MB of stream: 10 s at -O0; Medium by review R3 of M6.2). Measured by M6.2's TS (`research/m6_builtins.md` §3); the SEC-D3-2 family (each throw has its own cleanup scope) | Open; scheduled M6.1e (its per-function exit budget). Slow compilation of hostile input: no preemption (project.md decision 66) | | `cir_src/scripts/ecil-stress-gen.py` kind `x_throw_seq` |
| SEC-I1-1 | Medium | CWE-20, CWE-617 | Library, ECIL bytes | non-Mythos (interim; M6.2 R1). BUILTIN `alloca` (id 4) did not check that its result type is a pointer; the bitcast to an integer passed the pinned verifier and reached LLVM's "Invalid cast!" assertion (High by SEC-1-4's precedent without assertions). Pre-existing (minor 5). The same class, found by the fix's sweep: the bit builtins accepted a non-integer result (a late verifier failure) and `is_fp_class` a mask outside 0x3FF (an LLVM assertion) | Fixed (M6.2; non-Mythos; closure at SEC-2): the emitter checks every builtin's result and mask before it builds an op (`ecil_format.md` §14) | M6.2 | `cir_src/test/cirgen/bad-builtin-alloca-result.test`, `bad-builtin-bit-result.test`, `bad-builtin-is-fp-class-mask-*.test` |
| SEC-I1-2 | Low | CWE-617 | Library, ECIL bytes | non-Mythos (interim; M6.2 R1). A signed `CONST_INT` wider than 64 bits with a value in [2^63, 2^64) passed `constant_uint`'s width test and asserted in `getSExtValue` (debug, ASan and UBSan builds) for object-size kinds, alloca alignments, prefetch and frame levels | Fixed (M6.2; non-Mythos): `constant_uint` reads the APInt | M6.2 | `cir_src/test/cirgen/bad-builtin-*-int128*.test` |
| SEC-I1-3 | Low | CWE-682 | Writer | non-Mythos (interim; M6.2 R1). The object-size kind was read under any cast, so `(_Bool)2` (type 1) was sent as type 2: a minimum where a maximum was asked, and an unknown answered 0, a false `_chk` abort. The only path found to under-estimate a maximum | Fixed (M6.2): constants are converted through each cast (`builtin_int_constant`) | M6.2 | `tests/tests/cir/writer/writer-c-object-size-stream.sft.c` (`kbool`, `kwrap`, `kchain`) |
| SEC-I1-4 | Low | — | Writer | non-Mythos (interim; M6.2 R1). No test reaches the bound of `address_walk`'s fixed head array (an earlier overflow of it was fixed before R1) | Closed by disposition (M6.2): the front end's IL puts every subscript on a decayed pointer, so a walk holds about 2 heads; the bound stays as a guard; a 10-subscript chain is tested | M6.2 | `tests/tests/cir/writer/writer-c-object-size-deep-stream.sft.c` |
| SEC-I1-5 | High | CWE-770 | Library (X86 lowering), ECIL bytes | non-Mythos (interim; M6.2 R2). `return_address`/`frame_address` accepted levels up to 65,535 (clang's limit); the X86 lowering emits one load per level, so about 10 stream bytes per call asked for a chain that long (about 10^9 instructions in 200 KB) | Fixed (M6.2; non-Mythos; closure at SEC-2): `ECIL_FRAME_LEVEL_MAX` is 255; the writer diagnoses a larger level, the library rejects it. Measured at the bound: 16,000 calls at level 255 (about 200 KB) take 30 s and 1.6 GB at -O0 (0.9 s at -O2), linear in the level; `clang -O0` on the same C takes 34.5 s and 1.67 GB, so the residue is LLVM's own lowering, inside decision 63's bar (a 200 KB stream within 300 s at -O0) | M6.2 | `cir_src/test/cirgen/bad-builtin-{return,frame}-address-level-max.test`, `builtin-x-ids.test` |
| SEC-I1-6 | Medium | CWE-20, CWE-617 | Library, ECIL bytes | non-Mythos (interim; M6.2 R3). `CAST` bitcast between two non-pointer types was checked only for a pointer/non-pointer mismatch: different sizes or a record passed the pinned verifier (which accepts every bitcast) and reached LLVM's "Invalid cast!" assertion. Pre-existing (CAST since 1.0); M6.2 makes scalar bitcasts a normal writer form (the half `fabs`/`copysign` bit operations) | Fixed (M6.2; non-Mythos; closure at SEC-2): a bitcast between non-pointers needs integer, floating or vector types of equal size (`ecil_format.md` §8.8) | M6.2 | `cir_src/test/cirgen/bad-cast-bitcast-*.test` |
| P-23 | Low | — | Generated code | `__builtin_iround`/`__builtin_irint` were sent as `(int)round(x)`/`(int)rint(x)`, an `fptosi` that is poison for NaN or \|x\| ≥ 2^31 at -O2, where gcc's `lround`/`lrint` plus truncation is defined. Found by review R2 of M6.2 before any release | Fixed (M6.2): sent as `lround`/`lrint` and a long-to-int conversion, as gcc does | M6.2 | `tests/tests/cir/writer/writer-c-gnu-math-run.sft.c` (the wild-input table) |
| P-24 | Low | — | Generated code | The half-precision `fabs` and `copysign` went through `float` and so quieted a signaling NaN at -O0 (IEEE abs and copySign are bit operations; -O2 narrowed the round trip away). Found by review R2 of M6.2 | Fixed (M6.2): 16-bit bit operations | M6.2 | `tests/tests/cir/writer/writer-c-float-libm-run.sft.c` (`check_bits`, all 65,536 patterns) |
| P-25 | Low | — | Front end (constant evaluator) | `__builtin_constant_p(p)` of a local's address in a constexpr function called at run time (`f(&x)`) folds to 1; g++ answers 0. Found by M6.2's C1 under CIR; the reference configuration is still to be confirmed (`reports/P-25-constant-p-of-local-address.md`) | Open; the user's, on `main` (front-end defects of every configuration) | | the report |
| SEC-D1-1 | High | CWE-770, CWE-834 | Library, ECIL bytes | SEC-1-3 has two more variants. A `DECL_VAR` of an array of data member pointers expands to its count in `null_attribute` (`members.cpp:114`; 260 bytes ask for 8 TiB, ASan allocation-size-too-big, release rc 9). One nonzero element plus `C_REPEAT 1 (2^40-1)` of zero allocates nothing but loops 2^40 times (`globals.cpp:1130`, `:1178`). The validator accepts both (run 2) | Fixed (M6.1b, L1 and R1 B1): every expansion site is charged; the writer charges arrays of data-member pointers as the library does and diagnoses first | M6.1b | `cir_src/test/cirgen/bad-cxx-null-array-data-member-budget.test`, `-uninit.test`, `tests/tests/cir/writer/writer-cxx-expand-dmp-*.sft.cpp` |
| SEC-D1-2 | High | — | Front end (ungated `templates.c`) | A `__thread` variable template is emitted without TLS: `instantiate_template_variable` never calls `update_variable_decl_modifiers`, so the instance loses `DM_THREAD` (P-6 residue; run 1: `@_Z2tvIiE` is a plain global and threads share it at -O0 and -O2). `thread_local` templates and `__thread` static members of class templates are correct; the reference cpfe shares it too, so it is a front-end defect of every configuration (`archive/reports/SEC-D1-2-thread-variable-template.md`) | Fixed (user, 2026-11-13): GH #536, `3fc3755773` (upstreamed as `origin/fix/536`; not yet on `main`; report archived), cherry-picked onto `cir` as `b822310afb` in M6.1c; it also diagnoses a dynamically initialized `__thread` instance and drops `__thread` from an explicit specialization. The CIR run test makes the row `gnu_lang.tls_variable_template` `yes` | M6.1c (cherry-pick) | `tests/tests/regressions/gh-536.sft.cpp`, `gh-536-negative.sft.cpp`, `tests/tests/cir/features/gnu/gnu-thread-variable-template.sft.cpp` |
| SEC-D1-3 | Low | — | Writer | The designated-base rule (`ecil_const.c:178-209`) matches base entries by type and ordinal, not by `constant_for_base_class`; in `--gnu_version=70400` C++17 mode the writer diverges from the IL: for `K3 k={.p=1,{7}}` CIR prints `bb=4 n=7` (g++ 15's result, run 3) and the reference cpfe, compiling the same IL, prints `bb=1 n=4 o=5 p=7` (cir-writer, 2026-11-12). g++ 15 is not the oracle in that mode. Confirmed divergence from the reference. Input (`--c++17 --g++ --gnu_version=70400`): `struct B0{int bb=4;}; struct K3:B0{int p; B0 n; B0 o={5};}; K3 k={.p=1,{7}};`, printing `bb`, `n.bb`, `o.bb`, `p` | Open (Low: only the `--gnu_version` 7 and earlier C++17 emulation, where CIR prints g++ 15's result and the reference cpfe another); scheduled M6.10 (the differential runs) |  |  |
| SEC-D1-4 | High | — | Writer | The `_ZGR` temporary of a block-scope `thread_local` or `__thread` reference bound to a class temporary is emitted without TLS (`new_static_temp`, `ecil_code.c:2867`), so threads share it (run 3, -O0 and -O2); the scalar form is diagnosed | Fixed (M6.1b): the `_ZGR` temporary takes the owner's TLS | M6.1b | `tests/tests/cir/writer/writer-cxx-thread-ref-temp.sft.cpp` |
| SEC-D2-1 | High | CWE-770, CWE-400 | Library, ECIL bytes | Vtable groups are laid out before either slot budget can stop them: `finish_classes` builds the full layout of every dynamic class (`a_overriders`, one vtable per non-primary base subobject per path) before `charge_vtable` runs, and the validator charges only direct bases. Two classes per level give 2^k vtables from 2k+2 classes (run 10: k=14/16/18, 2.8/3.2/3.6 KB, 0.17/0.69/3.15 s, 53/107/327 MiB; about 19 GiB near k=24 extrapolated); `ecil-dump --vtable-layouts` too | Fixed (M6.1c): the validator charges, at `CLASS_BASES`, the base subobjects and the slots of the group's vtables to the slot counter (`ecil_format.md` §13.1, "Vtable group budget"); `ecil-dump --vtable-layouts` needs the check; the writer mirrors the count and diagnoses at half. At the bound (about 2^21 subobjects) `--vtable-layouts` takes 3.1 to 3.7 s | M6.1c | `cir_src/test/cirgen/bad-cxx-vtable-group-budget.test`, `cir_src/test/format/fixtures/bad_sec_d2_vtable_ladder_k19.txt`, `bad_sec_d2_vtable_plain_k22.txt`, `cir_src/test/lit/vtable-layouts.test`, `tests/tests/cir/writer/writer-cxx-vtable-ladder-{negative,under}` |
| SEC-D2-2 | High | CWE-409, CWE-770 | Library, ECIL bytes | The expansion budget adds across nesting levels, but a repeated inner aggregate describes the product: `C_REPEAT 0 N` of an inner `C_REPEAT 0 N` is charged 2N (SEC-1-3 and SEC-D1-1 residue). A 246-byte stream with N = 2,000,000 passes the validator; `--emit=cir` dies with `bad_alloc` under a 3 GiB cap (runs 2, 5) | Fixed (M6.1c) for memory: the budget counts the leaves a constant describes (an aggregate's weight is its own total; `lower_constant` memoized per attribute and type; floors from review R1); the writer mirrors it (`ecil_format.md` §13.1). The budget does not bound the time upstream takes to translate an array of aggregates: P-15 | M6.1c | `cir_src/test/cirgen/c-repeat-nested-budget.test`, `cxx-sec-d2-lowered-nested-repeat.test`, `tests/tests/cir/writer/writer-c-expand-nested-repeat-{negative,under}` |
| SEC-D2-3 | Medium | CWE-407, CWE-834 | Library, ECIL bytes | Overlapping `C_SEL`/`C_REPEAT` entries: `listed` is charged once, but every entry fills up to `listed` elements, so time is E × L (run 3: 160 KB, 6.6 s; 300 s needs about 0.75 MB) | Fixed (M6.1c): every entry is charged its run times its leaves (at least one per element), so overlapping entries are charged each | M6.1c | `cir_src/test/cirgen/bad-c-sel-overlap-budget.test`, `bad-c-zero-leaf-overlap-budget.test` |
| SEC-D2-4 | High | CWE-407 | Library, ECIL bytes | The decision-12 check calls `symbolKnownUseEmpty` once per `DEFINED_HERE` function without a body, a module walk each: 8-byte declarations, N = 16,000 take 115 s in `finish` (run 4); the same pattern at `globals.cpp:2204` | Fixed (M6.1c): candidates by flags, one symbol-use walk and one liveness pass (also the incomplete-global scan): 16,000 functions 0.26 s (was 115 s) | M6.1c | `cir_src/test/cirgen/sec-d2-decision12-scan.test` |
| SEC-D2-5 | Low | CWE-754 | Library | After the decision-12 internal error `finish_entities` overwrites `ok`, so verify, passes and lowering still run (no output is written; run 9) | Fixed (M6.1c): `ok = ok && ...`, and the pipeline stops on a sticky error status after `finish` | M6.1c | `cir_src/test/cirgen/bad-function-defined-without-body.test` (`--stats` shows no verify, passes or lowering) |
| SEC-D2-6 | Low | — | Crash recovery | A poisoned session leaks four members but `delete` still destroys `queue`, `output`, `last_file` and `status_message`, which the crashed worker was writing (SEC-1-9 residue; static) | Fixed (M6.1c): `edg_cir_session_close` leaks the whole poisoned session, kept reachable from a static | M6.1c | none fails on the old code; the ASan capi and poison tests cover the leak |
