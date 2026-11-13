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
on the Mythos model; the user supplies the model id). Its scope:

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

If Mythos is unavailable, cir-review runs the audit with the same brief,
and the register marks that audit "non-Mythos". SEC-4 must run on Mythos.

| Audit | When | Scope |
| --- | --- | --- |
| SEC-1 Baseline | At the start of M6.1a, on a snapshot of the rebased tree (after M6.R); triaged in M6.1b | The whole surface: the reader and validator; the C API (lifetime, dlclose); crash recovery (decision 15: audit it, do not change it); file I/O and environment hooks; trusted facts; the FE writer on untrusted source (count truncation, recursion); `util/eccp.sh` and `cpfe-cir-2p`; the gate tooling on clang4; the supply chain |
| SEC-2 Semantics | At the start of M6.4a | The builtins and facts of M6.2 and M6.3 (`llvm.is.constant`, `llvm.objectsize`, memory orders, `__builtin_clear_padding`); the M6.1c reader and validator changes (M6.1b's are reviewed in M6.1c, `delta-m61b`); the fuzzer's findings |
| SEC-3 Format | At the start of M6.11 | The reader delta of ECIL 1.4 (builtins, atomics, must-understand facts, the C gaps, debug supp keys); the M6.10 validator; the M6.4b hardening output; DWARF privacy (paths, prefix maps) |
| SEC-4 Release | M6.12; it blocks the M6 gate | Everything since SEC-1; the security claims in the docs; the supply chain again |

**Standing trigger.** These areas get a delta review by cir-security:

- the reader and validator;
- the C API;
- crash recovery;
- file I/O;
- the stream header.

A session gets at most one Mythos review. A delta made in the same session
as a scheduled audit is reviewed at the start of the next session, or
folded into the next scheduled audit.

**Policy.**

- **Scheduled gaps.** A finding that matches a gap already scheduled has
  that gap's planned gate as its disposition, and is tracked to it. The
  scheduled gaps are a support table row (`ignored`, `no` or
  `unverified`, with `planned`) or an observation in §4. Example: the
  `_FORTIFY_SOURCE` gap is High, and M6.2 closes it.
- **Preemption.** Any other critical or high finding preempts the next
  session.
- **Gates.**
  - Every M6.x gate needs 0 open critical or high findings without a
    scheduled disposition.
  - The milestone gate (M6.12, the full gate) needs 0 open critical or
    high findings at all.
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
| Generated code | `__builtin_object_size` folds to "unknown", so `-D_FORTIFY_SOURCE` gives no protection (M6.2). There is no stack protector, CET or stack-clash protection (M6.4b). `-fwrapv` cannot be set from the command line (M6.4a). `section`, visibility, `transparent_union` and `ms_abi` are ignored without a diagnostic. `setjmp`, `sigsetjmp` and `vfork` get no `returns_twice` (M6.4a). eccp passes `-g` only to the assembler step, silently. eccp rejects other unknown `-f*` flags (`util/eccp.sh:2341`), which is diagnosed, not silent. | High |
| Environment hooks | `EDG_CIR_TEE` (`session.cpp:303`) opens any path with `fopen(path, "wb")` in every build. `EDG_CIR_NO_VERIFY` (`pipeline.cpp:487`) skips the verifier. Neither is behind `EDG_CIR_TEST_HOOKS`, whose default is ON; only `linux-cir-release` turns it off (M6.1b gates both; the default flips once M7 defines a release build). | Medium |
| C API | Nothing says "never dlclose" and there is no `-z nodelete`, but a detached worker thread and the process-global handlers outlive any session (M6.1b). The header says decoding runs on the caller's thread, while `session.cpp` decodes on the worker. | Medium |
| Crash recovery | It longjmps out of signal handlers (LLVM `CrashRecoveryContext`, decision 15), and it changes sigactions without atomicity. A poisoned session is leaked on purpose. | Audit item |
| Reader | `next_array_element` re-decodes elements that `decode_operand` already bounded (cir-review: safe). The 1 GiB `max_frame` buffers only as bytes arrive, so it cannot amplify memory. | Low |
| Supply chain | `edgcpp/dev-env:latest` and `fedora:43` are not pinned by digest. | Medium |
| Two-process files | `cpfe-cir-2p` uses `mktemp`. `src/ecil_sink.c` opens `--ecil_output` with `O_CREAT\|O_TRUNC` and no `O_NOFOLLOW`, which is normal for a compiler output path. | Low |

## 5. Findings register

SEC-1 ran on Mythos (`claude-mythos-5-1`) on 2026-11-08 against the M6.R
tree (`70b1a2e326`); its line numbers are those of the audited tree. Its
report is `.tmp/m6/s4/inputs/sec-1.md` in the `cir` checkout (carried
from session to session), beside the probe reproducers for P-1, P-2 and
P-4; its proof-of-concept runs (clang4
`~/cir-sec-scratch/sec1`, runs 1 to 4) became tests in M6.1b, and the
scratch was pruned after it. `P-n` are findings of the M6.1a feature
probes. The proposed dispositions were triaged in M6.1b. The user accepted the
medium dispositions on 2026-11-12 (project.md decision 59). From M6.1b the
auditor runs on `claude-mythos-5-2`.

The M6.1b delta review `delta-m61a` (standing trigger) ran on
`claude-mythos-5-2` on 2026-11-12 against M6.1a (`40c1a4a04a`; the delta
from `70b1a2e326` in the library and the writer). It found SEC-1-1 and
SEC-1-2 fixed completely. Its findings are the `SEC-D1-k` rows; its line
numbers are those of `40c1a4a04a`, and its sandbox runs 1 to 3 (clang4
`~/cir-sec-scratch/delta-m61a/work`) were pruned after M6.1b; the inputs
that matter are tests or are quoted in the rows.

The reader, validator and emitter changes of M6.1b (`ecil_format.md`
§13.1, the vtable-slot budget, the decision-12 check at `finish`) get the
delta review `delta-m61b` in M6.1c (standing trigger; user, 2026-11-13;
project.md decision 61); its findings will be the `SEC-D2-k` rows. The
reader and validator changes of M6.1c itself (the `FBITS` length rule,
the default `max_depth`) are reviewed by SEC-2 at M6.4a.

| Id | Severity | CWE | Area | Summary | Status | Fixed in | Test |
| --- | --- | --- | --- | --- | --- | --- | --- |
| SEC-1-1 | Critical | CWE-121 | Library, ECIL bytes | `string_attribute` writes 16 bytes into a `uint64_t` for a `C_STRING` with 128-bit elements (`globals.cpp:978`); the validator accepts the stream; a release build exits 0 | Fixed (user, 2026-11-08) | M6.1a | `cir_src/test/cirgen/bad-c-string-int128.test`, `cir_src/test/format/fixtures/bad_c_string_int128.txt` |
| SEC-1-2 | Critical | CWE-758, CWE-476 | Library, trusted facts | The nonnull mask is shifted by 64 or more for a function with 64 or more parameters, so parameter 63 of a function that returns a reference gets `nonnull`; -O2 deletes its null check; reachable from C++ source (`signature.cpp:189`, `:326`) | Fixed (user, 2026-11-08) | M6.1a | `cir_src/test/cirgen/sec1-nonnull-param64.test`, `tests/tests/cir/cirgen/cxx-sec1-nonnull-param64.sft.cpp` |
| SEC-1-3 | High | CWE-770 | Library, ECIL bytes | `C_REPEAT` expands to the array count with no bound (`globals.cpp:1123`, `:1174`): a 134-byte stream requests 8 TiB | Fixed (M6.1b, L1): the validator bounds every selector by its array's count; the emitter charges a per-stream expansion budget (`ecil_format.md` §13.1); the writer diagnoses first | M6.1b | `cir_src/test/cirgen/bad-c-repeat-expansion-budget.test`, `bad-c-sel-sparse-budget.test`, `c-repeat-legit-and-sparse.test`, `cir_src/test/format/fixtures/bad_ref_c_sel_no_count.txt` |
| SEC-1-4 | High | CWE-20 | Validator | Unchecked layout numbers (alignments, bit-field widths, record alignment, locals of function type, zero initializers) reach LLVM assertions; a release `cir_src` build compiles out the header-inlined ones (`llvm::Align`, `APInt`), so there they are undefined behavior (raised from Medium by review R2) | Fixed (M6.1b, L2) for the layout numbers listed: alignment, bit-field, object-type and zero-value rules in the validator, `INIT_ZERO` in the emitter (`ecil_format.md` §13.1). The same class remains open beyond them: M6.1b's F-full fuzzing found five more LLVM/MLIR assertion signatures on validator-accepted streams, scheduled M6.10 (operand types in the validator; project.md §6) | M6.1b | `cir_src/test/format/fixtures/bad_ref_*` (alignment, bit-field, void and function types), `good_ref_layout_edges.txt`, `cir_src/test/cirgen/bad-cxx-init-zero-function.test` |
| SEC-1-5 | High | CWE-407 | Validator | No bracket-depth limit: a 200 KB stream of 100,000 nested blocks runs for more than 300 s (§2: unbounded resource use from a small input; raised from Medium by review R2) | Partly fixed. M6.1b made the validator linear (its five bracket walks were quadratic: 6 s at 80,000 records) and added the reader option `max_depth`, with no default limit (user, 2026-11-12). Open, High, scheduled M6.1c: the time after the validator, which is upstream's (the CIR canonicalizer is about cubic and module destruction quadratic in nested empty `cir.scope`s: 4,000 blocks take 60 s); M6.1c stops emitting a scope for a block without locals or cleanups, erases non-recursively, then sets a default cap from measured end-to-end time (user, 2026-11-12) | M6.1b (validator) | `cir_src/test/format/format_tests.cpp` (the linear-time test); the reproducer for the open part: `cir_src/scripts/gen-deep-blocks.py 100000` (assemble with `ecil-asm`, run `edg-cir --emit=llvm`) |
| SEC-1-6 | Medium | CWE-250 | Gate tooling | edgdocker runs the test containers `--privileged` as root with the tree mounted (`edgdocker/__init__.py:451`; main's shared tooling) | Closed, not an issue: it stays as it is (user, 2026-11-12) | | |
| SEC-1-7 | Low | — | Validator, emitter | A name id 0 is "no name" to the validator but not to the emitter: a misleading internal error | Fixed (M6.1b, L4): a non-nil string id 0 is a format error | M6.1b | `cir_src/test/format/fixtures/bad_ref_sid_zero_local_name.txt`, `bad_ref_sid_zero_field_name.txt` |
| SEC-1-8 | Low | CWE-829 | Supply chain | `fedora:43` is not pinned in five Dockerfiles under `dev_tools/docker/` (§4) | Open (Low): pinned at the next image rebuild (`llvm-cir/Dockerfile` is ours; the others are main's) |  |  |
| SEC-1-9 | Low | — | Crash recovery | A poisoned session still destroys its reader (`session.cpp:320-349`) | Fixed (M6.1b, L4): a poisoned session leaks its reader, handler, emitter and module on purpose, all kept reachable | M6.1b | the ASan `capi_tests` (ctest) for the reader and handler; the emitter and module are allocated under `RunSafely`, which `lsan.supp` suppresses, so no test shows them reachable |
| P-1 | High | — | Generated code | `#pragma STDC FENV_ACCESS ON` is ignored without a diagnostic (row `c99.fenv_access`, `ignored`) | Fixed as a diagnosis (M6.1b, W2): a CIR-gated `cir_warning` at `#pragma STDC FENV_ACCESS ON`; honoring it is planned M6.6b (row `c99.fenv_access`, `no`) | M6.1b | `tests/tests/cir/writer/writer-c-fenv-access-negative.sft.c` |
| P-2 | Medium | — | Generated code | `scalar_storage_order` is ignored with only the FE's "unknown attribute" warning | Open; M6.4a (its row), accepted (user, 2026-11-12) | | |
| P-3 | Medium | — | Generated code | `trivial_abi` is ignored with only the FE's "unknown attribute" warning; the ABI differs from clang objects | Open; M6.4a (its row), accepted (user, 2026-11-12) | | |
| P-4 | High | — | Generated code | The initialization store of a volatile object is emitted non-volatile, so -O2 can drop it (row `c89.volatile_init`, `ignored`) | Fixed (M6.1b, W1) for scalars, volatile data-member pointers and automatic, temporary, `new` and member aggregates up to 256 volatile leaves; every other volatile initialization warns. The compact form for the rest is planned M6.2 (row `c89.volatile_init`, `partial`) | M6.1b | `tests/tests/cir/writer/writer-cxx-volatile-init*.sft.cpp`, `writer-c-volatile-init.sft.c`, `writer-cxx-volatile-agg*.sft.cpp`, `cir_src/test/cirgen/c-volatile-init-store.test` |
| P-5 | High | — | Generated code | The implicit copy constructor of a class with an array of class objects calls the element copy constructor without its source (`struct S { std::string a[2]; }` copies crash) | Fixed (M6.1b, W3): implicit and defaulted copy and move constructors, lambda array captures and structured bindings of arrays copy element by element. Four rarer shapes stay diagnosed, planned M6.7 (row `cxx98.array_class_copy`, `partial`, which names them) | M6.1b | `tests/tests/cir/writer/writer-cxx-array-copy-run.sft.cpp`, `-capture-run`, `-default-arg-run`, the `writer-cxx-array-copy-*-negative` tests |
| P-6 | High | — | Generated code | Every GNU `__thread` variable was emitted without TLS (the FE records the keyword only as a declaration modifier), so a definition was one global shared by all threads; the support row's evidence did not use `__thread` | Fixed | M6.1a | `tests/tests/cir/writer/writer-gnu-thread-keyword.sft.cpp`, `writer-gnu-thread-keyword-c.sft.c` |
| P-7 | High | — | Front end (every configuration) | In `--c++26` mode a reference bound to a reference parameter gets the address of the parameter, not of its referent, in every configuration, the reference cpfe included. Found as a structured binding pack bound by reference (`auto &[...r]`, P1061; row `cxx26.structured_binding_packs`, `ignored`); the 2026-11-12 re-run showed that `const T3 &r = s;` is enough (`reports/P-7-structured-binding-pack-by-reference.md`) | Fixed (user, 2026-11-12): GH #525, PR head `341b1c2757` (not yet on `main`), cherry-picked onto `cir` as `b1c6c60d7c`. The fix is wider than the report: references to an `extern` reference and to one inside a static aggregate were wrong in every mode from C++11. The probe and both `gh-525` tests pass in `edg_x86_64_cir` and `edg_x86_64_cir_2p` on clang4 (2026-11-12, three tests only; no gate run) | Before M6.1b (cherry-pick) | `tests/tests/regressions/gh-525.sft.cpp`, `gh-525-negative.sft.cpp`, `tests/tests/cir/features/cxx/cxx26-structured-binding-packs.sft.cpp` |
| P-8 | High | — | Generated code | A constructor or destructor defined `__attribute__((weak))` gets no C1/D1 body: `apply_structors` (`globals.cpp`) handles only external, `weak_odr` and the discardable linkages, so up to M6.1a C1 became an `extern_weak` declaration, the link succeeded and `S s;` called address 0. M6.1b's decision-12 check turns it into an internal error. A gap in `ecil_format.md` 11.4 (found by review R2, 2026-11-12) | Fixed (M6.1b): for a weak pair C1/D1 is a weak alias of C2/D2 (`apply_structors`; chunked lowering keeps weak aliases); `ecil_format.md` 11.4 | M6.1b | `cir_src/test/cirgen/cxx-structors-weak.test` (runs at -O0 and -O2) |
| SEC-D1-1 | High | CWE-770, CWE-834 | Library, ECIL bytes | SEC-1-3 has two more variants. A `DECL_VAR` of an array of data member pointers expands to its count in `null_attribute` (`members.cpp:114`; 260 bytes ask for 8 TiB, ASan allocation-size-too-big, release rc 9). One nonzero element plus `C_REPEAT 1 (2^40-1)` of zero allocates nothing but loops 2^40 times (`globals.cpp:1130`, `:1178`). The validator accepts both (run 2) | Fixed (M6.1b, L1 and R1 B1): every expansion site is charged; the writer charges arrays of data-member pointers as the library does and diagnoses first | M6.1b | `cir_src/test/cirgen/bad-cxx-null-array-data-member-budget.test`, `-uninit.test`, `tests/tests/cir/writer/writer-cxx-expand-dmp-*.sft.cpp` |
| SEC-D1-2 | High | — | Front end (ungated `templates.c`) | A `__thread` variable template is emitted without TLS: `instantiate_template_variable` never calls `update_variable_decl_modifiers`, so the instance loses `DM_THREAD` (P-6 residue; run 1: `@_Z2tvIiE` is a plain global and threads share it at -O0 and -O2). `thread_local` templates and `__thread` static members of class templates are correct; the reference cpfe shares it too, so it is a front-end defect of every configuration (`reports/SEC-D1-2-thread-variable-template.md`) | Open; scheduled M6.4a (row `gnu_lang.tls_variable_template`, `ignored`, the 0-`ignored` gate): the user fixes it on `main`, and it reaches `cir` by a cherry-pick or the next rebase (user, 2026-11-12) |  |  |
| SEC-D1-3 | Low | — | Writer | The designated-base rule (`ecil_const.c:178-209`) matches base entries by type and ordinal, not by `constant_for_base_class`; in `--gnu_version=70400` C++17 mode the writer diverges from the IL: for `K3 k={.p=1,{7}}` CIR prints `bb=4 n=7` (g++ 15's result, run 3) and the reference cpfe, compiling the same IL, prints `bb=1 n=4 o=5 p=7` (cir-writer, 2026-11-12). g++ 15 is not the oracle in that mode. Confirmed divergence from the reference. Input (`--c++17 --g++ --gnu_version=70400`): `struct B0{int bb=4;}; struct K3:B0{int p; B0 n; B0 o={5};}; K3 k={.p=1,{7}};`, printing `bb`, `n.bb`, `o.bb`, `p` | Open (Low: only the `--gnu_version` 7 and earlier C++17 emulation, where CIR prints g++ 15's result and the reference cpfe another); scheduled M6.10 (the differential runs) |  |  |
| SEC-D1-4 | High | — | Writer | The `_ZGR` temporary of a block-scope `thread_local` or `__thread` reference bound to a class temporary is emitted without TLS (`new_static_temp`, `ecil_code.c:2867`), so threads share it (run 3, -O0 and -O2); the scalar form is diagnosed | Fixed (M6.1b): the `_ZGR` temporary takes the owner's TLS | M6.1b | `tests/tests/cir/writer/writer-cxx-thread-ref-temp.sft.cpp` |
