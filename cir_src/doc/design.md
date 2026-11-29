# EDG ClangIR back end — design (Phase R synthesis)

Status: reference for the components (§1, §2, §4, §5) and the design log
of each milestone (§10–§15). Owner: orchestrator. The binding requirements
are in `brief.md`; the current state, the decisions in force and the
process are in `project.md`, which wins where the two differ. §3 records
the Phase R decisions as taken; rows marked *superseded* point to
`project.md`. §6, §7 and §9 are history (gates R to M2). The Phase R
evidence is in `research/`:

| Document | Author | Contents |
| --- | --- | --- |
| `research/back_end_type_audit.md` | cir-config | `BACK_END_IS_*` use classification and the M0 edit list |
| `research/test_plumbing.md` | cir-config | edgy/eccp wiring, the C corpus and the smoke list |
| `research/writer_hooks.md` | cir-writer | Region lifecycle, hooks, mangling, `ecil_id`, needed flags, stack |
| `research/il_to_ecil_map.md` | cir-writer | The C-subset IL→ECIL mapping, unsupported-construct detection, writer work stack |
| `research/cir_api_inventory.md` | cir-lib | Public CIR API, module attributes, pipeline, link set, NYI list |
| `research/cirgen_map.md` | cir-lib | Clang CIRGen components and our frame-stack emitter |

The stream format is specified in `ecil_format.md`. Its normative contract
is `cir_src/include/edg_cir/ecil_format.h`; the library API is
`cir_src/include/edg_cir/edg_cir.h`.

## 1. Requirement traceability (brief.md)

| # | Requirement | How it is met |
| --- | --- | --- |
| 1 | Only non-lowered IL; keep C++ IL for C++ CIR | `cpfe-cir` sets `DO_IL_LOWERING=0` (with `#error`s). The writer reads the IL as the front end leaves it. Lowering-only facts (vtables, ctor variants, typeinfo, guards, cleanups) are built in `cir_src` from FE facts (section 5). |
| 2 | Works with a write/read so the back end can be a second process | The ECIL stream is identical in-process and on file or pipe. `edg-cir` consumes files and stdin. The test config `_2p` requires byte-identical output in both modes. |
| 3 | Fast builds; a CIR library behind a minimal shim; FE changes don't rebuild CIR | `cir_src` is a standalone CMake project. The FE includes only `cir_src/include/edg_cir/{ecil_format.h,edg_cir.h}` and links `libedg_cir.so` (dev) through an 8-function C API. `cir_src` includes nothing from `src/`; `edg-cir-check-isolation` enforces this. |
| 4 | Optimized CIR library with debug info, even for debug FE builds | `cir_src` presets are `RelWithDebInfo` (`-O2 -g`). LLVM is built `-O2 -gline-tables-only` with assertions. The shared library has no ASan, so a debug ASan FE loads it unchanged. |
| 5 | Own config header and source directory | `cir_src/config/cir_config.h`, with a tripwire against FE headers. Target and language facts arrive in the stream, never through FE macros. |
| 6 | New streamable IL write/read; no `il_def.h` edits; no pointers; skippable supplementary data with presence bits; non-recursive traversal; act on packed data in place; prefer speed | ECIL (`ecil_format.md`): length-prefixed frames; little-endian fixed-width tags like MessagePack; post-order and bracketed encoding; heap work stacks on both sides; a zero-copy cursor; `supp` blobs and `EXT` records; feature and frame presence bits; an ID→mangled-name table (`NAME_BIND`) for the ODR stretch goal. The mechanism is in v0; supp keys are produced and consumed since M3.1 (key 13). |
| 7 | Standard C++ first; GNU/MSVC later | v0 is C11 (M2). ECIL 1.0 is core C++ (M3). ECIL 1.2 adds virtuals, RTTI and EH (M4). GNU/MSVC extensions are deferred. Ignorable attributes and library builtins are still accepted in v0 (follow-up P2); other extensions produce an "unsupported in CIR back end" diagnostic (spec 8.11). |
| 8 | Stream functions out at region discard; leave room for concurrency | Hook at `check_for_done_with_memory_region` (`writer_hooks.md` 1.2/1.8): stream, then free if the keep tests pass. The sink API (acquire/submit/finish/abort, with the buffer owned by the sink after submit) admits double buffering, threads, sockets and io_uring later; none are built now. |
| 9 | `BACK_END_TYPE` enumeration, not a new `BACK_END_IS_*` | `src/back_end_type.h` (M0): `BACK_END_TYPE_{EXTERNAL,C_GEN,CP_GEN,CIR}`. `BACK_END_IS_*` are derived as `TRUE`/`FALSE`, because `il_def.h` still uses them. |

## 2. Components and data flow

```
cpfe-cir (C++14 FE, any build type)          libedg_cir (C++17, -O2 -g)
  parse -> non-lowered IL                       lib/format: frame splitter, reader and
  pop_scope -> ecil_hand_off_region               validator, ID tables, text dump
     -> ecil_write.c (heap work stack,          lib/cirgen: EDG-CIRGen frame machine
        decl+body buffers) -> sink.submit          (a_emitter: types, globals, function/expr,
  fe_wrapup: F_GLOBALS, F_NAMES, F_END             classes, eh, rtti, members, signature facts);
  error path: F_ABORT                              lazy.cpp defers self-defined bodies, replays
  cir_be.c back_end(): finish session              the reachable ones at finish (S1)
                                                lib/abi: LLVM-free ports of clang's vtable,
sinks: file | stdout/pipe |                        VTT and RTTI builders, a demangler; checks
  in-process (edg_cir_session_consume)             the FE's class facts
tools: edg-cir (secondary process), ecil-dump,  lib/driver: C API 2 (capi.cpp), session,
  ecil-asm (LLVM-free)                             pipeline.cpp (CIR passes, lower_to_llvm_ir,
                                                   GlobalDCE, optimizer, TargetMachine -> .s/.o),
                                                   chunk.cpp (chunked lowering), crash guard
```

- `lib/format` validates every frame (brackets, ids, class facts, flag
  masks, the stream minor) before the emitter or the lazy replay sees it.
  Dropped lazy bodies are checked by the reader only; `--eager-bodies`
  keeps the emitter checks exercised.
- Emission is non-recursive (a frame stack plus value and attribute
  stacks). `lazy_finish`, first in `finish`, computes reachability over
  symbol uses, replays the reachable bodies in stream order and erases the
  rest; a missed edge is an error. `REFS` is specified but unused.
- `lib/abi` builds vtables, VTTs, construction vtables and typeinfo from the
  FE's facts and checks them against the facts; it has no LLVM dependency
  (`abi_tests`).
- `lib/driver` runs consume and finish on a persistent big-stack worker
  under a crash guard (a signal handler on an alternate stack; a crash is a
  diagnosed stage failure, never a host abort). Verify, passes and print
  run on that worker.
- Lowering: the CIR passes, then `lower_to_llvm_ir` (upstream's direct
  lowering), or above the chunk threshold a globals chunk plus
  `chunk_functions` bodies per chunk, lowered and linked into one
  `llvm::Module`. GlobalDCE, the optimizer and code generation run on the
  merged module.
- C API 2 (`EDG_CIR_API_VERSION 2`): the flags `EAGER_BODIES` and
  `NO_LLVM_PASSES`, the fields `chunk_functions` and `chunk_threshold`; an
  API 1 caller gets the defaults.
- The writer's library-function facts (pure, const, noreturn, the 231
  NOTHROW names) come from `src/builtin_libc_attrs.h`, generated from
  clang's `Builtins.inc` at the pin.

## 3. Decisions (Phase R)

| Topic | Decision | Evidence |
| --- | --- | --- |
| LLVM pin | `894bfff5ca9f…` (main, 2026-10-09), validated with `check-clang-cir` on the box. *Superseded: the pin is 2d6f180e (`project.md` §0, decision 38).* | plan; cir-config |
| Name mangling | `MANGLE_ALL_NAMES=0`, `NEED_NAME_MANGLING=1` explicit. The non-mutating getters (already in the `cpfe-cp` binary) are used and copied at once. C uses source or `asm` names; static locals use `<fn>.<var>` | `writer_hooks.md` 2 |
| Needed flags | `MAINTAIN_NEEDED_FLAGS=0`: every region is freed at pop. Dead internal functions are removed by LLVM `GlobalDCE`, which the consumer always runs before codegen. REFS-driven lazy decode is an M5 optimization. *Superseded: lazy emission is library-side finish-only replay; `REFS` is unused (`project.md` decision 12).* | `writer_hooks.md` 4 |
| Entity IDs | An `ecil_id` slot in the IL entry prefix (`mem_tables.h`, CIR-gated, `static_assert` on size). It is reset by `clear_il_entry_prefix`, so recycled blocks cannot carry stale IDs | `writer_hooks.md` 3 |
| Stream vs free | These are separate steps. Kept regions (constexpr, `do_not_free_memory_region`, debug keep) are streamed once; a bitmap indexed by `function_def_number` prevents re-streaming | `writer_hooks.md` 1 |
| Late bodies | Re-check regions from `finish_function_processing_for_function_def` and from closure completion, using the `pch.c:1782` `depth_in_scope_stack` pattern (C++, M3) | `writer_hooks.md` 1.5 |
| Abort | `ecil_abort()` is called from the `error.c:4973` `cancel_il_file` arm. cir-writer owns that hunk | `writer_hooks.md` 1.7 |
| Keep switch | `--ecil_keep_regions` (and `--il_display`) keep regions in CIR mode, the CIR analogue of `skip_il_read` | `writer_hooks.md` 1.9 |
| PCH, modules, multiple TUs | Rejected in v0 (`cmd_line` check, `#error` for `COMPILE_MULTIPLE_TRANSLATION_UNITS`) | `writer_hooks.md` 7 |
| Initializers | The writer normalizes designators and repeats itself (C11 6.7.9 current object, on a work stack). It emits `C_AGG_*` (constant) or `AGG_INIT_*` (dynamic) brackets | `il_to_ecil_map.md` 2.2 |
| Value categories | Explicit `LOAD`. Casts are classified by the writer. `TO_BOOL` handles raw conditions. Compound assignment is expanded by the writer with `DUP`. C comparisons get `CAST bool_to_int`, plus the writer peephole | `il_to_ecil_map.md` 0, 5 |
| K&R definitions | `PARAM(l, t_abi, t_decl)`: the consumer narrows | `il_to_ecil_map.md` 1 |
| ABI | Plain signatures with records by value. CIR `CallConvLowering` (x86-64 SysV only) does sret/byval/`va_arg`. Other triples give an "unsupported target" error | `cir_api_inventory.md` |
| Module attributes | Mandatory: `cir.triple`, `cir.target_abi` (`""`), `dlti.dl_spec` via `cir::setMLIRDataLayout`. Also `cir.lang`, `cir.size_type_width`, `cir.int_type_width`, and `cir.record_layouts` when alignment differs | `cir_api_inventory.md` |
| Records | `cir::StructType`/`UnionType` with explicit `Pad`/`BitField` members built from FE offsets. ECIL carries size, data size, align, offsets and the `empty_for_abi`/`unnamed` flags | `cir_api_inventory.md`, `cirgen_map.md` |
| Builder | `EcilBuilder : cir::CIRBaseBuilderTy`, re-implementing the few private `CIRGenBuilderTy` helpers. `cir.ternary` is built with `OperationState`. `CIRCompat.h` isolates churn | `cirgen_map.md` |
| Threading | MLIR threading disabled. The pipeline runs on a 256 MiB-stack worker thread. `report_fatal_error` is caught with a crash-recovery wrapper and becomes `EDG_CIR_ERROR_INTERNAL` | `cir_api_inventory.md` |
| Link set | `clangCIR`, `clangCIRLoweringDirectToLLVM`, `CIRRegisterAllDialects`, `MLIRCIR`, `MLIRCIRTransforms` (+ clangAST/Basic/Lex/CodeGenUtils, MLIR, LLVM CodeGen/target X86). Static archives inside `libedg_cir.so` | `cir_api_inventory.md` |
| Runtime library | CIR output links libstdc++/libsupc++/libgcc_s plus `edg_cir_rt`, never `edgrt` (which uses setjmp EH and its own `__dynamic_cast`) | plan; `test_plumbing.md` |
| Supp presence | Signalled by the stream feature bit `SUPP`, the frame flag `HAS_SUPP` and the tag check C7–C9. The plan's per-record "flags bit 7" was dropped, because per-record flags operands vary by opcode. | gate R |
| Unprototyped calls | `CALL`/`CALL_INDIRECT` carry the call-site function type. A non-matching or `no_proto` call becomes a bitcast to a zero-fixed-parameter variadic type, then an indirect call (clang x86-64 behavior; avoids CallConvLowering failures and asserts at the pin) | gate R C1 |
| Falling off the end | C: return the uninitialized `__retval`; C++: trap + unreachable; `main`: return 0 | gate R C2 |
| C99 inline | Every inline body is streamed. The final `inline_only` status is re-issued in `F_GLOBALS`, and the consumer drops the bodies of inline-only functions. *Superseded: they are available_externally at -O1 and up (`archive/handoff_4.md` §1.2).* | gate R C3 |
| Unsupported constructs | Drop the body, keep the declaration section, re-issue `DECL_FUNC(unsupported)`, warn. An error only if a definition references it and it is internal. `TY_OPAQUE` for types that cannot be expressed. *Superseded: `project.md` decision 16.* | gate R C4 |
| Stack stress | Two-process: the FE runs with a large stack and writes `.ecil`; `edg-cir` reads it under a 256 KB limit. The writer is non-recursive by construction (call-graph cycle check plus a debug stack watermark) | `writer_hooks.md` 8 |

## 4. Configuration of `cpfe-cir` (M1)

The file is `cmake/macro-conf/default/cpfe-cir.cmakedef`. It must override
the debug base after importing it.

| Macro | Value | Why |
| --- | --- | --- |
| `BACK_END_TYPE` | `BACK_END_TYPE_CIR` | |
| `DO_IL_LOWERING` / `DOING_SOURCE_ANALYSIS` | 0 / 0 | |
| `IL_SHOULD_BE_WRITTEN_TO_FILE` | 0 | Overrides the debug base (1). `#error` if 1 together with CIR. |
| `FREE_MEMORY_REGIONS_EARLY` | 1 | Must be explicit on macOS. `#error` if 0. |
| `MAINTAIN_NEEDED_FLAGS` | 0 | Overrides the debug base. |
| `NEED_NAME_MANGLING` / `MANGLE_ALL_NAMES` | 1 / 0 | |
| `AUTOMATIC_TEMPLATE_INSTANTIATION` / `INSTANTIATE_TEMPLATES_EVERYWHERE_USED` | 0 / 1 | |
| `ONE_INSTANTIATION_PER_OBJECT` | 0 | |
| `COMPILE_MULTIPLE_TRANSLATION_UNITS` | 0 | |
| `LOWER_DESIGNATED_INITIALIZERS` | 0 | |
| `OVERWRITE_FREED_MEM_BLOCKS` | 1 (debug) | Poisons freed regions. |
| Microsoft extensions | off | |
| `IA64_ABI` | 1 | |
| `COROUTINE_ENABLING_POSSIBLE` | 0 | Until coroutines are designed. |
| `SCOPE_ORPHANED_LIST_PROCESSING_NEEDED` | TRUE (derived) | `ORPHAN_PROCESSING_NEEDED` forces it on, because `NEED_NAME_MANGLING=1`; `back_end_type_audit.md:276` is wrong here. |

## 5. What the FE sends and what `cir_src` computes

The split follows the plan ("FE sends vs consumer computes"). For v0 (C),
the FE sends:
- record layout (size, data size, alignment, field byte/bit offsets and
  widths);
- type sizes and alignments;
- linkage, names, and constant values.

`cir_src` builds CIR record types with padding, the bit-field storage units,
`cir.record_layouts`, string-literal globals with unique names, and
`main`'s implicit `return 0`.

## 6. Milestones M0–M2 (owners)

**M0 (cir-config):** the `BACK_END_TYPE` refactor, following
`research/back_end_type_audit.md`. It is proved with
`edg-macro-identity-check` (byte-identical preprocessed output and an
identical `--dump_configuration` apart from the new line) and a box day
suite against a baseline.

**M1:**
- **cir-config:** the `cpfe-cir` target and cmakedefs, CIR arms and
  `#error`s, `--gen_c_file_name`, `EdgCir` linking, the `cir-env` base and
  config skeleton, and the isolation check.
- **cir-writer:** `ecil_write`/`ecil_sink`/`cir_be` emitting the preamble,
  `F_HEADER`, an empty `F_GLOBALS` and `F_END`, plus `F_ABORT`; the
  `--ecil_output` option.
- **cir-lib:** the project, `lib/format`, `ecil-dump`, `ecil-asm`, the C
  API, `edg-cir`, and an empty module emitted to `.o`.

**M2:**
- **cir-writer:** the full v0 writer and per-function streaming.
- **cir-lib:** EDG-CIRGen v0 and the pipeline.
- **cir-config:** `edg_x86_64_cir` and `_2p`, plus expectations.
- **Gates:** the curated smoke list passes, the C corpus has no crashes, the
  stress and RSS reports are done, and the default configs are unchanged.

## 7. Follow-ups from gate R (owners; due by the M2 gate unless noted)

| # | Item | Owner |
| --- | --- | --- |
| P1 | Threading and reentrancy rules are now in `edg_cir.h`. MLIR verify/erase runs at finish on the worker, never per function on the caller's thread. Diagnostics are queued to the calling thread. The FE callback must not reach `error()` → `ecil_abort()` → consume. | cir-lib, cir-writer |
| P2 | GNU baseline for the corpus: (a) a list of ignorable attributes (`noinline`, `noipa`, `noclone`, `used`, `unused`, `cold`, `hot`, `always_inline`, …); (b) a generic library-builtin rule (`__builtin_X` → call `X` when the FE marks X as a library builtin) instead of a hand-written list; report the pass rate both with and without GNU-flagged tests | cir-writer (writer), cir-config (corpus split) |
| P3 | `long double`: a single encoding, `FBITS`. The writer diagnoses constants it cannot convert exactly on its host; Linux x86-64 goldens are authoritative | cir-writer |
| P4 | The `F_GLOBALS` walker skips static locals (already defined in `F_REGION`) and never calls `get_variable_initializer` on them; orphan lists include them | cir-writer |
| P5 | Clear `function_def_table[n].scope`/`.memory_region` in a CIR arm of `free_memory_region`; matters from M3 | cir-writer |
| P6 | Deterministic emission order (spec rule 7); `_2p` byte-identity enforces it | cir-writer |
| P7 | Alignment is derived by the consumer (spec 8 preamble); packed-record tests in M2 | cir-lib |
| P8 | `HDR_TYPE_ROLE(va_list)` is allowed in any declaration section; the `__va_list_tag` record has exactly 4 fields | cir-writer, cir-lib |
| P9 | Lazy decode (M5): emit shared definitions (string literals, …) in `F_DECLS` so `F_REGION` frames stay skippable | M5 |
| P10 | C regions with local struct types are kept (`contains_local_class_type`) but still streamed. The RSS report says the in-process MLIR module stays resident. GlobalDCE is added explicitly at -O0 | cir-writer, cir-lib |
| F7 | `ecil_abort()` is idempotent and a no-op after `F_END`/finish. The `cir_be.c` diagnostic callback queues messages and reports them through EDG `error()` only after the API call returns | cir-writer |
| C9 | The `referenced`-based skip from `writer_hooks.md` §4 mitigation (2) applies to variables at `F_GLOBALS` only, never to functions | cir-writer |

## 8. Errata to the research documents (the spec wins)

`ecil_format.md` and `ecil_format.h` are normative. Corrections:

| Ref | Research text | Correction |
| --- | --- | --- |
| a | `cirgen_map.md:313-335`: bracketed `CASE_BEGIN/CASE_END` | Inline `CASE_*` markers. The consumer emits empty-region marker `cir.case` ops and statements follow in the enclosing region (spec 8.4) |
| b | `cirgen_map.md:246`: `LAND_END`/`LOR_END` push `bool_to_int` | They push **bool**; the writer emits the cast (spec 8.9) |
| c | `il_to_ecil_map.md:302`: no record for `&x` | `<x> ADDR` |
| d | `il_to_ecil_map.md:316`: `VA_START` pops ap and the last parameter | `VA_START` pops only `ap` |
| e | `il_to_ecil_map.md:131,278`: `LOCAL_VAR` in the declaration section | `LOCAL` sits in the body at the point of declaration and may appear between expression records (spec 8.3) |
| f | `ecil_format.md` v0.1: "parameter types are the ABI (promoted) types" | Declared types for prototyped functions; promoted types only for a K&R `no_proto` definition (spec 8.2) |
| g | `ecil_format.md` v0.1: `VAR_INIT` only in declaration sections | `C_*` records may feed `VAR_INIT` in declaration sections and `INIT_CONST` in bodies (spec 8.10) |
| h | `cir_api_inventory.md:142`: put `static_local` on `get_global` for static locals | Not for unguarded C statics: the verifier requires a guard. The flag is informational (spec 8.2) |
| i | `cirgen_map.md:186`, `cir_api_inventory.md:140,476`: "K&R unprototyped calls: NYI → diagnose" | Supported through the variadic-bitcast rule (spec 8.8) |
| j | `il_to_ecil_map.md:210` / `ecil_format.md` v0.1: falling off a non-void C function is unreachable | See spec 8.3: C returns the uninitialized value |
| k | `il_to_ecil_map.md:208`: C99 inline-only definitions are declaration only, decided at pop | Always streamed, with the final status in `F_GLOBALS` (spec 8.2) |
| l | `il_to_ecil_map.md:368-371`: on an unsupported construct, discard the frame buffer | Discard only the function's body records (spec 8.11) |
| m | `il_to_ecil_map.md:151`: x87/quad constants as hex text | `FBITS` only (spec 8.6) |
| n | Opcode names in the research docs (`DISCARD`, `TOBOOL`, `PTR_STRIDE`, `BFIELD`, `COND_END`, `CALL G n`, `K_AGGR`, `STR_LIT`, …) | Use the names and arities in `ecil_format.h`: `DROP`, `TO_BOOL`, `PTR_STRIDE`; `FIELD` covers bit-fields; `WHILE_BODY`/`DO_END`/`FOR_STEP`; `CALL(g,t_call,n,flags)`; `C_AGG_*`; string literals are `DECL_VAR(string_literal)` + `C_STRING` + `VAR_INIT` |

## 9. Open items carried into M1–M2

- The worked example in `ecil_format.md` section 10 is regenerated with
  `ecil-asm` in M1.
- `type_info::name` and other `edg_cir_rt` gaps only matter for C++ (M3).
  Resolved in M4 S3: `edg_cir_rt` defines `std::type_info::operator==`, `!=`,
  `before` and `name()` with libstdc++ semantics (a leading `*` name compares by
  address), for streams built without scraped headers, where EDG's built-in
  `type_info` declares them out of line and GCC 13+ libstdc++ exports none.
- Function attributes (`nounwind` for C, `noinline` at -O0, `uwtable`,
  frame pointer) are absent from the spike's LLVM IR. They are not needed
  for correctness. cir-lib adds `nounwind` for C functions in M2, and the
  rest later.

## 10. M3: core C++ (session 2)

The contract is `ecil_format.md` §11 (ECIL 0.8 declares every v1 record; 1.0
at the M3 gate). The research behind it:
- `research/m3_ecil_v1_design.md` (the design, with the spike verdicts in §8);
- `research/cxx_cir_shapes.md` (CIR shapes at the pin);
- `research/il_to_ecil_map_cxx.md` (IL facts and writer mapping).

| Topic | Decision | Evidence |
| --- | --- | --- |
| Exceptions | The FE keeps exceptions on. The writer sends a no-exceptions stream (`HDR_LANG.exceptions` = 0): emitted functions with try/throw are dropped and diagnosed, and EH-only cleanups are sent as `eh` and ignored until M4 (user decision) | ~450 of 1,728 preprocessed gnu/cpp tests contain try/throw in expanded headers |
| Instantiation | `DEFAULT_INSTANTIATION_MODE=tim_used` in the cpfe-cir cmakedef (user decision) | `il_to_ecil_map_cxx.md` O2 |
| Internal names | Itanium internal manglings (`_ZL…`, `_ZN12_GLOBAL__N_1…`); no module id from mtime or cwd (user decision) | The module id made names nondeterministic (`il_to_ecil_map_cxx.md` 2.1) |
| Local statics | `_ZZ<fn>E<name>[_n]` from a CIR-gated `lower_name.c` helper | `get_mangled_variable_name` gives `_Z3cnt` (2.2) |
| C2/D2/D0 names | A CIR-gated helper overriding `ctor_dtor_kind` | 2.2 |
| C1 strategy | Alias of C2 (external), C5 comdat + alias (weak_odr), substitution (discardable) | Spike 4 |
| Returns | Through `__retval` while any cleanup is open | Spike 2: a silent miscompile otherwise |
| Copy elision | Exact store/load shapes for NONTRIVIAL_ABI records; `DROP` only with a trivial dtor | Spike 1 |
| Conditional cleanups | Flag-guarded scope opened at the outermost conditional record | Spike 3 |
| Late names | NAME_BIND resolved at the file-scope hand-off, with a CHECKING re-mangle | 3 of 1809 names change after hand-off (2.1) |
| RETRACT | Evaluated by the writer at the file-scope hand-off; the consumer marks the definition discardable | `remove_unneeded_instantiations` skips freed regions (2.3) |
| Vague linkage | `routine_might_exist_in_multiple_copies` and not static → linkonce_odr + COMDAT; explicit instantiation → weak_odr | `use_comdat` is lowering-only (2.5) |
| Unsupported discardables | An unreferenced dropped *function* with internal or `linkonce_odr` linkage is erased with a warning (user decision, 2026-10-11). Dropped variables, and referenced or external functions, stay errors | Header inline functions with M4 constructs no longer fail TUs that don't use them; +55 C++ cases. It applies to C too, but the C pass count did not change: the +50 C cases at the M3 gate are all `__int128` tests |
| Roots | Dropping a function or variable with `constructor`, `destructor`, `used` or `init_priority` is a `cir_error` | Otherwise the erase rule would lose them silently |
| Release FE configuration | `linux-gcc-release` differs from `linux-gcc` in FE macros (`NEW_CAN_BE_FOLDED_INTO_CTOR`, `PRAGMA_WEAK_ALLOWED`, …). The writer handles folded `new` (class `operator new`). The gate's `release-smoke` step runs the shipping configuration | A release-only wrong-operator-new bug was found |
| Region keeps (CIR) | Prototype-instantiation regions and regions with `expr_node_refs` are kept to the end of the TU; lambda call operators were already kept | FE use-after-free found by ASan region poisoning (`gnats-27775-run`, `pr69355`). FE code assumes these regions persist |
| ASan region poisoning | `free_mem_block`/`alloc_mem_block` poison and unpoison pooled blocks under ASan (CIR only). The `poison` gate step compares poisoned and unpoisoned builds | Pooled regions are otherwise invisible to ASan |
| `__int128` | Supported (types, full-width constants, arithmetic, calls). A switch with negative or wider-than-64-bit labels is diagnosed (upstream lowering limit) | — |
| Noreturn calls | `cir.unreachable` follows them, except inside an open cleanup scope (FlattenCFG requires the body to exit) | Keeping `unreachable` preserves dead-code removal; dropping it everywhere broke three C link tests |
| ECIL 1.0 | Frozen at the M3 gate; the minor-7 rules are unconditional; 0.x streams are rejected | — |

## 11. M3.1: the re-look items (session 3)

Gate M3.1 settles each "Needs re-look" item of `archive/handoff_2.md` §5 in one of
three ways. It is fixed with a test, or it is measured and moved to a later
milestone with numbers (`research/m31_reassessment.md`), or it is decided. The
writer-side rules are in `writer.md`. The contract additions are ECIL 1.1
(`ecil_format.md` §6 and §11).

| Topic | Decision | Evidence |
| --- | --- | --- |
| ECIL 1.1 | Minor additions only: the `unsupported_reason` supp key, `CMP3WAY` (0x9D) and the `STATIC_INIT` flag `PARTIAL`. The §9 validation tightenings (strict data size, the 11.12 constant rules) apply to every minor | Older 1.0 consumers skip the supp key; streams that use a new opcode or flag are rejected by a 1.0 reader (`bad_newer_minor_*` fixtures) |
| Unsupported reasons | Reasons are bounded by `ECIL_REASON_MAX`, not `%.100s`. Each unsupported declaration carries its reason in the stream, and the library appends it to the finish-time error. FE diagnostics in system headers stay suppressed | A dropped header function now reports why it was dropped; 437 C and 1053 C++ expectation files changed in text only |
| Target triple | The writer captures the OS right after `init_predefined_macros` (CIR-gated call in `fe_init.c`), not at the first hand-off | `#undef __linux__` in a source file no longer changes the triple. `-U__linux__` on the command line still gives an unknown OS (documented) |
| Pending records | A CIR-gated hook at class completion (`class_decl.c`) sets a dirty flag. `ecil_complete_pending_records` rescans only when it is set | Streams are byte-identical on both corpora; Ir is −11.7% on a TU with many pending records and about 0 elsewhere |
| Symbol clashes | An `extern "C"` function named with a mangled structor symbol is diagnosed (shared-symbol rule). A dropped external non-discardable definition is an error, not a warning | `pr77550` (the test defines the C1 of `_Alloc_hider` by hand) |
| C++17 class assignment | When the order could be observed, the right operand is kept by address and read after the target is designated: the object (a cv-adjusted glvalue included), or the full-expression temporary of a prvalue. A call returning a trivially copyable class value, and a class constant that is not a glvalue, are fixed values and are kept as values. Any other right operand (a conditional, a comma expression, the result of an assignment), and a class assignment nested in the right operand of another, are diagnosed | M3 spilled the value before the target, a silent miscompile (R1-2). Goldens `writer-cxx-class-assign-*` |
| `--old_for_init` | The for-init declaration, its initialization and its cleanup are hoisted before `FOR_BEGIN`, so the destructor runs at the end of the enclosing scope | `edg/rma/lifetime25` is back in the C++ smoke list |
| `<=>` | FE-synthesized locals without a declaration statement are declared. The built-in `<=>` maps to `CMP3WAY` → `cir.cmp3way`, and the category object is built from library constants | 14 corpus cases now pass (the `spaceship-synth*` family) |
| Nested lambdas | A capture of a variable the enclosing closure captured reads the enclosing closure's member through its `this` | `gnats20538-lambda-3` and one more case |
| `cpp1z/elide2` | Not a writer bug: the FE IL marks the `S&&` member temporary as an expression temporary (DR1697). Documented; the reference fails too | `writer.md` |
| Constant `if` (user approved) | Only the live arm is sent when the FE folded the condition to an integer constant and the dead arm holds no reachable label or unknown statement structure. `if constexpr` is unchanged | 7 `link_error` tests go FAIL→PASS; the C asm changes are all in these files |
| Partial static initialization | A partly constant aggregate of static storage duration is `VAR_INIT` (constant elements, zero for dynamic ones) plus `STATIC_INIT PARTIAL` (dynamic elements only). Skipping is per initializer level. Excluded: `thread_local` variables, vague-linkage variables, and local statics of functions that may exist in several TUs; these keep zero data and the full (guarded) initialization, as clang does. A repeat of an aggregate with a dynamic part is diagnosed | `cpp0x/constexpr-static4`. R2 found a blocker: a global skip flag also dropped constants in nested temporaries. Fixed per level |
| Inheriting constructors | The inherited constructor gets the original by-value arguments, not a copy | P1 found a real miscompile (`forwarded_parameter`) |
| Members of nested unnamed classes | They get the `Ut_` name and the enclosing class's linkage (vague when inline), and so do their local statics, as g++ and clang do | P4 two-TU probe; `writer-cxx-names-unnamed` re-recorded |
| Region keeps | Lambda call operators are kept only when they can be evaluated as constants later (`is_constexpr`, or the closure has a conversion function). A function declared constexpr that is not one (`is_declared_constexpr`) is kept too: the constant evaluator reads its scope (`constexpr-fno-elide-ctors1`). The pack-reference keep stays (freeing it breaks `gnats-26823`), but `find_binding_for_pack` no longer reads the region: `scope_stk.c` keeps the pack facts in the pack reference | The ASan poison runs are clean. In-process and keep-regions are equal in a release build |
| `tu_walk` | Each class is queued once | `gnats-26324` used more than 30 GB in CIR (exponential walk). It now takes 0.02 s and 45 MB |
| Strict data size | An inconsistent `dsize` is a format error in the validator (unions exempt) | Made visible a writer bug with zero-width bit-fields (R1-1) |
| P3 classification | No change needed: 27 pairings × 4 probes (tail padding, empty classes, `[[no_unique_address]]`, sub-object copy) match g++ and clang | `cxx-abi-{tailpad,empty,nua,subcopy}` run tests |
| C++17 purity spills | Moved to M5. 1450 spills in 178 C++ cases; treating member selection as a leaf in `expression_is_pure` would halve them | W15 |
| Cost growth | Still "watch upstream". Nested ifs, loops and cleanups are quadratic in the upstream verifier, passes and lowering; nested `cir.array.ctor` is cubic in the passes. Unchanged since M3 at the same pin | `m31_reassessment.md` §a |
| In-process residency | Moved to M5 (per-chunk module split). The MLIR module is about 20 KB per C function, and the peak, at CIR→LLVM lowering, is 69–77 KB per function (427 MB at 6000 functions) | `m31_reassessment.md` §b |
| Microsoft mode, native Windows | Moved to M7. 49 cases are skipped (45 of them pass in the reference, 2.6% of the C++ corpus); upstream's MSVC CIR ABI is a stub | `m31_reassessment.md` |
| Builtin generator drift (C5) | Deferred as FE maintenance (user). The checked-in `builtin_defs.h` stays authoritative | The generator inputs for gcc 16.2 and the Lx tables cannot reproduce it without a table change |
| Crash gating | An FE crash is excused (`edg-cir-summary` `crash_excuse`) only when the reference crashes the same way and neither the message nor any backtrace frame names writer code. Then one of these must hold: the compile output equals the reference's recording without the CIR notes *and* the crash has an identity (an assertion with file:line, an "Internal error" line, or a symbolized frame); or a symbolized backtrace has no writer frame (and the assertion, if the reference's crash is one, is the same); or the assertion text, file:line, function and source position equal the reference's. A bare signal is never excused by these rules. A new gate step, `crash-sweep`, runs every test type, not only the corpus types. A crash that the rules cannot excuse but that was reviewed as the reference's own is pinned in `tests/.edgy/filters/cir-excused-crashes.txt` by its assertion text or, for a bare signal, by the signal plus equal output | The sweep found six CIR-only FE crashes in `fp`/`fn` tests that the corpus gate could not see; all six are fixed. Seven reference crashes are pinned: three assertions reported at a different position, and four bare `SIGSEGV`s that the reference also has |

## 12. M4: virtual functions, RTTI, exceptions, member pointers (session 3)

The contract is `ecil_format.md` §12 (ECIL 1.2). The research behind it:
- `research/m4_ecil_design.md` (the design and how it became §12);
- `research/m4_cir_shapes.md` (spikes K1–K7 and K9 at the pin, gaps G1–G8; K8 is the upstream-drift study);
- `research/m4_fe_facts.md` (the FE's facts against clang);
- `research/m4_upstream_drift.md` (upstream after the pin);
- `research/il_to_ecil_map_m4.md` (the writer's IL map and probes).

| Topic | Decision | Evidence |
| --- | --- | --- |
| Facts and mechanics | The FE sends slots, final overriders per subobject, the primary base, `nvsize`/`nvalign`, class manglings, emission and linkage. The library ports clang's `ItaniumVTableBuilder`, `VTTBuilder` and RTTI layout (`cir_src/lib/abi`, LLVM-free, explicit stacks) | 7712 of 7716 FE facts agree with clang over 761 classes; `lib/abi` is diff-clean against clang on about 1180 vtable and VTT blocks |
| ABI tiebreak (user) | Follow clang where clang and g++ differ on an ABI-visible detail. Exceptions: object layout is the FE's (`vbase13`, the Itanium "nearly empty" clause, as g++); the typeinfo name of a TU-local type has g++'s `*` prefix (user decision 2026-10-12), so libstdc++ never equates two TU-local types of different TUs | `m4_fe_facts.md`; libstdc++ `type_info::operator==` |
| LLVM pin (user) | No local llvm-project patches. Upstream gaps are worked around in the library or diagnosed; a pin bump only if upstream has the fix | K8 drift: 264 commits after the pin, none fixes a known M4 gap |
| `uwtable` (user) | On every function, C included | C asm changes only in `.cfi_*` (the asm diff normalizes it) |
| Upstream gaps | G1: the library adds `__cxa_free_exception` around the exception initialization. G2: a `#cir.method` constant with an adjustment is emitted in its lowered `{i64, i64}` global form, or as a runtime `derived_method`. G4: `.base` is `nvsize` bytes. G7: new-with-temporaries uses deactivatable cleanups (CIRGen's conditional `new` order is wrong; ours follows g++ and clang). G8: a null data-member pointer is −1, so its types are not zero-initializable | `m4_cir_shapes.md` |
| Throw-operand temporaries (user) | Destroyed during unwinding, as clang does (g++ destroys them before `__cxa_throw`) | Box test: `std::uncaught_exceptions()` 1 under clang, 0 under g++ |
| Structors with virtual bases | Both variants are streamed, with no C1 alias. D1 is synthesized by the writer as "D2, then the virtual bases" (equal in behavior to clang's duplicated body, not byte-equal). The library adds the VTT parameter | K1 |
| vptrs in constants | No record names them; the library fills every vptr as clang's `ConstStructBuilder` does | K9 (named K8 in cir-lib's notes) |
| Key function and vtable linkage | The writer's, computed with clang's rule from `inline_in_class_definition` (the FE's own decider uses `is_inline` in this configuration) | `il_to_ecil_map_m4.md` 8.1 |
| `NOTHROW` | From the FE predicates `is_non_throwing_routine` and `is_nothrow_type`, and since 1.3 (M5 S2) also from clang's unconditional nothrow (`n`) builtin table for C-linkage library functions, excluding glibc's cancellation points (`ecil_format.md` §12.6). A wrong `NOTHROW` skips cleanups silently | — |
| `cir.try_call` in CallConvLowering | Not a gap for us: CallConvLowering runs before FlattenCFG and EHABILowering, so it never sees `try_call` | `m4_upstream_drift.md` listed it as NYI upstream; the gate M4a review noted the pass order |
| Base zero-initialization | `INIT_ZERO_BASE` writes only `nvsize` bytes, so a virtual base or field in the base's tail padding survives | Gate M4a review finding 3 (`EmitNullBaseClassInitialization`) |
| Library assumptions on the writer (S1) | Covariance is derived from the return types for any result class, polymorphic or not (S1 review: the earlier "dynamic class with vtable facts" assumption dropped return adjustments silently). Every virtual function a defined vtable references is declared. A defined vtable has its class typeinfo `DECL_ABI_DATA` when rtti = 1 (otherwise a fatal diagnostic). A return-adjusting thunk of a variadic function is diagnosed (CIRGen has the same gap). With exceptions = 0 the D0 cleanup is `normal` | cir-lib S1 lit tests `bad-cxx-*` |
| Null data-member pointer in a zero-initialized base (interop caveat) | We write −1 (the standard and clang). g++ writes 0 for a null data-member pointer inside a base subobject of a zero-initialized or value-initialized derived object. Our code reading such a g++-made object sees offset 0, which is not null | S3 review; probe `s3_dmp`, golden `writer-cxx-dmp-zero-init` |
| `std::type_info` members in `edg_cir_rt` | `operator==`, `!=`, `before` and `name()` mirror libstdc++ exactly (with merged names off): a `*`-prefixed name compares by address only against another `*` name | S3 review found a non-strict `before`; fixed |
| Throwing destructors in cleanups | Pending cleanups run when a normal-path cleanup throws (calls in cleanup regions are invokes into the enclosing scopes at the pin), as in g++ and clang. Two cases follow classic clang rather than g++: the element whose constructor's full-expression threw in an array constructor loop is not destroyed, and the returned object is not destroyed when a later destructor throws (CWG2176). An array whose element destructor may throw is diagnosed: the pin skips the elements before the one that threw (upstream; classic clang and g++ destroy them) | cir-lib run tests `cxx-s4-eh-cleanup-throw`, `-array-ctor-arg-throw`, `-return-value`; clang 21 and g++ 15 on the box |
| `__builtin_is_pointer_interconvertible_with_class` on a union that is not standard-layout | True, as g++ and the FE's own constant folding give (so compile-time and run-time answers agree); the standard's wording ([meta.members]) says false. GCC's test `is-pointer-interconvertible-with-class2` expects true; clang's library lacks the function | M4c review follow-up; writer probe `s5_pmb_*` |

## 13. M4.1: the M4 follow-ups and -O (session 4)

Gate M4.1 settles the small items of `archive/handoff_3.md` §8 item 4 and plumbs the
optimization level into ClangIR, which the user moved into this gate. After
the first -O2 baseline, the user also put three fixes for failures caused by
our IR into it. The writer-side rules are in `writer.md` §10 ("1.3"). The
contract opens ECIL 1.3 (`ecil_format.md` §6, §11.2). The plan is
`~/.claude/plans/we-are-going-to-graceful-riddle.md`.

| Topic | Decision | Evidence |
| --- | --- | --- |
| `--cir_opt_level=N` | A CIR-gated FE option, 0–3, default 0, `pchek_command_line`. `cir_be.c` passes it to the library, which already had `opt_level`. | `src/cmd_line.c`; smoke at -O2 in both modes; `_2p` asm equals in-process asm at -O2 |
| `--cir_max_depth=N` (M6.1d) | A CIR-gated FE option in the C API encoding (0 not given, `0xFFFFFFFF` for a given 0 = no limit, else N): the writer drops a function or variable that nests deeper and says so, and `cir_be.c` passes it as the C API 3 `max_depth`; `cpfe-cir-2p` forwards it as `edg-cir --max-depth=N`, eccp passes it in the cir-env base only. No stream field carries it (decision 63). | `src/cmd_line.c`, `tests/tests/cir/writer/writer-depth-*` |
| `__OPTIMIZE__` / `__NO_INLINE__` (user) | Predefined by gcc's rules in CIR builds: `__OPTIMIZE__` at N≥1, `__NO_INLINE__` at N=0. `-Os` maps to 2 without `__OPTIMIZE_SIZE__` (documented approximation). | `src/macro.c`; `cir/config/opt-level-macros-*` |
| eccp and two-process mode | eccp maps `-O`, `-O<N>`, `-Og`, `-Os`, `-Oz`, `-Ofast` and `--optimize=N` to `--cir_opt_level` only when the cir-env `edg_eccp_config` sets `EDG_CIR_MAP_OPT_LEVEL=1`. The test's own option wins. `cpfe-cir-2p` forwards the last level to `edg-cir -O<N>`. | Reference configurations unchanged (eccp `--driver_debug` identical) |
| `EDG_CPFE_DEFAULT_OPTIONS` in containers (user) | `edgdocker` forwards it only when set. The gate's `Context` drops it, and only `opt-corpus` sets it for its own runs. | Review part B |
| `opt-corpus` gate step (user) | Both corpora at -O2 in `_cir`, and the smoke lists at -O2 in `_2p`. Each run carries a canary that must report "optimizing". Smoke asm at -O2 must differ from -O0. Any new crash, timeout or kill fails unless it has a triage line. A stale triage line fails. A PASS→FAIL attributed to our IR is shown to the user; it blocks the M5 gate unless the user accepts it. | `research/m5_baseline.md`; `tests/.edgy/filters/cir-opt-triage.txt` (17 lines, 1 our-IR: `builtin-ctype-1`, undiagnosed, moved to S2) |
| `.c` side files (user: CIR only) | With `EDG_CIR_C_SIDE_FILES=1`, eccp gives a `.c` side file of a C++ test `--c`, unless the options choose a language mode or `--multi_trans_unit`. | abi/empty12, 16–19, 22, 25, 26 pass; empty13 fails in the reference; empty14/15 follow clang |
| `ZERO_BYTES` validation | A glvalue made directly by `DEREF` may be zeroed by a whole multiple of its type's size. Every other glvalue is bounded by its type. This is a tightening for every minor; no M4 writer stream breaks it. | Old against new library over every writer golden, probe and corpus stream: 0 newly rejected |
| Library stack floor | A pop, `DUP` or `DROP` below the innermost frame's value base is an error at the offending record. | `bad-stack-floor-*` |
| Guard worker | `exit()` on the worker no longer crashes or deadlocks (two bugs). The worker and the `RunSafelyOnThread` fallback both get an mmap'd 256 KB alt stack with a guard page, and the CrashRecoveryContext handlers get `SA_ONSTACK`. | capi child-process tests; mutation checks |
| `nobuiltin` (user) | Every function whose final symbol is one of LLVM's 48 replaceable `operator new`/`delete` names gets `nobuiltin`, so LLVM never deletes or folds a TU's own allocator. Elision through `builtin` on new-expression calls waits for S2, because it needs a stream fact. | 6 -O2 corpus cases FAIL→PASS (new11, sized-dealloc1, aligned-new3, defaulted19, new41, delete1) |
| GNU `noinline` (user) | ECIL 1.3 supp key 14 on every `DECL_FUNC` issue, sticky, honored in streams of every minor. The writer's multi-key blob builder replaces the single-key one. | `20070507-1` passes at -O2; `writer-noinline*` |
| Static locals and nested routines (pr39188) | A static local of a function with vague linkage is `linkonce_odr` with `COMDAT`, and so is every routine nested in such a function (local-class members, lambdas, invokers, special members), unless it is TU-local. That is clang's rule. A static anonymous union is named after its first member and discriminated in the same sequence as the named locals. | A 26-shape probe against clang and g++; 9 mixed-TU cases at -O0 and -O2; 73 C++ streams changed, with 0 status changes |
| Shared-symbol bodies | One G-id has one body. An inline-only body (`gnu_inline` extern inline, C99 inline-only) of a symbol that already has a body is not streamed. A real definition of such a symbol is a `cir_error`: two definitions with one asm label (gcc fails in the assembler), or a definition after an inline-only body. With `__OPTIMIZE__` defined, glibc's `<string.h>` defines two `gnu_inline` overloads of `memchr` with one asm label, which the library rejected as "defined twice". | `writer-cxx-gnu-inline-shared-symbol` and two `-negative` goldens; boost/lexical_cast and circular_buffer compile at -O2; 0 corpus stream changes |
| `__debug_level` | Defined in `edg_cir_rt` as its own archive member. | `rma/lifetime18` passes |
| `init/ref16` | `value_is_pushed` looks through `eok_class_rvalue_adjust`. | 1 corpus stream changed; golden `writer-cxx-class-rvalue-adjust-arm` |
| Gate tooling | `perf` has a 2% default limit and requires a baseline. `rss` has per-row ceilings and covers the C++ generators. `eh-probes` requires at least 1 probe. `mixed-tu` checks its row count, names REF-FAIL rows and accepts only listed XFAILs. | Review part B |
| ECIL 1.3 | Opened at M4.1 with key 14 and blobs with several keys. Freezes at the M5 gate. | `ecil_format.md` §6 |
| Upstream pin | The drift study recommends 2d6f180e (M5p). The candidate builds with one adaptation and passes ctest and lit. | `research/m5_upstream_drift.md` |

## 14. M5p: the llvm-project pin moves to 2d6f180e (session 4)

The user chose the bump after the drift study (`research/m5_upstream_drift.md`)
and cir-lib's candidate measurements (`research/m5_library.md` §6, placed at
M5a). No local llvm-project patch is used.

| Topic | Decision | Evidence |
| --- | --- | --- |
| Pin | `894bfff5` → `2d6f180e` (main, 2026-10-19). Images `edgcpp/{llvm-cir,cir-env}:latest` point at 2d6f180e. The rollback images are tagged `:894bfff5`. | `clang --version` in both images |
| API adaptation | `LoweringLangOptionsAttr::get` gained an `hlsl` bool. `CIRCompat.h` passes every argument by name, so a reorder in a later bump fails loudly. | ctest 4/4 presets; lit 190/190 |
| Aggregate `?:` (nrv5) | After upstream 036efe53, CallConvLowering rejects a record value that leaves a region through `cir.yield`. The aggregate conditional now stores each arm into a `tern.tmp` slot and loads after it, as clang's CIRGen writes into the destination. It is our only record-yielding path. | `cxx-tern-record` (plain, global dynamic init, static-local init, nested) at -O0 and -O2 |
| What the pin changes | Every function gets `nounwind` (1af48d87), so the LSDA has no entries for calls that cannot throw. By-value records are coerced through memory (036efe53; the classification is unchanged). Constant arrays with trailing zeros lower as packed structs with a `zeroinitializer` tail (same bytes). Two -O2 corpus gains (`builtins-41`, `builtin-round-roundeven`); `c/pr78468` fixed. | asm attribution of all 94 C and 209 C++ changed files (`asm_churn_classify.py` plus the body-versus-module IR split); 0 unexplained |
| Not fixed by the pin | Quadratic lowering of wide vtables and diamonds, nested-try CIRCanonicalize, FlattenCFG's array-element EH gap, G1–G8, the extern member-pointer CXXABI crash. The library workarounds stay. | Watch list before and after: none worse; perf instruction counts −1% to −3.4% |
| Lean gates (user) | Small gates run the steps their change set can affect. `edg-cir-gate-evidence --lean AREAS` derives the required areas from `git diff` and refuses an uncovered set. The full gate runs once at M5. | Gate tool self-tests (78) |
| Baselines | `m5p-base-*` (asm, cpp-asm, status, perf, rss), with rss ceilings re-derived from minimum-of-3 ASan runs | M5p evidence `checkpoint-20261019-171311` |

## 15. M5: speed, bounded memory and optimization facts (session 4)

The M5 design, its targets and the trade-offs are in `research/m5_design.md`;
the results, the gate evidence and the open items are in `archive/handoff_4.md`. This
table keeps the decisions that later work must respect.

| Topic | Decision | Evidence |
| --- | --- | --- |
| Lazy emission (S1, user) | The library defers the bodies that every TU defines itself (internal, private, `linkonce_odr`, INLINE_ONLY), keeps their records validated, and replays the reachable ones at finish only. A missed reachability edge is an internal error, never an undefined reference. `EDG_CIR_FLAG_EAGER_BODIES` turns it off; tools that compare every body run eager. | `lazy-identity` gate step: lazy and eager output identical on both corpora and the pinned units; `lazy-*` lit tests |
| Verifier off in lowering | The per-pass verifiers run only under `EDG_CIR_FLAG_VERIFY_EACH`. `lowering-drift.test` compares our lowering with upstream's `lowerDirectlyFromCIRToLLVMIR`, so a pin bump that changes it fails. | -26% on the lowering stage, identical asm |
| Optimization facts (S2, user) | Parity with clangir at the pin on the high-value attributes (nounwind, noundef, nonnull, dereferenceable, align, memory, mustprogress, noreturn, builtin, inlinehint, alwaysinline); the rest is reported, not gated. LLVM `nounwind` and "cannot throw" (`nothrow`, no invoke) are different: noexcept gives `nothrow`, GNU pure/const give `nounwind`. | `attr-diff` gate step; `s2-*` lit tests; `archive/handoff_4.md` §4.1 |
| Library facts (S2) | pure, const, noreturn and nothrow of C library functions come from clang's `Builtins.inc` at the pin (letters U, c, r, n; unconditional only), generated into `src/builtin_libc_attrs.h`. `fprintf`, `vprintf` and `vfprintf` are not nothrow (cancellation points). | `dev_tools/builtins/generate-libc-builtins.py` |
| Allocation elision (user) | `builtin` on new-expression calls of the replaceable allocation functions, as clang; the -O2 tests that depend on non-elision are triaged. | `cir-opt-triage.txt` |
| Chunked lowering (S3, user) | Design (a): after lazy replay and the CIR passes, a module with at least `chunk_threshold` emitted bodies is lowered in chunks of `chunk_functions` (default 500) and linked with `llvm::Linker` into one LLVM module; optimization and code generation stay whole-module. Default threshold **4000**, raised from 2000 after the gate without re-measurement (user). M5.1 replaced this default with a size rule, 1,250,000 emitted-body bytes (`project.md` decision 14); an explicit value is still a body count. A chunk failure is a diagnosed error. | `chunk-identity` (output identical at one body per chunk), `chunk-rss` (c12000 at 52.3% of the M5p peak) |
| Writer speed (S4) | TU-local memo, inline record helpers that keep the CHECKING checks, `enk_field` as a pure leaf (volatile is never pure), and a sampled name check (`ECIL_NAME_CHECK_ALL` 2000, `ECIL_NAME_CHECK_STRIDE` 16, `ECIL_CHECK_ALL_NAMES` for all). | writer share of release-FE Ir: C -2.15 points, C++ -4.09 points |
| ECIL 1.3, C API 2 | 1.3 is frozen at this gate (`ecil_format.md` §13). API 2 adds `EAGER_BODIES`, `NO_LLVM_PASSES`, `chunk_functions` and `chunk_threshold`; API 1 callers get the defaults. | `capi_tests` |
| Gates (user) | Lean gates for slices; the full gate (`--milestone`) only at milestones. | `archive/handoff_4.md` §3 |

## 16. M5.1: the M5 follow-ups (three sessions)

State and decisions live in `project.md` (§0, §2); this table records what
changed in the design.

| Item | Decision | Evidence |
| --- | --- | --- |
| -O0 always_inline (L2) | An `AlwaysInlinerPass` runs at -O0 after the chunk merge, and an always_inline body is kept for it; test hook `EDG_CIR_TEST_NO_ALWAYS_INLINE` restores the M5 behavior. | `project.md` §9 (M5.1 asm attribution) |
| Default chunk decision (L3) | Size-based: chunk when the emitted-body bytes (reader offset minus the bytes lazy emission dropped) reach 1,250,000; an explicit `chunk_threshold` is a body count (decision 14). No API change. | `chunk-bytes*.test`, `lazy-chunk-bytes*.test`, `chunk-rss`, S1 |
| Guard worker at exit | The detached worker is a leaked, never-destroyed handle and is not woken at process exit: waking it raced `exit` (load-dependent instruction counts under valgrind). Its state already lived in never-destroyed static slots. | `slow-below-threshold` |
| Mangler, `__has_builtin`, CWG2387 | The ungated FE changes (decisions 6, 28) and CWG2387 under CIR only (decision 28a). | `day`, `identity` |
