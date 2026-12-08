# The ECIL writer (what the code does today)

Status: M5 slice S4 (C and C++, ECIL 1.3; sections 9.16 to 9.19 are M4, section 10 covers 1.0 to 1.3, section 11 is M5 S4). This document describes the
implementation in `src/ecil_*.c`, `src/cir_be.c` and the front-end hooks. The
format is `ecil_format.md`; the design rationale is `design.md`; this file is
what a reviewer should check the code against. File:function names, not line
numbers, are given on purpose.

## 1. Files

| File | Contents |
| --- | --- |
| `ecil_write.h/.c` | Encoders (shortest tag encodings), the frame builder (declaration and body buffers, marks), the string table, the word-interning table, the G-id table, id storage, the stream state machine and header, `ecil_hand_off_region`, `ecil_abort` |
| `ecil_type.c` | Canonical types, records, function types, `DECL_FUNC`/`DECL_VAR` introduction and re-issue, symbol-name binding, the library-builtin list, attribute checks |
| `ecil_const.c` | Constant initializers (`C_*` records, C11 6.7.9 normaliser), string literals, variable definitions, `F_GLOBALS` |
| `ecil_code.c` | Function frames, statements, expressions, calls, builtins, dynamic initializers, the unsupported-construct policy |
| `ecil_sink.c` | Sinks: file or stdout (`write(2)`), in-process library session |
| `cir_be.c/.h` | `back_end()`, the library diagnostic queue, `cir_be_warning` |

Everything is compiled only when `BACK_END_TYPE == BACK_END_TYPE_CIR` (or
`ECIL_COMPILE_FOR_TEST` for the writer-only test harnesses in
`cir_src/test/writer`).

## 2. Entry points and lifecycle

`ecil_stream_open` (from `fe_init.c`, after the option processing) opens the
sink and writes the preamble. `F_HEADER` is sent with the first hand-off. Its triple is
captured earlier: `ecil_note_target_triple` is called from `fe_init.c` right after
`init_predefined_macros`, before any source is read (section 7).
`ecil_hand_off_region(n)` is called from `mem_manage.c`
(`hand_off_memory_region`): for a function region it builds one `F_REGION`
frame per function; for the file-scope region it builds `F_GLOBALS`.
`ecil_stream_finish` (`fe_wrapup.c`) writes `F_END` or, when the compilation
has errors, `F_ABORT`. `back_end()` calls `ecil_stream_finish_back_end`, which
lets the in-process sink run the pipeline. `ecil_stream_close` releases the
sink and all tables (`fe_wrapup_part_2` and `fe_cleanup`). `ecil_abort`
(called from `error.c` after the first error) is idempotent.

State machine: `ess_closed` -> `ess_open` -> `ess_ended` | `ess_aborted` |
`ess_failed`. After an abort or failure every hand-off is a no-op.

### Region lifecycle (the front-end hooks)

* `check_for_done_with_memory_region` (`mem_manage.c`) decides streaming and
  freeing separately. A region is streamed when it is not kept for the
  front end's own use, or when it is kept but every function in it has
  finished body processing and it is not in a secondary translation unit
  (constexpr, local class types, `--ecil_keep_regions`). It is freed unless
  it is kept (keep tests, `--ecil_keep_regions`).
* The end-of-compilation sweep (`check_for_done_with_all_function_memory_regions`)
  streams every function region not yet streamed. A function-state map
  indexed by `function_def_number` in `ecil_code.c` records which ones were;
  its states are streamed, dropped, retracted and delayed, and number 0 is
  never tracked. The sweep frees each region it streams unless
  `--ecil_keep_regions`.
* `free_memory_region` clears `function_def_table[n].scope` for the
  functions of the freed region (CIR only), so no stale scope pointer
  survives; `scope_for_function_def` already returns NULL for a freed region.
* `finish_function_processing_for_function_def` (`scope_stk.c`) re-checks a
  region after a late body finish unless the function is still the
  innermost function scope or its region is in use by it.
* The file-scope region is handed off from `fe_wrapup.c` just before it is
  freed; `F_GLOBALS` must therefore not need anything freed earlier.
* `fe_wrapup.c` frees all regions at the end unless `--ecil_keep_regions`
  (`il_display` keeps them too).

The consequence for diagnostics: after wrap-up the file-scope IL (source
file entries) is gone, so every diagnostic reported afterwards by `cir_be.c`
uses a null source position; the library's messages carry their own file
and line. While the stream is open, queued library diagnostics are reported
only after the API call returns; the F_ABORT submission discards them.

## 3. Ids and storage

* G-ids (types, routines, variables, fields) are dense, in order of first
  use; L-ids are per function frame; sids (strings) are dense in order of
  first use. All are assigned in the declaration section of the frame that
  first needs them, and the id tables remember them for later frames.
* L-ids are stored in the IL entry as base + n. The base is the number of
  L-ids used by earlier functions (`ecil_end_lid_epoch`), so the ids of an
  earlier function read as 0.
* Where the id lives: with `ECIL_ID_IN_PREFIX` (CIR builds) in
  `an_il_entry_prefix.ecil_id` (a `uint32_t` that fits the prefix padding;
  `mem_tables.h` has static assertions and `clear_il_entry_prefix` clears it
  so recycled blocks never keep a stale id). In test builds a pointer-keyed
  side table is used.
* Types are interned structurally through a word-sequence table, so equal
  ECIL types share one G-id however many IL types map to them. Records are
  declared first (`TY_RECORD_DECL`) and their bodies emitted once complete,
  after their field types; incomplete ones are pending and completed in a
  later frame (`ecil_complete_pending_records`).
* Symbol names: external and weak functions and variables are bound by
  final symbol name in the word table, so two IL entities with one symbol
  (`__builtin_memcpy` and `memcpy`, an extern declaration and its
  definition) share one G-id; a differing type is a re-issue.
* Re-issue (spec 8.2): a last-emitted table per G-id; `DECL_FUNC` /
  `DECL_VAR` are re-sent when type, linkage, flags or name changed (for
  example when the definition starts, or at `F_GLOBALS` when a C99 inline
  function ends up inline-only).

## 4. What is translated

Frames: `F_REGION` per function (type and string introductions, `DECL_*`,
`FUNC_BEGIN`, `PARAM`s, body, `FUNC_END`); `F_GLOBALS` with pending record
bodies, definitions of file-scope variables (including tentative ones, with
no `VAR_INIT`) in list order, then function re-issues. Static locals are
defined in the frame of their function (named `<function>.<name>`, made
unique) and are never visited at `F_GLOBALS`. String literals are private
`.str`, `.str.N` globals, deduplicated by content in insertion order.

Filters (nothing is sent for): prototype instantiations, deduction guides,
consteval routines, non-real or binding variables, typedefs, extern-only
variable declarations, unreferenced file-scope statics.

Conversions are the writer's job (spec 8.7/8.8): casts are classified from
the canonical ECIL types, `TO_BOOL` for raw conditions, `bool_to_int` after
`CMP`/`LOG_NOT`/`LAND`/`LOR` with the peephole in condition context,
explicit `LOAD` for lvalue-to-rvalue, compound assignment expanded with
`DUP`. K&R definitions use unpromoted parameters with promoted ABI types.
`break`/`continue` are gotos to flagged labels in the front end's IL and are
sent as `BREAK_STMT`/`CONTINUE_STMT`.

Types: integers, `_Bool`, floats (`FBITS` for x87 `long double`; the
constant is checked to convert exactly), pointers, arrays, records
(bit-fields: byte offset plus bit offset and width; zero-width bit-fields
as unnamed fields of width 0; zero-length arrays and zero-size record
members are `empty_for_abi`), functions (variadic, no-proto).  `_Float16` (GNU
or C23 spelling) is `TY_FLOAT` half, `std::bfloat16_t` (`__bf16`) bfloat16
and `_Float128` quad (not opaque): declarations and operations on them are
sent as ordinary ones, and so are their constants (M6.1c, F1; see 9.12,
"Extended floating constants").
Complex, vector and bit-precise types (and any
other type ECIL has no encoding for) are `TY_OPAQUE`: laid out by size and
alignment, so a record containing one keeps its layout.  Declarations with
opaque parameter or return types are sent; a function definition that has
one, and every value-level use of an opaque scalar (a load, an operation, a
conversion, a call argument or result) is unsupported (spec 8.11).  A record
that has a `_BitInt` bit-field is opaque storage as a whole.  A record whose
body could not be written (an unsupported member) is marked failed: its
uses that need a complete record are unsupported.

### Builtins

* Library rule: a call to `__builtin_X` is an ordinary `CALL` of X for the
  names in `builtin_libc_names` (M2.1). That list is in
  `src/builtin_libc.h`, which `dev_tools/builtins/generate-libc-builtins.py`
  generates from the scraped `builtins_*.txt` data:
  - a name X is included when every scrape that lists both `__builtin_X` and
    X gives them the same signature;
  - names with special semantics, or that are not usable with glibc, are
    excluded by a documented list.

  Only `ecil_type.c` includes the header. The large FE builtin tables are
  untouched (see `research/builtin_table_regen.md`).
* `BUILTIN` records: `expect`, `unreachable`, `trap`, `alloca` (also
  `alloca_with_align`), `bswap16/32/64`, `clz`, `ctz`, `popcount`, `parity`,
  `ffs`, `clrsb` (plain, `l`, `ll`, `g` variants), `clzg`/`ctzg` (with a
  constant result for zero, via a temporary and a `TERN`), `add/sub/mul_overflow`
  and their `_p` forms (a temporary receives the result),
  `is_fp_class` (`isnan`, `isinf`, `isfinite`, `isnormal`, `issignaling`),
  `signbit`, `fpclassify` and `isinf_sign` (`TERN` chains over a
  temporary), the ordered comparisons (`CMP` kinds `lt/le/gt/ge`), `one`
  (`islessgreater`) and `uno` (`isunordered`).
* `__builtin_c23_va_start(ap, ...)` is `VA_START`; `__builtin_object_size`
  and `__builtin_dynamic_object_size` are `BUILTIN object_size` (M6.2, O1:
  9.12); `__builtin_offsetof` with a run-time subscript is the address of
  the member of a null object converted to an integer.
* Infinities and NaNs of the extended floating types (M6.1c, F4):
  `__builtin_huge_val*`, `inf*`, `nan*("")` and `nans*("")` with the `f16`,
  `f32`, `f64`, `f128`, `f32x`, `f64x`, `q` and `f16b` suffixes are
  `CONST_FLOAT` (`float_constant_builtin`, `emit_float_constant_builtin`);
  the plain, `f` and `l` forms are folded by the front end. A NaN string
  other than `""` is a call of `nanf128` and the like. The suffixed libm
  builtins (`__builtin_sqrtf128`, ...) are translated since M6.2 (L1: 9.12).
* Everything else is unsupported (`setjmp`/`longjmp`, `apply`, `return`,
  ...), named in the diagnostic.

## 5. The unsupported-construct policy

`ecil_note_unsupported(reason)` records the first reason (the global
`ecil_unsupported_reason`); translation unwinds without touching the
work stacks' invariants. For a function body: the body records are
truncated (the declaration section is kept whole, because the id and string
tables already count what it introduced), `DECL_FUNC` is re-issued with the
`unsupported` flag, and a `cir_warning` names the function and the
construct (for unknown node kinds, the enumerator number: see
`tools/gen_enums.sh`). For a global initializer: `DECL_VAR` is re-issued as
an unsupported declaration. A record left half built when a reason is set
need not be complete. Non-ignorable GNU attributes (constructor, destructor,
alias, ifunc, weakref, cleanup) are unsupported; optimization-only
attributes are ignored.

A declaration whose function type cannot be expressed (for example a
parameter of an unsupported type) is warned about and not sent at all.

## 6. Determinism and non-recursion

Output depends only on the IL and the options: string and G-id order is
first use, tables are insertion-ordered, and nothing iterates over pointer
values. Verified by running every corpus file twice and comparing bytes
(`tools/sweep.sh`, 0 differences over 2564 files).

There is no recursion on IL depth: types, expressions, statements,
initializers and constants run on explicit heap stacks (`ecil_type.c`,
`ecil_code.c`, `ecil_const.c`).

The call-graph check (`cir_src/test/writer/tools/callgraph_check.py`) finds
230 functions and **0 cycles** (M2.1). At M2 there was one cycle:
`emit_leaf` could define a static local (`__func__`, a compound literal)
while building a constant. Since M2.1, such a static local is introduced at
once (`DECL_VAR`). Its initializer is queued and built at the end of the
function or of `F_GLOBALS` (`ecil_queue_variable_definition`,
`ecil_drain_variable_definitions`), so building a constant never builds
another.

In CHECKING builds
`ecil_code_stack_high` records the work-stack high-water mark
(`ECIL_STATS=1` prints it from the writer-only harness).

## 7. Target

The header's target triple has two parts:
- the architecture, from the front end's target flags;
- the operating system, from the target's predefined macros (`__linux__`,
  `__APPLE__`, `_WIN32`).

The whole triple is captured by `ecil_note_target_triple`, which `fe_init.c`
calls (CIR configuration only) right after `init_predefined_macros`, so a
source-level `#undef __linux__` or `#define __APPLE__` cannot change it (golden
`writer-target-undef-os`; GNU mode lets a source undefine a predefined macro).
If the capture did not happen (an error during start-up), the triple is
derived when the header is written, and then only once the file scope exists
(the symbol table cannot be asked before). A command-line `-U__linux__` is
processed before the capture, on purpose: it changes the target identity, and
the library rejects the resulting `unknown` triple.

The sizes of `int`, `double` and pointers, and the integer promotion width,
come from the FE target.

`CHEAP_UNALIGNED_BF` is set for x86 and AArch64.

The in-process sink requires x86-64.

The library accepts x86-64 Linux only; other
front-end targets (the Mac's aarch64) produce valid streams that are only
useful for the writer-only loop, and their goldens are not authoritative.

## 8. Testing

`cir_src/test/writer/` has the unit harness (stubs, goldens), the
integration driver (the real front end with a test back end), probes and
`tools/` (decoder, `stackcheck.py` value-stack checker, corpus sweep).
`tests/tests/cir/writer/` has the regression tests (`//script:
edg-cir-ecil-dump`, recorded on the x86-64 box).

CHECKING builds verify id introduction (spec 7): G-ids and sids at `F_END`,
L-ids at `FUNC_END`. For the first 160 G-ids (or all of them with
`ECIL_GID_STRESS`) they also move the G-id table on every new G-id, so ASan
catches stale `gids[]` pointers.

The tools in `cir_src/test/writer/tools/` include:
- `callgraph_check.py`;
- `perf_ir.sh`, `cg_prof.py` and `cg_sum.py` (callgrind Ir);
- `gen_perf_tus.py`;
- `asm_cmp.sh`.

## 9. C++ (M3)

This section covers the C++ additions of M3. Sections 1–8 describe the C
writer, which is unchanged for C: C streams are byte-identical to M2.1 apart from
the `bswap128` mapping, the `constructor`-attribute error and full-width 128-bit
constants.

### 9.1 Files

| File | Contents |
| --- | --- |
| `ecil_type.c` | Also: C++ names and linkage (`ecil_cxx_variable_facts`, `compute_func_state`), constructor/destructor variants (C1/C2, D1/D2, `STRUCTOR`), the Itanium data size (`ecil_data_size_of_type`), static invokers' queue, retractions, late-name resolution (`ecil_resolve_late_names`), `ecil_emit_dropped_decl_var`, `ecil_check_variable_use` |
| `ecil_const.c` | Also: static-initialization decisions (`prepare_variable_definition`, `begin_variable_definition`: GUARDED, template-instance and inline-variable flags), the body section of `F_GLOBALS` with one `STATIC_INIT` per dynamically initialized variable, 128-bit constants (`ecil_arg_integer_constant`) |
| `ecil_code.c` | Also: classes (constructors with `MEMINIT`, destructors with cleanups, `RETURN_SLOT`), `new`/`delete`, lambdas and static invokers, C++ statements and expressions |
| `lower_name.c/.h` | CIR-only entry points of the mangler: `cir_structor_name`, `cir_local_static_name`, `cir_entity_is_tu_local` (with `cir_tu_local_names_are_final`) |
| `scope_stk.c` | CIR-only `cir_name_may_change` (names that are not final yet), and the region hooks of section 2 |
| `cir_be.c/.h` | `back_end()`, the library diagnostic queue, `cir_be_warning`, `cir_be_error` |

Other front-end files are unchanged. Everything else is C++-gated: C streams
are byte-identical to M2.1 (checked by `mac_cmp.sh` over the C corpus, apart
from the `bswap128` builtin mapping, the `constructor` attribute error and the
128-bit constants).

### 9.2 Region lifecycle additions

* **Region keeps (CIR only), in `memory_region_should_be_kept_for_routine`
  (`mem_manage.c`).** In the cpfe-cir configuration `MAINTAIN_NEEDED_FLAGS` is 0, so the
  front end's usual rule for regions that look unneeded does not apply, and
  the writer needs three more keeps. They are all still streamed when their
  functions are finished; they are only not freed until the end of the
  compilation:
  1. a lambda call operator (the constant evaluator calls it later and needs its
     scope);
  2. a prototype instantiation (later instantiations read what the file scope
     holds about it: `find_binding_for_pack` reads the variable of a
     structured binding pack; found by AddressSanitizer on
     `edg/cmeerw/gnats-27775-run`). The writer does not stream it
     (`ecil_routine_is_filtered`);
  3. a region with `expr_node_refs` (a file-scope template argument refers to
     an expression in it: `find_local_expr_node`; `torture/pr69355`).
  To be measured: the RSS cost of keeps 2 and 3 on the C++ perf TU
  (cir-config).
* **AddressSanitizer poisoning.** `free_mem_block` poisons the storage of a freed
  block and `alloc_mem_block` unpoisons it when the block is handed out
  again, under `__SANITIZE_ADDRESS__` only (`CIR_ASAN_REGIONS`). The blocks are
  pooled, so without this a use of a freed region is silent. The C corpus, the
  C++ goldens, the probes and the C++ corpus sweep run clean.
* **The sweep and the file-scope hand-off.** The late function regions
  (including those freed in the sweep) are streamed before the file-scope
  region; the instantiations that are wanted late (static invokers of lambdas,
  see section 9.10) go into one more `F_REGION` frame after `F_GLOBALS`.

### 9.3 Ids and storage additions

* A G-id for a constructor or destructor has a partner: the complete variant
  (C1/D1) and the base variant (C2/D2) are declared together with `STRUCTOR` and
  have the same linkage and flags; the body is streamed under the base
  variant. An array of objects and a `new` expression use the complete variant.
* An L-id space is fresh for every `STATIC_INIT` body in `F_GLOBALS`
  (`ecil_check_begin_lids` in CHECKING builds).
* The gid table remembers the data size that was sent with a record body
  (`data_size`), which later records and the copy code use.

### 9.4 C++ names and linkage

* Names are the Itanium names from the front end's mangler: ordinary entities
  through `mangled_function_name` / `get_mangled_variable_name`, constructor and
  destructor variants through `cir_structor_name` (even for the closure types'
  special members that have no source name), static locals through
  `cir_local_static_name` (`_ZZ1fvE1a`, with the discriminator).
* **Late names.** `cir_name_may_change` says an entity's name is not final yet
  (an unnamed class that may get a name for linkage, an anonymous union, a
  closure of a structured binding, a lambda in a default argument whose parent
  routine is not recorded). Such an entity is sent with a nil name and
  `ecil_resolve_late_names` binds the names (`NAME_BIND`, `F_NAMES`) when the
  file scope is complete. A function whose name was sent may not change
  (CHECKING asserts it, except the multiversioned ones, which are unsupported).
  Namespace-scope closures are exempt: a closure's name is its own.
* **Linkage.** Internal linkage for everything TU-local (see below), also
  though the language says external; `linkonce_odr` with a COMDAT group for what
  may exist in several translation units (inline functions and variables,
  template functions and static data members, member functions defined in a
  class, the statics of such a function); `weak_odr` for an explicit
  instantiation definition (functions, static data members, variable
  templates); explicit specializations are external and always sent; a dropped
  definition is re-issued external with no COMDAT, GUARDED or definition flag
  (`ecil_emit_dropped_decl_var`; spec 11.2).
* **TU-local entities.** `cir_entity_is_tu_local` walks, with a heap work list and
  a hash set, an entity and what it is made of: internal linkage, unnamed
  namespace, unnamed class without a linkage name, local classes and lambdas of
  such entities, template arguments (types, template template arguments,
  addresses of non-type arguments, and members of C++20 class-type arguments),
  parameter and return types, members of such classes. Its answers are
  remembered only after the names are final (`cir_tu_local_names_are_final`,
  called from `ecil_resolve_late_names`), because a lambda whose parent routine is
  not recorded yet is first treated as unnamed. Test: the multi-TU probes
  `tu_local*` (same names in two TUs).
* The object of an anonymous union at namespace scope is an internal symbol named
  `anonymous`; a nameless static local (`__func__`, `__PRETTY_FUNCTION__`) is
  `<function>.var`; both are unique and keep their name across re-issues.

### 9.5 Records

* Layout: size, alignment and field offsets are the FE's, whatever macros the
  configuration has (so `TARG_ZERO_WIDTH_BIT_FIELD_AFFECTS_STRUCT_ALIGNMENT` and
  the like need nothing in the writer). The data size sent is the Itanium dsize
  computed by `ecil_data_size_of_type`: the size for a POD class, else the end of
  the last non-empty subobject (the vptr, a direct non-virtual base by its own
  data size, a data member by its size, or by its data size for
  `[[no_unique_address]]`). The front end's `data_size_of_type` is not used: it
  gives a short value for a member of a POD class type.
* Fields: the vptr (`TY_VPTR`, unnamed, at offset 0, only for a class without a
  primary base: 9.16), then the **direct** non-virtual bases (the
  list is followed through `next_direct`; the front end's base list also has
  indirect bases), then the data members, then the virtual bases (direct and
  indirect: `VIRTUAL_BASE` fields, 9.17). A class that cannot be written is a
  failed record: its body is not sent and its uses are
  unsupported (a use of the object of such a class, including a global's
  address in a constant, drops the function or definition:
  `ecil_check_variable_use`).
* A member of an anonymous union or struct is selected through the unnamed
  member that holds it, as a chain of `FIELD`/`EXTRACT` records
  (`anonymous_member_path`). A constructor initializer of such a member is
  unsupported.
* Empty classes: copying one reads and writes nothing (`INIT_EMPTY`); the
  value-initialization of an empty base is not sent (its byte belongs to a
  neighbour).
* **Completion order.** While the types in progress are built, the pointee of
  a pointer is only declared (`need_pointee`, `decl_only` work items). Its body
  follows when the outermost `ecil_type_id` returns (`num_deferred_records`,
  `ecil_complete_pending_records`). A by-value member's record body is
  therefore sent before its container's, even in CRTP shapes: `E<B>` has a
  `W<B>` member, `W<B>` has a `B *`, and `B` derives from `E<B>`.
* **Function types** need their return, `this` and parameter records only
  declared (`need_pointee`), never with a body. A record already on the type
  stack is never started again (`type_is_in_progress`). Without both rules, a
  record with a pointer to a function that takes or returns the record by
  value made the walker push the record's fields forever
  (`struct S { S (*clone)(); }`, `std::function<Node()>` in `Node`, and in C
  `struct S { struct S (*f)(void); }`). Goldens:
  `writer-cxx-recursive-function-types`, `writer-struct-function-pointer`.
* Object sizes in the G-id table are 64 bits (`an_ecil_gid_info.size`).

### 9.6 Constructors, destructors, lifetimes and cleanups

* A constructor body is `MEMINIT` per constructor-initializer entry, in the
  front end's order, then the body. A member or base copy with an implied source
  is a call with the source's member as second operand. Value-initialization
  zeroes first where the front end does
  (`need_zeroing_for_value_initialization`): records and arrays with
  `ZERO_BYTES` of their whole size, a base only with its data size (a type with
  a pointer to a data member uses `INIT_ZERO` / `INIT_ZERO_BASE`: 9.18).
* A destructor starts with `CLEANUP_BEGIN(all)` for each member and base with a
  non-trivial destructor, in construction order (so they run in reverse after
  the body, also on an early return).
* `CLEANUP_BEGIN(kind, g|nil, flags)` ... `CLEANUP_BODY`: `all` (every exit),
  `exit` with the object's G-id (static storage duration: run at exit), `eh`
  (exception paths only; live since S4, 9.19).
* Temporaries: `FULLEXPR_BEGIN`/`END` around an expression whose lifetime has
  temporaries to destroy; a class prvalue is materialized and its cleanup begun
  as soon as it is complete. A temporary whose lifetime is extended (bound to a
  reference of a declaration) has its cleanup begun at the end of the declaring
  statement (`add_pending_cleanup`, `flush_pending_cleanups`; arrays use
  `ARRAY_DTOR`). A conditionally extended temporary is unsupported.
* Locals: `LOCAL` at the declaration, the cleanup right after the initialization.
  This includes the NRVO variable (`LOCAL` with `RETURN_SLOT`): the consumer
  guards its cleanup with an nrvo flag that `RETURN_FROM_SLOT` sets (spec 11.6).
* Returns of a class use `RETURN_SLOT` ... `RETURN_FROM_SLOT` when it is not
  trivially copyable or when the returned expression has temporaries.
* `if constexpr` (`stmk_constexpr_if`) streams the branch the FE selected
  (`value`), as the C-generating back end does; the other branch does not
  exist. An unresolved one, or one with an init-statement, is unsupported.
  Probe: `cxx_constexpr_if`.
* A condition that declares a variable (`if (A x = ...)`), a range-for and
  `switch` with an init statement have their variable scoped over the statement;
  a `for` with a condition declaration and an increment is unsupported.
* **`[[no_unique_address]]` members.** A constructor initializer, default
  member initializer or zeroing before a constructor call writes nothing for an
  empty member (`is_optimized_empty_class`: its byte belongs to another
  member), and zeroes only the data size of a non-empty one. A constant
  initialization of such a member is unsupported. Golden:
  `writer-cxx-no-unique-address`.

  Aggregate initialization (`do_agg`, `agg_nua_member`) follows the same
  rule:
  - an entry for an empty member writes nothing (no `AGG_SEL`,
    `INIT_CONST` or zeroing; a constructor entry still calls the
    constructor);
  - a constructor or `dik_zero` entry of a non-empty member zeroes only its
    data size;
  - any other entry is unsupported.

  This covers locals, dynamically initialized globals and static locals
  (probe `cxx_nua_aggregate`, golden `writer-cxx-nua-aggregate`). The library
  also ignores writes through an omitted empty field, as a second line of
  defence.
* **Aggregate entry numbering.** The entries of an aggregate initializer are
  numbered like the record's `REC_FIELD` records, bases first
  (`ecil_gid_of(field) - 1`). The init-level cursor
  (`an_init_level.lead`, the index of the first data member),
  `ecil_member_type_gid` and `agg_nua_member` use the same numbering:
  - an entry before `lead` is a base;
  - a later entry is data member `index - lead`.

  Probe: `cxx_nua_base_aggregate`. Golden: `writer-cxx-nua-base-aggregate`.
* **Trivial delegation.** A constructor that delegates to a trivial default
  constructor (`test() = default;`, value-initialization) zeroes the data
  size of the object (`ZERO_BYTES`).
* **Static member through an object.** When a static member is selected
  through an object expression with side effects (`f->foo()` with an
  overloaded `operator->`), the object expression is evaluated and its value
  dropped; the call is then indirect.
* **Implicit assignment of an array of class objects.** The FE builds the
  element loop around a temporary index that no declaration statement
  introduces, so the writer declares it (`LOCAL`) before the statement
  `tmp = 0;` that starts the loop.
* **Range-based for.** `stmk_range_based_for` (the unlowered form) is sent
  as:
  1. `BLOCK_BEGIN`;
  2. the init-statement declarations;
  3. `LOCAL` and initialization of `__range`, `__begin` and `__end`, each
     through its own var-init item (cleanups and extended temporaries as for
     any local);
  4. `FOR_BEGIN`, `FOR_COND(__begin != __end)`, `FOR_STEP(++__begin)`,
     `FOR_BODY`;
  5. `BLOCK_BEGIN`, the loop variable (with the bindings of a structured
     binding) and its initialization, the body, `BLOCK_END`;
  6. `FOR_END`, `BLOCK_END`.

  The temporaries of the range initializer live to the end of the outer
  block. The FE's lifetimes for C++23 P2718R0 are in the IL.

  With a tuple-like structured binding, the hidden object and the binding
  references are declared in the body block, and their initializations come
  before the body (probe `cxx_range_for_tuple`, golden
  `writer-cxx-range-for-tuple`). `std::map` itself does not compile yet,
  because libstdc++'s `_Rb_tree` members use constructs that are not
  supported (section 9.12).

### 9.7 Static storage duration

* A variable with a dynamic initializer or a destructor has a `STATIC_INIT`
  body in the body section of `F_GLOBALS`, in the front end's order
  (`dynamic_inits`), with its own L-id space; the `ECIL_DECL_VAR_GUARDED` flag
  for a static local and for a variable with vague linkage; the flags
  `inline variable` and `template instance` select the ordering rules (spec
  11.7). A constant initializer with a destructor sends both.
* `ECIL_DECL_VAR_CONST` is sent only when the object is really constant: not
  for a const object with a dynamic initializer or destructor, nor for one with a
  mutable member.
* A temporary bound to a reference of static storage duration is a static
  object `_ZGR...` made when needed (`make_static_temp`), including for the
  reference of a static local; its destructor is an `exit` cleanup.
* `thread_local` with dynamic initialization at namespace or class scope is
  unsupported; a function-local one is passed through (the library handles the
  guard).
* A variable whose initializer cannot be translated is re-issued as an
  unsupported declaration. If it has the `used` attribute (or is otherwise a
  root), this is an error, not a warning (section 9.12).
* **Arrays of class objects** at namespace scope with a constructor (including
  multi-dimensional arrays and template instances) become a `STATIC_INIT` with
  `ARRAY_CTOR`, and an exit cleanup with `ARRAY_DTOR`. The FE may give the
  array as a constant aggregate of repeated constructor calls; only
  `variant.constant.non_constant` shows that it is not a constant initializer.
* **Class conditionals.** A class conditional that initializes a static builds
  its value in the static: the arms' destination is the static's `GREF`, not a
  local.
* A nested aggregate element (a `dik_nonconstant_aggregate` entry) of a
  static array of class aggregates is initialized as a nested dynamic
  aggregate.

### 9.8 `new` and `delete`

* `new T` is the allocation call (the front end's routine, or the class's
  own when the front end folded the allocation into the constructor:
  `new_routine_of`, needed in the release configuration where
  `NEW_CAN_BE_FOLDED_INTO_CTOR` is 1), the constructor call or initializer on the
  pointer, and `DELETE(operator delete, destructor, type, flags)` for `delete`
  (sized and aligned forms from the routine chosen).
* `new T[n]`: `NEW_ARRAY_SIZE(elem, cookie)` and `NEW_ARRAY_COOKIE`; the count is
  in a local. For `new T[n][K]` the front end keeps only the first bound, so the
  count of elements is `n * K`, saturated to `SIZE_MAX` when it overflows (the
  allocation function then fails). The pointer is converted to the element
  pointer for the cookie and `ARRAY_CTOR`, and to the result type (a pointer to
  an array) for the value; `delete[]` converts back. A new[] that value-initializes
  a class that needs zeroing is zeroed first (constant counts only).
* A constant count (the product of the bounds) of 2^32 elements or more is
  unsupported. Before this rule, the truncated count gave `operator new[]` a
  size that was too small. Golden: `writer-cxx-new-huge-count`.
* Not supported: an initializer of a new[] with a run-time count other than a
  list of elements (9.19), a destroying delete, a virtual destructor through
  `::delete`.

### 9.9 Value categories and evaluation order (C++)

* `++x`, `--x` are lvalues (`DUP`/`DROP` around `INC_DEC` when the lvalue is
  used); assignments store with the `glv` result when used as an lvalue;
  `eok_ref_cast`/`eok_lvalue_cast` are an address conversion; an
  `eok_lvalue_adjust` of a const object loads it.
* A reference to a function converted to a pointer is its pointer value.
* **C++17 order of assignments.** The rules apply only where the FE sets
  `eval_right_to_left` (C++17 and later). C and earlier C++ keep the
  left-to-right shape, where the order is unsequenced anyway.
  * `a = b`. The target is designated first only if:
    - it is a variable or a member of one (`designation_reads_no_memory`); or
    - neither operand has side effects (`expression_is_pure`).

    Pure means variables, constants, conversions, member selections,
    indirections, subscripts and arithmetic. A call, an assignment or an
    increment has side effects. In every other case the value goes into a
    temporary first, so `p[i] = i++` stores into `p[i]` with `i` already
    incremented.
  * `a op= b`, including pointer `+=`/`-=`. The expansion
    `<target> DUP LOAD <value>` reads the target before the value, so the
    target goes first only if both operands are pure. Otherwise the value goes
    into a temporary first (`a[i++] += i`, `b |= f(b)`).
  * **Class assignment (built-in).** The right operand of a class is bound to
    the parameter of the (trivial) assignment and read when the assignment is
    made, after the target is designated. When the order could be observed, what
    is kept in a pointer `LOCAL` is therefore the *address* of the right operand:
    the object itself (the glvalue under its load), or the temporary of the full
    expression that holds a prvalue, which keeps its normal cleanup (a class with
    a destructor, `NONTRIVIAL_ABI`, works the same way). Then come the target,
    `LREF tmp`, `LOAD`, `DEREF`, `LOAD` and `STORE` (with `DSIZE` as before).
    A call whose result is a trivially copyable class value is a fixed value and
    is kept as it is; a cv-adjusted explicit glvalue is kept by address
    (`CIF_GLV`). Any other right operand (a conditional, a comma expression, the
    result of an assignment) is diagnosed: neither its address can be kept nor
    its value fixed (a copy at that point would miscompile
    `*getp() = c ? a : b`). The suppressed-load state is a single node, not a
    stack: it is reset at the start and the end of every code stack run, and a
    class assignment nested in the right operand of another is diagnosed
    (`writer-cxx-class-assign-rhs-unsupported`; probe
    `cxx_class_assign_rhs_shapes`). `p->pt = make_pt()` works. g++ stores `*p = next(&p)` through the old `p`; clang and the writer
    use the new one, as C++17 requires (golden `writer-cxx-class-assign-order`);
    `*getp() = obj` where `getp` changes `obj` agrees with g++ and clang (golden
    and probe `writer-cxx-class-assign-address`, `cxx_class_assign_address`).
  * **Overloaded calls.** An overloaded assignment or compound assignment, and
    a reversed rewritten comparison, are calls with `eval_right_to_left`. With
    two operands, the call is emitted left to right when
    `target_may_be_evaluated_first` holds: the first operand designates a
    variable or a member of one, or both operands are pure. Otherwise the
    second operand is evaluated first:
    1. `LOCAL tmp`, `LREF tmp`;
    2. the operand, as the call would pass it: the value, or the address for
       a reference parameter, so a materialized prvalue keeps its lifetime;
    3. `STORE(INIT)`;
    4. the first operand (the object);
    5. `LREF tmp`, `LOAD`;
    6. the call.

    `designation_reads_no_memory` requires a glvalue: the value of a pointer
    variable, as in `p->operator=(f())`, is a memory read.

    These cases are unsupported:
    - a second operand that is a class passed by value and not trivially
      copyable;
    - more than two operands where any has side effects;
    - an indirect callee;
    - a local id of 2^24 or more (the temporary's id is packed above bit 8).

    Probe: `cxx_call_assign_order` (`v.at(i++) = i` with `operator=(int)` and
    `operator=(const int &)`, `v[idx()] = f()`, a reversed comparison of two
    calls; C++20). Golden: `writer-cxx-call-assign-order`.
  * **Known difference.** g++ evaluates `a[i++] += i` left to right, a GCC bug
    for compound assignments. The writer follows the standard, as clang
    does. Golden: `writer-cxx-assign-order`.
* `__builtin_is_constant_evaluated()` is false in code that runs; the vacuous
  destructor call (`x.~T()` of a scalar) evaluates its object; the discarded
  class conditional is unsupported.
* `__builtin_addressof(x)` is the address of the object (`ADDR`).
* **Structured bindings.** A binding that is not a reference variable
  (`init_kind == initk_binding`: a member of the hidden object or an element
  of an array) has no ECIL object. Each use is the expression it names,
  visited in place; a copy is converted to a prvalue when the use is a value.
  The bindings of a tuple-like binding are reference variables, declared with
  the hidden variable (they are on its `bindings` list, not on the
  declaration statement).

### 9.10 Lambdas

* A closure is an ordinary class. The capture of a class by copy is a call to
  its copy constructor with the captured variable (`[*this]`: the object the
  pointer designates) as source. The call operator is an ordinary member function.
* The conversion to a function pointer has a static invoker (the front end
  leaves the entry-point routine without a body): `ecil_queue_invoker` queues it
  and `ecil_drain_invokers` synthesizes a body that calls the call operator with a
  null object pointer, in a `F_REGION` frame after `F_GLOBALS` for the ones still
  queued. A variadic lambda's invoker is unsupported.
* Lambdas in default arguments, in initializers of variables and in templates
  get names through `cir_name_may_change` / late names; their TU-locality follows
  the parent.
* **Captures.**
  - A structured binding captured by copy is the address of the object it
    names.
  - A trivially copyable object (for example a closure) captured by copy is
    loaded and stored (`dik_bitwise_copy` with an implied source).
  - A reference captured by copy (`[r]` with `int &r`) copies the referent:
    the reference is loaded, dereferenced and the value loaded (golden
    `writer-cxx-capture-ref`).
  - Not yet supported: a capture of a variable that the enclosing closure
    captured (`source_closure_field`), and a capture of an array of arrays of
    objects.

### 9.11 Integers wider than 64 bits

128-bit constants are sent as u128/i128 operands with all their bits, from the
front end's part array (`integer_value_low_128`) or host integer, also in
`CASE_VALUE`/`CASE_RANGE` and in the operands of the count builtins.
`__builtin_bswap128` is the `bswap` builtin.

### 9.12 Unsupported constructs and diagnostics

Non-ignorable GNU attributes (constructor, destructor, alias, ifunc, weakref,
cleanup, multiversioning by `target`) are unsupported; optimization-only
attributes are ignored.

**Warnings and errors.** A dropped *function* is a `cir_warning` from the
writer (the body that uses an unsupported construct is dropped, with the reason
in the warning), except when it is a root: a function with the `constructor`,
`destructor` or `used` attribute, or a variable with `used`. Nothing refers to
such an entity, so the library's rule that erases a dropped definition nobody
references would lose it silently. Dropping a root is a `cir_error`
(`cir_be_error`), and the translation unit fails (the stream is aborted), in C
and in C++. Tests: `writer-ctor-attribute-negative.sft.c`,
`writer-cxx-ctor-attribute-negative.sft.cpp`.
**A dropped variable is not a warning in the library.** `finish` in
`cir_src/lib/cirgen/globals.cpp` reports every dropped variable definition as
an error, referenced or not (the `e.is_function || keep_going` test): a
dropped initializer may have had effects, so the definition is never erased
silently. Only an unreferenced dropped *function* is erased with the library
warning [1003] ("the unused definition of ... was dropped and erased"). The
writer's own warning for a variable ("the initializer of X uses ..., the
definition is dropped") is followed by that error (decision 16; the unused
`<numbers>` constants of libstdc++'s C++23 headers are the visible case, M6.1c).

**Diagnosed but not dropped (M6.1b), each a `cir_warning` "does not support":**
`#pragma STDC FENV_ACCESS ON` (`preproc.c`: the pragma is ignored, P-1; the row
`c99.fenv_access` is `no`); the volatile initializations that are not stored
with volatile accesses: an aggregate with more than 256 volatile elements, zero-
filled elements, a character array initialized by a string, a union, member
pointer, vector, complex or bit-precise volatile element (P-4,
`writer-cxx-volatile-agg-residue`). A constant (array initializer) or an array
of data member pointers over half of the library's budget
(`ECIL_EXPAND_BASE`, `ECIL_EXPAND_PER_BYTE`) is unsupported (L1,
`writer-c-expand-over-negative`; an array of data member pointers is charged
its whole count per constant and per type, `writer-cxx-expand-dmp-*`); so are an
array constant of more than 2^31 elements that is not all zero (and the string
form), an integer constant of a `_BitInt` type (diagnosed where the writer would send
`C_INT`, since M6.1b), a chain of more than 1024
pointer or array types (the library's bounds), a function or variable that
opens more brackets than the depth limit (below), and a class hierarchy over
half of the vtable group budget (below). A volatile pointer to a data
member is stored with a volatile access; a volatile object of a class,
complex, vector, bit-precise or member function pointer type that a plain
store initializes as a whole warns (`writer-cxx-volatile-whole-residue`).

**`__builtin_constant_p` (M6.2, C1).** A call that the front end folds is
gone before the writer sees it (a constant operand, namespace scope, a
constant-expression context). One it leaves in the IL is no longer
unsupported: it is `CONST_INT 0` of the call's type and the operand is never
evaluated (`do_call`), what gcc answers for a value that is not a constant
when it is compiled without optimization. Which calls survive: a constexpr
function or constructor (also in a lambda or a function template) that runs at
run time; a default member initializer is folded by the front end itself
(`C_INT 0`). The answer is 0 where g++ at -O2 answers 1 after inlining: a
send path (an ECIL id for the optimizer to fold, and a fold flag that clears
`always_fold_calls_to_builtin_constant_p` under `-O`) was built and removed
before the 1.4 freeze (it moved to M6.2b with C2: id 17 is reserved). Tests:
`writer-cxx-constant-p-unevaluated-run` (an operand with a side effect does
not run; compared with g++ at -O0 and -O2), `writer-cxx-constant-p-stream`.

**Object size and aligned alloca (M6.2, O1 and A1).** `__builtin_object_size`
and `__builtin_dynamic_object_size` need a kind that is a constant 0 to 3
(through parentheses and casts, and converted by them: `(_Bool)2` is 1,
`builtin_int_constant`) and a pointer as the first operand; any other call is
unsupported (`object_size_plan`, `writer-c-object-size-negative`,
`writer-c-builtin-operands-negative`). The unknown constant is made in `size_t`
and converted when the call has another integer type, as the sent form is. Type 3, and a pointer operand that has a
side effect or can trap (`expression_is_trap_free`: no call, volatile access,
`/`, `%`, or read through a pointer; a named variable or parameter, pointer
arithmetic and address computations are fine: `&q[i]`, `&p->m`, `&s.m` and the
decay of a member array `p->arr`, `s.arr`, but not a reference member or a
member of a virtual base, whose access reads the object), are the unknown constant, all ones for types 0
and 1 and 0 for types 2 and 3, and the pointer is never evaluated (gcc does
not). Otherwise the pointer, `CONST_INT kind` of `int` type
(`ECIL_OBJECT_SIZE_DYNAMIC` for the dynamic form) and
`BUILTIN(ebi_object_size, 2, size_t)`. Subobjects are not folded: type 1 asks
for the whole object. The record's `t` is what the library needs (a pointer-wide
unsigned integer for `object_size`, a pointer for `alloca_aligned` and
`alloca`), not the type of the call: an old `--gnu_version`
has the front end declare `__builtin_dynamic_object_size` or
`__builtin_alloca_with_align` implicitly, returning `int`, and the writer then
sends the needed type and converts the result with a `CAST`
(`builtin_result_type`; a call type that cannot be converted is unsupported).
Every BUILTIN record's `nargs` is the table's (`emit_builtin_record`), and a call
of a builtin with another number of operands (an implicit or K&R declaration)
is unsupported, not sent. Tests:
`writer-c-object-size-implicit-run`, `writer-c-alloca-align-implicit-run`. `__builtin_alloca_with_align` takes its alignment in
bits: up to 128 bits it is `BUILTIN alloca`; a constant power of two of bytes
above that, up to `ECIL_ALLOCA_ALIGN_MAX`, is the size, `CONST_INT` of the
bytes and `BUILTIN(ebi_alloca_aligned, 2, void *)`. Tests:
`writer-c-object-size-stream`, `writer-cxx-object-size-stream`,
`writer-alloca-align-stream`,
`writer-alloca-align-warn`.

**Suffixed libm builtins (M6.2, L1).** The `f32`, `f64`, `f128`, `f32x` and
`f64x` forms of the real libm functions (the list `libm_suffixed_bases` and
`libm_f128_bases` in `ecil_type.c`: the names that glibc 2.42 of the cir-env
image exports from libm, checked with `nm -D`; the complex ones are left out)
are a `CALL` of the function of the same name without `__builtin_`
(`sqrtf128`), declared with the facts of the unsuffixed one (const for `fabs`,
nothrow for all). The `f16` forms of `fabs` and `copysign` are IEEE bit
operations on the 16-bit pattern (`emit_half_bits`: a `CAST` bitcast to a
16-bit unsigned, an AND with 0x7FFF or 0x8000, an OR for `copysign`, a bitcast
back), so a signaling NaN keeps its pattern as the operation requires (a round
trip through float would quiet it, and -O0 and -O2 would disagree). Those of
`sqrt`, `floor`, `ceil`, `trunc`, `round`, `roundeven`, `rint`, `nearbyint`,
`fmax` and `fmin` convert each operand to float, call the float function
(`sqrtf`, declared on first use by `ecil_libm_function`, sharing the program's
own declaration of it) and convert the result back. This is exact because
float (24 bits) holds every half (11 bits) and bfloat16 (8 bits) value:
`fmax` and `fmin` return one of their operands, and `floor`, `ceil`, `trunc`,
`round`, `roundeven`, `rint` and `nearbyint` of a half x give x itself from
2^(p-1) up (1024 for half: every value is an integer there) and below that an
integer of at most |x| + 1, which a half holds (it holds every integer up to
2^p), so the conversion back is exact and does not depend on the rounding
mode. `sqrt` is correctly rounded in float, and rounding a correctly
rounded result of a wider format to a narrower one gives the correctly rounded
result when the wider has at least 2p + 2 bits (24 for half's p = 11 and 18 for
bfloat16's p = 8; it holds for every rounding mode, since the representable
values nest). A signaling NaN given to one of these is quieted by the
conversion and raises invalid once, as the operation does. `fma`, the other half functions and the `q` forms (libquadmath) stay
unsupported, named; the front end has no `f16b` libm builtin but `nans` and
`nextafter`. Tests: `writer-c-float-libm-stream`, `writer-c-float-libm-run`
(every half value against the same function in double; the bit patterns of
`fabs` and `copysign`, signaling NaNs included), `writer-cxx-float-libm`
(`<cmath>` of `std::float128_t`, `float16_t`, `bfloat16_t`),
`writer-c-float-libm-negative`.

**GNU math builtins without a new id (M6.2, X1).** `__builtin_finite`, `finitef`
and `finitel` are `BUILTIN is_fp_class` with the finite mask, as `isfinite` is.
A plain call of `signbit`, `signbitf` or `signbitl` is an ordinary call (not the
builtin: the front end does not mark it, and a definition later in the TU or in
another TU would be bypassed); glibc exports only `__signbit`, so such a call
links only where the program defines it (`imported/gnu/c/builtins-31` keeps
failing: its constant conditions leave `link_error` calls at -O0). The
`pow10`, `ifloor`, `iceil`, `irint`, `iround`, `lfloor`, `lceil`, `llfloor` and
`llceil` builtins, and their `f` and `l` forms (`libm_conv_table`), are a
`CALL` of a libm function of the operand's width (declared on first use,
`ecil_libm_function`, with the facts of the function) and a conversion of the
result to the type of the call, as gcc expands them: `exp10` for `pow10`;
`floor` or `ceil` and the conversion for `ifloor`, `iceil`, `lfloor`, `lceil`,
`llfloor` and `llceil`; `lrint` and `lround`, which return long, and a cut to
int for `irint` and `iround` (a conversion of `rint` or `round` would be poison
for a NaN or an out-of-range value at -O2). An out-of-range result is
unspecified, as in gcc. gcc itself leaves a call of
`pow10`, which glibc 2.27 and later do not export. Tests:
`writer-c-gnu-math-stream`, `writer-c-gnu-math-run` (compared with gcc at -O0
and -O2, with `__builtin_exp10` for `pow10`; NaN, infinities and values out of
the range of int and long included).

**`__builtin_assume_aligned` (M6.2, X2).** The call is its pointer operand: the
alignment and the offset only state an assumption, which dropping can never make
wrong, and an operand without a side effect (`expression_is_pure`: a constant or
a variable) is not evaluated at all. One with a side effect (a call, a volatile
read) is not translated: the function is dropped with the usual reason, since
the evaluation cannot be left out (`assume_aligned_is_droppable`). No ECIL id
and no hint reaches the optimizer. Tests: `writer-c-assume-aligned-stream`,
`writer-c-assume-aligned-run` (compared with gcc at -O0 and -O2); the corpus
tests `store_merging_19`, `pr103266` and `pr112711` run.

**Prefetch, cache, frame addresses and powi (M6.2, X3; ids 22 to 26).**
`__builtin_prefetch(p, rw, locality)` is the pointer, `CONST_INT` rw (default
0), `CONST_INT` locality (default 3) and `BUILTIN prefetch` without a result; rw
(0 or 1) and locality (0 to 3) must be constants: one that is out of range is 0
with a warning, as in gcc, and one that is not a constant drops the
function (`setup_prefetch_call`). `__builtin___clear_cache(a, b)` is the two pointers and
`BUILTIN clear_cache`. `__builtin_return_address` and `__builtin_frame_address`
need a constant level from 0 to `ECIL_FRAME_LEVEL_MAX` (255: the x86 lowering emits one load per level, SEC-I1-5),
sent as a `CONST_INT` (the operand is not pushed); the result is `void *`.
`__builtin_powi`, `powif` and `powil` are `BUILTIN powi` of the type of x with n
a signed 32-bit int. Each record's `nargs` and the checks come from the
`ECIL_BUILTINS` table (`builtin_nargs`), and the result type follows
`builtin_result_type`'s rule: the type the library needs, with a `CAST` to the
call's type where it is an integer (an old `--gnu_version` has the front end
declare a builtin implicitly with an `int` result); a value for a builtin that
has none (`prefetch`, `clear_cache`) is unsupported. Tests:
`writer-c-gnu-builtins-stream`, `writer-c-gnu-builtins-negative`,
`writer-c-gnu-builtins-implicit-negative`, `writer-c-gnu-builtins-run`
(compared with gcc at -O0 and -O2).

**Extended floating constants (M6.1c).** `arg_float_value` sends a
`_Float16` constant as `FBITS` of 2 bytes (the front end's IEEE binary16, on a
host with a `_Float16` type and without SoftFloat) and a `_Float128` constant
as `FBITS` of 16 bytes (a `__float128` host value); another host keeps the
diagnosis "a floating constant of this format". A `std::bfloat16_t` constant
is held by the front end as a binary32: the writer sends the
round-to-nearest-even bfloat16 of it (a carry into the exponent and overflow
to infinity fall out; a NaN stays quiet; -0 keeps its sign). Not rounded again
by the writer, and so differing from g++ in near-tie cases, are the front
end's own conversions (reports P-10 to P-13): bfloat16 or half folded from a
wider constant, an infinite or out-of-range constant converted to half, a
floating constant converted to `__int128`, a signaling NaN converted to
another float type. A hexadecimal `std::float32_t` or `std::bfloat16_t`
literal is diagnosed (`is_wrong_hex_literal`: the front end stores a
binary128 and reads it back as 0, P-9). A NaN constant of float, double or
long double sends the front end's own bytes (converting through the host value
would quiet a signaling NaN). Tests: `writer-c-float-bits`,
`writer-cxx-float-bits`, `writer-cxx-bfloat16-bits`,
`writer-cxx-float-special-bits`, the goldens `writer-*-float-half-quad` and
`writer-cxx-bfloat16-stream`, `cxx23-extended-floating-types-negative`.

**The budgets of the library, mirrored (M6.1c, SEC-D2).** The writer diagnoses
at half of each budget (`ECIL_EXPAND_BASE` + `ECIL_EXPAND_PER_BYTE` per stream
byte), with saturating arithmetic, and drops the function or variable:
- *Vtable groups* (`charge_vtable_group`, `set_record_facts`): a dynamic class
  charges `nodes + group` once, where nodes are its base subobjects (itself,
  each non-virtual base once per path, each virtual base once) and group the
  slots of the vtables of its non-virtual tree and of each virtual base (the
  primary base shares the class's own vtable). A ladder (each class of one level
  derives from both classes of the level below) doubles per level: with one
  virtual function per root the writer accepts level 17 and diagnoses level 18
  (message "too many base class subobjects and virtual function slots");
  `writer-cxx-vtable-ladder-*`, `writer-cxx-vtable-slots-negative`.
- *Constant leaves*: every constant has leaves (1 for a scalar; a string's
  elements to its last non-zero one; the leaves of the null constant for a
  type with pointers to data members). An array level is charged what it
  describes (the sum, over its entries inside the listed elements, of the run
  times the leaves of the value; at least the listed elements, or all of them if
  the element holds a data member pointer), so a repeated aggregate costs every
  repeat (`writer-c-expand-nested-repeat-*`); a record is the sum of its
  entries and of the null constants of its unlisted members that hold data
  member pointers. The writer keeps the entries of an array level to compute
  this exactly (entries can overlap in the gathered mode); an entry that
  continues the last one (the next elements, the same leaves) extends it, so
  an array initialized element by element is one entry (M6.1d, W2: 24 bytes
  per element before). Null constants: `ecil_null_leaves`, charged once per
  array type when it is introduced or defined (`writer-cxx-expand-dmp-*`); a
  level of size 0 is charged at least 1, as the library does (`level_charge`
  in `ecil_type.c`, M6.1d W1). The lowered form of pointers to member
  functions (every entry listed) is mirrored only for a direct method-pointer
  element.

**The nesting limit (M6.1d, SEC-1-5).** The library rejects a stream that has
more than a limit of counted levels after any record: the open pairs of
`ECIL_BRACKET_OPENERS` in `ecil_format.h` (blocks, if, loops, switch, the
conditional operators, aggregate and constant braces, cleanups, full
expressions, static initializers, member initializers, array construction,
try, and THROW_BEGIN to THROW_END, which is not a bracket but is counted like
one) plus the registered cleanups (SEC-D3-3: a cleanup that is not an exit
cleanup counts from its CLEANUP_BODY until the close of the scope region
(`ECIL_SCOPE_REGIONS`) that was innermost there; CLEANUP_END does not end it).
So N objects with destructors in one block, or N temporaries in one full
expression, count N. The default is
`ECIL_MAX_DEPTH_DEFAULT`; `--cir_max_depth=N` raises, lowers or (0) removes it
(`cir_max_depth`, the library's `max_depth` option: 0 not given, 0xFFFFFFFF none).
The writer counts exactly what the validator counts and diagnoses the construct
that would pass the limit ("constructs nested, or objects with destructors
alive at once, more than N deep (the limit of --cir_max_depth)"), dropping the function or variable as for the other
limits: depth N is sent and N + 1 is diagnosed (the budgets above diagnose at
half). How it counts:
- `an_ecil_buffer.depth` is kept per section (declaration, body, the constant
  scratch; with `region_level` and two small stacks for the registered
  cleanups and the offsets of the open CLEANUP_BEGINs, restored by the mark),
  because the library starts every frame at 0 and reads the
  declaration section before the body. `ecil_rec_begin` adds
  `ecil_bracket_delta(opcode)`, a `switch` generated from
  `ECIL_BRACKET_OPENERS` (the library's validator uses the same table, so the
  two cannot drift), before the fast and slow paths split. For a constant
  opcode the compiler folds the `switch` away, so only the records that open or
  close a bracket cost anything.  `ecil_rec_begin` and `ecil_rec0/1/2` are
  forced inline (`INLINE`) and a one-test bit set (`ecil_opcode_counts`) keeps
  a record with a variable opcode that counts nothing at a few instructions:
  once the counter grew, GCC stopped inlining `ecil_rec_begin` at its roughly
  2,000 call sites and the front end paid +3.3% on the generated 6,000
  function C unit (gate M6.1d); inlined again it is +0.07%.
- A constant is built in a scratch buffer and spliced into its section
  afterwards (`ecil_emit_constant_sources`); the scratch starts at the depth of
  the section it will go to, so the nesting of the constant (`C_AGG`, also in a
  globals frame) counts on top of the open brackets there. A constant that
  passes the limit is not sent.
- `an_ecil_mark` holds the body depth, `ecil_frame_truncate` restores it and
  `ecil_frame_reset` zeroes both sections: the function after a dropped one
  counts from 0 (`writer-depth-drop-then-keep-run`).
- Tests (`gen_depth_tests.py` writes them): for each family of constructs a run
  test with `--cir_max_depth=D` (D is the depth of its source, which proves that
  the writer and the library count the same) and a negative twin with `D - 1`
  (`writer-depth-<family>-run`, `-negative`); the pair at the library default
  (`writer-depth-default-run`, `-negative`, nesting made by macros, regenerated
  with `--default` when the constant changes). A deep source is slow in the
  front end itself (parsing nested blocks), which is not the writer's cost.

**Entries M6.1b changed.** A volatile scalar is initialized by a value and a
volatile `STORE(INIT | VOLATILE)`, not by `INIT_CONST` (a local, a static, a
member, `new volatile T(x)`, zero, an address); a constant aggregate with volatile
elements is stored element by element when it is an automatic object, a
temporary, a `new` or a member initializer, up to 256 volatile elements (static
storage keeps its static initialization). The copy of an array of class
objects in a member initializer of the implicit or defaulted copy or move
constructor is translated: each element of the destination is constructed from
the element of the source at the same index (the bases of the two arrays are kept
in locals and the source is `src + (element - dst)`; P-5). The `_ZGR` temporary
of a thread-local reference is thread-local itself. The copy of an array by a
lambda capture (`[arr]`) and by a structured binding (`is_array_copy`: the
expression is evaluated once into a local, then the same loop) is translated
too (`writer-cxx-array-copy-capture-run`).

**Unsupported in C++ (M3, as of M4 slice S1)**, each a named reason in the
warning: coroutines; `typeid` of a complex type, a `.*` that yields a function address (a g++
extension); a `for` with a condition declaration
and an increment; a conditionally lifetime-extended temporary; a non-trivial class
through `...`; a constructor initializer of an anonymous-union member; a repeated
initializer of a multi-dimensional array;
`thread_local` with dynamic initialization at namespace scope;
`new` with a non-throwing allocation function; a destroying `operator delete`;
`__attribute__((constructor))` and friends, GNU multiversioning; a function whose
symbol name is that of a constructor or destructor variant of another routine,
or of a defined function of another type (a symbol clash: `writer-cxx-symbol-clash`, and `-negative` for
the clashing definition that cannot be sent, which is a `cir_error`); under
`--cfront_2.1`, a case or goto label after a declaration of an object with a
destructor (the front end accepts a jump past it there, which would run the
cleanup of an unconstructed object);
a local aggregate with a pointer to a member function that needs a `this`
adjustment (9.18); an address constant that names a local variable;
a constant `new[]` count of 2^32 or more; a constant initialization of a
`[[no_unique_address]]` member; variable length arrays; a non-constant
alignment, or one that is not a power of two of bytes up to 2^28, in
`__builtin_alloca_with_align` (9.12; `writer-alloca-align-*`).

A structured binding declaration as a condition (P0963, C++26) is not on this
list: the front end rejects it in every mode (`decls.c`,
`ec_struct_binding_in_condition`), so the writer never sees it. `push_condition_init`
holds a defensive diagnosis for a condition variable that is a structured
binding container, unreachable until the front end implements the paper. The
support table has no row for it (features the front end does not implement
are not listed).

**Expected differences from the gcc-built reference** (documented, not bugs):
falling off the end of a non-void C++ function is `trap` + `unreachable` as clang
does (`parse/crash78a`, `rma/mri_bug03`); a variable initialized from another
that is initialized dynamically before it is dynamic, as in clang
(`cpp0x/constexpr-static4` is the exception that is split: see 9.15); in GNU mode the front end does not extend the lifetime
of `const int &r = A().i` the way default mode does (`init/ref19`).
**Kind names.** Unsupported kinds are named in diagnostics, for example
`the expression kind "GNU statement expression"`, `the statement "inline
assembly"`, `the operator "three-way comparison (<=>)"` and
`the constant "pointer-to-member constant"`.
- The names come from `src/ecil_kind_names.h`, which
  `cir_src/test/writer/tools/gen_kind_names.py` generates from `il_def.h`.
- Only enumerators that exist in every configuration are named; the others
  keep their number.
- Regenerate the header when an enumerator is added to one of the five enums.

**`constructor` and `destructor` attributes**, with or without a priority,
always produce the `cir_error`. This was checked on `init/attrib1` on the Mac,
where the FE configuration itself rejects a priority argument.
**Error status.** After an error the mangler gives every type the encoding
`1?`. The CHECKING re-mangle comparison of `ecil_resolve_late_names` is
therefore skipped once `is_at_least_one_error()`. The compilation ends with
status 2 and an `F_ABORT` stream.

**More unsupported and documented cases (M3):**
- `init_priority` (a `cir_error` for a variable);
- a temporary that a mem-initializer binds to a reference member (a `MEMINIT`
  ends its locals, spec 11.5);
- a class conditional used as an operand rather than an initializer
  (`b = (c ? f() : b)`);
- a repeated default argument in an array initialization (`B b[3]` with
  `B(const A & = A())`): the arguments would be built for each element.

A gnu_inline function in GNU C++ mode is always inline-only: the IL does not
record whether its definition is `extern`, so `inline` without `extern` is
treated like `extern inline`, where gcc would emit the function.

### 9.13 Determinism and non-recursion (M3)

The call-graph check finds 480 functions and 0 cycles (the release build 333).
`cir_entity_is_tu_local`, the anonymous-member path, the constant scan of a template
argument and the work-stack walkers all use heap stacks or bounded loops; the only
calls that scale are on a function's nesting of statements, which are on the
work stack. The `STATIC_INIT` bodies, `new` and the lambda invokers add work-item
kinds (`cik_new`, `cik_meminit`, `cik_ctor_call`, ...) to the same stack.

### 9.14 Testing (M3)

* Goldens: the C++ ones (`writer-cxx-*`) and the C ones in
  `tests/tests/cir/writer/`, all recorded on the x86-64 box. Since the M3 gate,
  cpfe-cir accepts C++ by default and `--ecil_allow_cxx` no longer exists.
* Run probes against g++: `cir_src/test/writer/probes/cxx_*.cpp` through
  `tools/cmp_cxx_box.sh` (set `CMP_FE` to try another front end build, for example the
  release one), and the multi-TU ones in `probes/multi` through `cmp_cxx_multi_box.sh`.
  Probes for each fix are named after what they check (`cxx_new_multidim`,
  `cxx_lambda_class_capture`, `cxx_class_operator_new`, `cxx_zero_init_padding`, ...).
* CHECKING aids: `ECIL_GID_STRESS` (also moves the gid table at every new id);
  `ecil_check_begin_lids` / `ecil_check_function_lids`; the late-name check; asserting
  that the name of a function that was sent has not changed; ASan region poisoning
  (section 9.2).
* Corpus sweep tooling (not part of the tree's tests): a script that runs every
  `imported/gnu/cpp` rp/lp test through `eccp` with the same options as the corpus
  run, runs the program, and buckets the result (diagnosed, library error, front-end
  diagnostic, crash, run failure); with a reference column from the checkpoint
  json.
* The debug and the release front end must be built with the same macro
  configuration to compare streams: `linux-gcc-release` differs from `linux-gcc` in
  `PRAGMA_WEAK_ALLOWED` (a `#pragma weak` is not recognized, so a weak declaration is
  external), `NEW_CAN_BE_FOLDED_INTO_CTOR` (handled, above),
  `ASSIGNMENT_TO_THIS_ALLOWED`, `TARG_ZERO_WIDTH_BIT_FIELD_AFFECTS_STRUCT_ALIGNMENT`
  and `USE_INLINE_EXPANSION`. The streams of all goldens and probes are identical
  for both configurations apart from the weak pragma, and so are the run results of the
  C++ corpus sweep.

### 9.15 ECIL 1.1 and the M3.1 changes

* **`unsupported_reason` supp key (ECIL 1.1).** Every re-issue of an
  unsupported `DECL_FUNC` or `DECL_VAR` is followed by a supp blob with key 13
  and the reason that the warning uses (at most 255 bytes, cut at a UTF-8
  boundary; bytes that are not valid UTF-8, in a source identifier, are replaced by
  `?` so that an optional string cannot make a stream invalid). The reason is
  remembered per G-id when the definition is dropped (`ecil_remember_drop_reason`)
  and is only ever attached to that G-id (both variants of a constructor or
  destructor); the frame has `HAS_SUPP`, and the preamble has the `SUPP` feature
  bit on every 1.1 stream. The diagnostics are cut at `ECIL_REASON_MAX - 1` bytes,
  not at 100 characters (golden `writer-cxx-long-reason`, `writer-cxx-supp-reason`).
* **Pending records.** `ecil_complete_pending_records` rescans only when a class
  was completed since the last scan (the hook `ecil_note_class_completed`, called by
  `complete_class_definition` after `do_class_layout`) or when a complete record
  is pending only for the order. CHECKING builds verify that nothing complete is
  pending when the scan is skipped.
* **Built-in `<=>`.** `CMP3WAY(t, lt, eq, gt, unordered|nil)` pops the converted
  operands and stores its integer result into the member of a temporary of the
  comparison category (a record with one integer member), which is read back
  as the record value. The values are read from the constants that initialize the
  category's static members (`initialize_ordering_constants`), not assumed. A
  FE-synthesized local that has an initialization and no declaration statement
  (the result variable of a defaulted `operator<=>`) is declared where it is
  initialized. Golden and probe `writer-cxx-spaceship`, `cxx_spaceship`.
* **Constant `if`.** An `if` whose condition the front end folded to an integer
  constant sends only the arm that is taken, unless the other arm contains a label
  (a `goto` or a `case` can reach it) or a statement whose structure the search
  does not know (a coroutine statement); `if constexpr` is
  unchanged. Goldens `writer-constant-if`, `writer-cxx-constant-if`; probe
  `cxx_constant_if`.
* **Partial static initialization.** A partly constant aggregate initializer of
  a variable of static storage duration (not thread_local, not vague-linkage, a
  function-local static included unless its function may exist in several
  translation units: inline functions and template instances, whose statics are
  COMDAT, get zero data and the full guarded initialization, as clang does) is
  `VAR_INIT` with the constant elements (zero for the dynamic ones) plus a
  `STATIC_INIT` with the `PARTIAL` flag that stores only the dynamic elements,
  without zero-fill (`cpp0x/constexpr-static4`; golden and probe
  `writer-cxx-partial-static-init`).
  - **Skipping is a property of the level** (`an_init_level.skip_constants`): the
    variable's own aggregate and the nested aggregates of its constant that have a
    dynamic part skip the constant elements; every other aggregate that the same
    `STATIC_INIT` builds (the aggregate of a dynamic element, a temporary in a
    call argument, a `new`, a closure) is initialized completely and keeps its
    `ZERO_FILL` flag. One predicate (`entry_has_dynamic_part`: a dynamic element, a
    repeat of one, an aggregate with a dynamic part, merged sources with one)
    decides what is skipped; a repeat of an aggregate with a dynamic part cannot be
    built element by element and is diagnosed. Goldens `writer-cxx-partial-static-
    levels`, `-repeat`; probe `cxx_partial_static_levels`.
* **Nested lambdas.** A capture of a variable that the enclosing closure captured
  is read from the member of the enclosing closure through the enclosing lambda's
  `this` (`captured_source_field_of`; golden and probe `nested-capture`).
* **Inheriting constructors.** The inherited constructor is called with the
  original arguments: the front end's copy of a by-value parameter of a class that
  is not trivially copyable is replaced by the parameter itself
  (`forwarded_parameter`; g++ and clang agree; probe `cxx_nontrivial_abi_forwarding`).
* **Linkage of members of nested unnamed classes.** A member function of an
  unnamed class declared inside a class has the Itanium name with `Ut_` and the
  linkage of the enclosing class (vague for an inline one), so do its local statics;
  an unnamed class at namespace scope or in a function stays internal. The
  names of such members are final once the enclosing class is complete
  (`cir_name_may_change`). A function instance whose template arguments or type
  hold a lambda in a default argument that has no parent yet is named late
  (`cir_routine_name_may_change`).
* **`--old_for_init`.** The whole init of a for (declaration, initialization,
  cleanup) is sent before `FOR_BEGIN`, in the enclosing scope region, when the
  loop's IL has no for-init scope (`for_init_scope == NULL`), so the cleanup ends with
  the enclosing block (unbraced bodies of `case` and `if` are scope regions of their
  own).
* **Data size.** A zero-width bit-field ends the data size at its offset
  (`struct S { char c; int : 0; }` has dsize 4); a `[[no_unique_address]]` member
  declared through an alias counts as its data size.
* **Hardening (M3.1).**
  - The walk that decides whether an entity is local to the translation unit
    queues each class once per walk (a type of nested template arguments that share
    parts is a tree of exponential size: `gnats-26324`).
  - A `#pragma redefine_extname` is applied at the end of the translation unit: the
    DECL_FUNC of a function that was sent before is re-issued with the asm name
    (`ecil_resolve_late_names`; `pragma-re-2`).
  - A function that is declared constexpr and found not to be one keeps its region
    (the constant evaluator reads its scope; `constexpr-fno-elide-ctors1`).
  - An automatic variable is never a G-id (`ecil_variable_id`, C too).
  - The symbol clash of a definition (no G-id for it) is an error only for an
    external definition that no other translation unit can supply.
  - Under `--cfront_2.1` the scope regions are followed in the record writer
    (`ecil_track_regions`) and a case or goto label with a cleanup open is
    diagnosed. The check is deliberately coarse: it diagnoses any label that
    follows the declaration of an object with a destructor in an open scope
    region, whether or not a jump bypasses it (the front end accepts such jumps
    there and the cleanup would run for an unconstructed object).
    `FUNC_BEGIN` resets the region stack; `STATIC_INIT_BEGIN` pushes a region
    (a static local's initialization is inside the body;
    `writer-cxx-cfront-static-init-regions`).

### 9.16 M4 slice S1: polymorphism without virtual bases

ECIL 1.2, spec section 12. Map: `research/il_to_ecil_map_m4.md`. All of it is in
`ecil_type.c` (class facts, vtables), `ecil_code.c` (bodies) and `ecil_const.c`
(constants).

* **Predicates.** `ecil_class_is_dynamic` (`any_virtual_functions_including_in_base_classes
  || any_virtual_base_classes`; not `needs_virtual_function_table`, which ignores
  inherited functions) and `ecil_class_has_own_vptr` (dynamic and no
  `primary_base_class`). CHECKING asserts that the class is dynamic iff its record
  has a `TY_VPTR` field, a `VIRTUAL_BASE` field or a `BASE` of a dynamic class
  (`ECIL_GF_DYNAMIC`). A dynamic class is never ABI-opaque; a `LOAD`, a bitwise
  copy or a conversion of a value of one is diagnosed (copies are constructor
  calls).
* **Layout facts** (`CLASS_MANGLE`, `CLASS_INFO`, `CLASS_BASES`) follow the record
  body of a dynamic class at once (`send_layout_facts`); a plain class gets them at
  its first need (`ecil_class_layout_facts`, bases first on an explicit stack).
  `CLASS_INFO` sends the FE's `size_without_virtual_base_classes` (CHECKING:
  `data_size <= nvsize <= size`). `CLASS_MANGLE` is `mangled_typeinfo_string` and
  is re-issued in `ecil_resolve_late_names` when a typedef name for linkage
  changed it.
* **Vtable facts** come at the first need (`ecil_class_vtable_facts`, dynamic
  bases first): a `DECL_FUNC` for every virtual function (a destructor as D1, plus
  D0 with its own `DECL_FUNC` and `STRUCTOR_DELETING` naming the class's
  `assoc_operator_delete_routine`; the flags are `is_default_operator_delete`'s,
  CHECKING compares them with the parameter count), `CLASS_VFUNCS` (declaration
  order, implicit functions last in slot order, `consteval` excluded, `sig` from
  `virtual_signature_id`: name, parameter types, `this` cv, no ref-qualifiers) and
  `CLASS_OVERRIDES` (each base entry's own list). D0 is re-issued with D1, never
  retracted. The needs: `VPTR_INIT`, a virtual call, a virtual `delete`, a
  `C_AGG_BEGIN` of a dynamic class, the end of the translation unit for a vtable.
* **Bodies.** `VPTR_INIT`: in a constructor after the base `MEMINIT`s and their eh
  cleanups (before the first field `MEMINIT`, or at the end of the groups), not in
  a delegating constructor; in a destructor after the cleanup prologue
  (`vptr_init_pending`). `CALL VIRTUAL`: `setup_virtual_call` devirtualizes as
  clang does (complete object, final class, final function) to the final overrider
  found from the base entry's override list; a covariant overrider keeps the
  dispatch; CHECKING compares with `final_overrider`. `DELETE VIRTUAL` for a
  non-array delete through the class's own operator delete; `delete[]` calls the
  static type's destructor. A conversion to an indirect non-virtual base is a chain
  of `BASE_CAST` (`emit_base_chain`), a downcast a chain of `DERIVED_CAST`.
  Zero-initialization of a base subobject is `INIT_ZERO_BASE`.
* **Constants.** The FE's constants list no vptr, so entry indexes are shifted past
  the `TY_VPTR` field (`an_init_level.vptr_shift`); `C_AGG_BEGIN` of a dynamic
  class sends its vtable facts and marks its vtable used (not as a base subobject);
  `C_ZERO` of one is diagnosed.
* **Emission** (`ecil_emit_class_abi_data`): at the end of the translation unit
  (at the end of the function's region for a local class) each dynamic class gets
  its vtable and class typeinfo `DECL_ABI_DATA` by clang's rules (`vtable_key_of`,
  `plan_class_abi`): the key function (first non-pure, non-inline,
  non-compiler-generated virtual function not defined in the class) defined here:
  external and defined; elsewhere: an external declaration, if used; none: a
  `linkonce_odr` COMDAT vtable if used; explicit instantiation: `weak_odr`;
  `extern template`: a declaration; TU-local: internal; the typeinfo has the
  linkage the vtable would have, with `TU_LOCAL` when the class is, its bases' typeinfo
  introduced first, and is re-issued at the end if an earlier one changed
  (`reissue_class_typeinfos`). "Used" is logged and taken back with a dropped body
  (`ecil_vtable_use_mark`, `_rollback`, `_commit`). A linkonce vtable that would
  refer to a dropped function becomes an external declaration.
* **Diagnosed (S1):** a destroying operator delete, `::delete` of an object with
  a virtual destructor (`nds->global_new_or_delete`).
* **Covariant returns.** The vtable facts of a class also send, for each override
  with a covariant return class, that class's layout facts, and its vtable facts when
  the path from it to the overridden return class goes through a virtual base
  (`send_covariant_return_facts`; golden `writer-cxx-virtual-covariant-facts`).
* **Review fixes (S1).** The signature table keeps no function of a local class
  after its region (`ecil_forget_local_signatures`; golden
  `writer-cxx-virtual-sig-local`). The definition of a virtual function sends
  the facts of its class, so that the library emits the thunks to it
  (`writer-cxx-virtual-thunk-facts`). A local class whose vtable is first used
  after its region ended (a constructor instantiated later) gets its vtable
  decided at that use (`ecil_note_vtable_used`, `writer-cxx-virtual-local-late`).
  With `rtti = 0` no class typeinfo is issued for a vtable. A declared-only
  vtable (key function elsewhere) has its typeinfo declared too. A local class
  with internal linkage is `TU_LOCAL` (g++'s `*`). CHECKING: every virtual
  function of a vtable defined here is defined, external, dropped, pure or
  deleted.
* **Tests.** Goldens `writer-cxx-virtual-*` (basic, hierarchy, key, names, devirt,
  constants, sig, sig20, delete, zero-base, template, vbase-negative,
  destroying-delete), `writer-cxx-class-assign-constant`,
  `writer-cxx-agg-closure-init`, `writer-cxx-static-local-late-name`; run probes
  `probes/m4/s1_*.cpp` (against g++); `stream_sweep.py --reasons` counts the
  reasons of the dropped functions of a corpus.

### 9.17 M4 slice S2: virtual bases

ECIL 1.2, spec 12.2 (`VIRTUAL_BASE`), 12.3 (`STRUCTOR has_vbases`), 12.4
(`VBASE_CAST`, `VTT_ADDR`). Map: `research/il_to_ecil_map_m4.md` (sections 2.3,
3.4, 4.3, 4.4).

* **Record.** The `VIRTUAL_BASE` fields follow the data members, one for each
  virtual base, direct or indirect, at its complete-object offset, in the order the
  front end constructs them: **its postorder base list** (`base_classes`, the
  `next` chain), not its `preorder_base_classes` (which lists `V2` before `V1`
  for `N : virtual V1, virtual V2` with `V2 : virtual V1`). That is also the order of
  the `MEMINIT(vbase)` groups, whose `idx` must increase. A virtual base with no
  storage of its own has `EMPTY_FOR_ABI` (flag 67): an empty class, or the primary
  virtual base of the class or of one of its bases, direct or indirect
  (`vbase_is_primary_of_a_base`, clang's hasOwnStorage; CHECKING: its offset is
  that base's; golden `writer-cxx-vbase-primary`). The data size is the largest end of any field: a base, direct
  or virtual, ends at its offset plus its nvsize (`base_layout_size`: the
  `CLASS_INFO` nvsize, else the data size). Checked against clang's
  `-fdump-record-layouts` (size, dsize, align, nvsize) for the 15 classes of
  `writer-cxx-vbase-layout`.
* **Structors.** `STRUCTOR` has `has_vbases` for a class with `VIRTUAL_BASE` fields
  (`ECIL_GF_STRUCTOR_VBASES` on both G-ids; the record body is sent first). A
  constructor is walked twice by `emit_function_walk` (C1 with the `MEMINIT(vbase)`
  groups and their eh cleanups, then C2 without them; the second walk starts with
  fresh L-ids, and CHECKING asserts that it introduces no G-id: a static
  temporary is found by owner and sequence number, a lambda is streamed
  once with its region, a static local keeps one `DECL_VAR`, with its
  `STATIC_INIT` in both bodies). A destructor's front-end body is D2 (no virtual
  base entries in its prologue); D1 is synthesized (`emit_synthesized_d1`): a
  `CLEANUP_BEGIN(all)` per virtual base with a destructor, begun in C1's order
  (the destruction list from its end), each calling D2 on `VBASE_CAST COMPLETE`,
  then `CALL` of D2 with `VTT_ADDR(self)`; no `VPTR_INIT`.
* **Casts.** `VBASE_CAST` (`emit_base_chain`): `NONNULL` as for a `BASE_CAST`,
  `COMPLETE` for the construction and destruction of the virtual bases and for a
  cast of `this` in C1; a base reached through a virtual one starts with `VBASE_CAST`
  and continues with `BASE_CAST`s; a `static_cast` from a virtual base is ill-formed.
  The facts of the class come before it.
* **VTT.** The `CALL` of a base variant of a `has_vbases` pair has `VTT` and a
  `VTT_ADDR` after argument 0: `base idx` or `vbase idx` for the bases of the
  class being constructed or destroyed, `self` for a delegation in C2 and for D1's
  call of D2 (`emit_vtt_addr` marks the vtable used). A delegating constructor
  calls the target's C1 from C1 and C2 from C2. `DECL_ABI_DATA(vtt)` follows the
  vtable with its linkage and flags, and the typeinfo of every dynamic base,
  indirect ones included, is declared for the construction vtables
  (`emit_class_abi_data`).
* **Copies.** A bitwise-copy entry of a virtual base in an implicit copy
  constructor, and the assignment of a virtual base subobject in an implicit
  `operator=`, go through the same casts (`emit_this_subobject`).
* **Tests.** Goldens `writer-cxx-vbase-{diamond,structors,casts,layout,iostream,
  clone-impl,order}`; run probes `probes/m4/s2_*.cpp` against g++ (the real
  `<iostream>` program included); stress: 200 virtual bases and a chain of 150
  virtual bases validate under `ulimit -s 256`. `writer-cxx-vbase-static-local`
  waits for the library's relaxed `STATIC_INIT` rule (the validator rejects two
  `STATIC_INIT`s of one variable).


### 9.18 M4 slice S3: RTTI and member pointers

ECIL 1.2, spec 12.2 (`TY_DATA_MEMBER`, `TY_METHOD`), 12.3 (`TYPEINFO_DEF`,
non-class `DECL_ABI_DATA`), 12.4 (`TYPEID`, `DYNAMIC_CAST`, `PM_*`,
`CONST_DATA_MEMBER`, `CONST_METHOD`, the `C_` forms), 12.7 (the null
data-member pointer), 12.8 (typeinfo linkage). Map: `research/il_to_ecil_map_m4.md`
(sections 6, 7).

* **Types.** A pointer to member is `TY_DATA_MEMBER(member type, class)` or
  `TY_METHOD(function type, class)`, introduced by `finish_member_pointer`
  after both children (the class only declared, as a pointee); the function type
  of a method has the object pointer first (it is the front end's non-static
  member function type). They are interned by (kind, member, class); a data-member
  pointer has `ECIL_GF_HAS_DMP`, inherited by arrays and records that contain it,
  which is what makes a type "not zero-initializable". They are no longer
  opaque.
* **Zero-initialization (12.7).** `ZERO_BYTES` is used only for a type without a
  data-member pointer. `emit_zero_object` (value-initialization, `new T()`,
  `T t{}`) uses `INIT_ZERO` on the typed glvalue; `emit_zero_pointee` and a base
  use `INIT_ZERO_BASE`; the data-size zeroing of a `[[no_unique_address]]` member
  or of a delegation to a trivial constructor is `emit_zero_data_size`
  (`INIT_ZERO_BASE`, or `ZERO_BYTES` of the data size without a data-member
  pointer); `new T[k]()` of a constant count uses `INIT_ZERO` on the array
  (`ecil_array_of`). A partial aggregate constant (`H h{}`, the unlisted parts of a
  definition) is left to the library, which expands the null constants, so the
  `ecil_note_zero_init_of_dmp` diagnostics are gone.
* **Constants** (`ecil_emit_ptr_to_member_constant`). `ck_ptr_to_member`: a data
  member's offset is the field's own offset (plus those of the anonymous unions that
  contain it) plus the offset of the base the pointer was converted through
  (`casting_base_class`, negative for a conversion to a base: not expressible);
  null is nil; a bit-field or a virtual base path is diagnosed. A function: `g`
  of the routine, `adj` the non-negative base offset, `VIRTUAL` (with the class's
  vtable facts) for a virtual function. A global (`VAR_INIT`, `C_AGG`) uses
  `C_DATA_MEMBER` / `C_METHOD`; a body uses `CONST_DATA_MEMBER` /
  `CONST_METHOD`, and a local initialized by a method-pointer constant is a
  `CONST_METHOD` and a `STORE` (a `C_METHOD` with a non-zero `adj` is only valid in a
  `VAR_INIT`: an aggregate in a body that contains one is diagnosed:
  `writer-cxx-memptr-negative`).
* **Operations.** `.*` / `->*` on data are `PM_FIELD` (object address first: a
  value is materialized; a glvalue, with `LOAD` if the node is a value); a call
  is `PM_CALL(t_call, nargs, flags)` with the object, the method pointer, then the
  arguments (`do_pm_call`, C++17 order: the object is evaluated first though the
  node lists the pointer first; `nargs` counts the object, `NOTHROW` from
  `is_nothrow_type`); `eok_pm_base_class_cast` / `eok_pm_derived_class_cast` are one
  `PM_CAST` step to a direct base (`to_base` 1, `to_derived` 0, the offset of the
  direct base entry; virtual: diagnosed); `==`, `!=` and the conversion to bool
  are the ordinary `CMP` / `TO_BOOL`.
* **Typeinfo** (`ecil_typeinfo_id`). A class's typeinfo is `issue_class_typeinfo`
  (its bases' first, its layout and vtable facts, linkage from `plan_class_abi`); the
  typeinfo of a class that is incomplete when first needed is a plain internal
  `__class_type_info` (`ECIL_GF_TI_INCOMPLETE` on its record, never re-planned,
  sticky as in clang). A type that is not a class gets a `DECL_ABI_DATA` named by
  `mangled_typeinfo_name` of the type with references and top-level cv removed
  (unique by name through the word table), then a `TYPEINFO_DEF`, after the
  typeinfo of its pointee and of the class of a member pointer (an explicit
  work stack, not recursion: `typeinfo_stack`). Kinds: fundamental, pointer, member
  pointer, function (a noexcept pointee has its specification stripped and the
  `NOEXCEPT` mask), array, enum. Masks: `CONST`, `VOLATILE`, `RESTRICT` of the
  pointee, `INCOMPLETE` where the pointee chain contains an incomplete class
  (clang's `ContainsIncompleteClassType`), `INCOMPLETE_CLASS` for a member pointer
  of an incomplete class. Linkage: a fundamental type and a pointer to a
  cv-unqualified or const one are external declarations (not defined here);
  an incomplete chain, a TU-local type (`cir_entity_is_tu_local`, which now looks
  through pointers, member pointers, arrays and functions to the tag types) and a
  chain with a function-local class of internal statics are internal (the
  last two with `TU_LOCAL`); the rest `linkonce_odr` in a COMDAT group.
  `float _Complex` and other non-standard types are diagnosed.
* **`TYPEID` and `DYNAMIC_CAST`.** `enk_typeid`: static form with the typeinfo of the
  type operand (nothing popped); a dynamic one has a nil typeinfo and pops the
  glvalue of the polymorphic operand (a value is materialized), `NULL_CHECK` iff
  the operand is `eok_indirect`. `&typeid(T)` in a constant (`abk_typeid`) is
  `C_ADDR` of the typeinfo, in a body `TYPEID` and `ADDR`. `eok_dynamic_cast`: the
  operand pointer, `DYNAMIC_CAST(src typeinfo, dst typeinfo | nil, result type,
  0)`; `eok_ref_dynamic_cast`: `ADDR`, `DYNAMIC_CAST ... REF`, `DEREF` (the node's
  type is `T`). The layout facts (and vtable facts for a dynamic class) of both
  classes come first.
* **Run-time-count `new[]` and `if consteval`.** `new T[n]()` and `new T[n]{}` with
  a run-time count zero every element in a loop (`emit_zero_new_array_loop`:
  `INIT_ZERO` in an `ARRAY_CTOR` loop for a record element, a `WHILE` over a
  counter and a local pointer otherwise, because `cir.array.ctor` takes only
  records), also the zeroing that precedes the constructor loop of a class
  whose implicit constructor value-initializes (`writer-cxx-new-array-zero`);
  `new S[n]{S{...}}` stays unsupported (it needs `bad_array_new_length`). `if
  consteval` and `if !consteval` write only the arm that runs at run time
  (`writer-cxx-if-consteval`; libstdc++'s C++23 `std::__is_constant_evaluated`
  and `type_info::operator==`).
* **Checks.** `check_vtable_members_available` (CHECKING) covers, besides the
  class's own virtual functions, the final overrider of each virtual function of
  each base (the `overriding_virtual_functions` of the base entry). The front end's
  `virtual_functions_marked_as_required` is **not** an invariant of a used vtable
  (a class whose vtable a derived constructor uses can lack it), so it is not
  asserted. `push_covariant_return_class` (the covariant-return facts of 9.16) goes
  on the class stack, not the C stack.
* **Tests.** Goldens `writer-cxx-memptr-{types,constants,ops,negative}`,
  `writer-cxx-dmp-zero-init` (re-recorded: supported now), `writer-cxx-typeid`,
  `writer-cxx-typeinfo-{kinds,incomplete,tu-local}`, `writer-cxx-dynamic-cast`,
  `writer-cxx-virtual-declared-base-typeinfo`; probes `probes/m4/{m1_memptr,
  m2_valinit,m3_pm_casts,t1_typeinfo,t2_incomplete,n2_typeinfo_names}.cpp`.


### 9.19 M4 slice S4: exceptions

ECIL 1.2, spec 12.4 (`FUNC_EH_SPEC`), 12.5 (`TRY_BEGIN`, `CATCH_BEGIN`,
`CATCH_PARAM`, `TRY_END`, `THROW_BEGIN`, `THROW_END`, `RETHROW`), 12.6
(`HDR_LANG exceptions`, `NOTHROW`, `DEACTIVATABLE`, `CLEANUP_END`). Map: sections
5.1 to 5.8.

* **Header and flags.** `HDR_LANG exceptions` is set for C++ with the front end's
  `exceptions_enabled` (`ecil_has_exceptions`; `--no_exceptions` turns it off, and
  nothing in the environment changes it): every function and call may
  throw unless marked, and the `eh` and `all` cleanups M3 sent are live. `DECL_FUNC
  NOTHROW` comes from `is_non_throwing_routine` and the library table, in C and
  with `--no_exceptions` too (M5.1 W1; clangir marks no other declaration nounwind,
  probed at the pin for C and for C++ with and without exceptions): without
  exceptions the front end's answer (`is_non_throwing_routine`, through `is_nothrow_type`) is
  "everything", so the stream has
  the library table, the nothrow attribute, a written noexcept or throw() of the prototype
  (`routine_has_nothrow_spec`, C++; a destructor declaration has none: unmarked,
  the safe direction) and the definitions; it is kept by every
  re-issue (`emit_func_decl_if_changed`); a `CALL_INDIRECT` and a `PM_CALL` have it
  from `is_nothrow_type` of the call's function type; a direct call needs none.
* **`FUNC_EH_SPEC`** (`emit_func_eh_spec`), after the PARAMs of every definition
  (functions, synthesized D1, lambda invokers): `noexcept` for a noexcept
  specification that is true (the implicit destructor and deallocation function
  included) and for `throw()` in C++17; `dynamic` with the typeinfo of each
  listed type otherwise; nothing for `noexcept(false)`, an attribute's nothrow
  and a trivial member (those are `NOTHROW` only).
* **`throw`** (`do_throw`): `RETHROW` for `throw;` and the front end's implicit
  rethrow; else `THROW_BEGIN(t)`, the initialization with the destination on the
  stack (`cik_init` with `DEST_ON_STACK`: a store, a constructor call with the
  glvalue as `this`, `INIT_CONST`), `THROW_END(typeinfo, D1)`. It is not a region:
  the operand's temporaries are cleanups of the enclosing `FULLEXPR`. A throw in a
  conditional region (a `TERN` arm, the right operand of `&&`/`||`) needs a
  `FULLEXPR` around the region: the outermost conditional operation of a full
  expression that has none open wraps itself (`conditional_needs_fullexpr`) when
  its conditional operands may contain a throw or a new with a free cleanup
  (`expr_may_contain_throw`, a heap walk that treats forms it does not know as
  throwing); `fullexpr_depth` and `cond_depth` track both.
* **`try`/`catch`** (`do_try_block`): `TRY_BEGIN(0)`, the body, then each handler as
  `CATCH_BEGIN(typeinfo | nil)`, `LOCAL` and `CATCH_PARAM(l, kind, g_copy)` for its
  parameter (an unnamed one too), the `all` cleanup of a destructible parameter,
  the handler block; `TRY_END`. The kind comes from the parameter's type
  (`catch_param_kind`: 7 reference to a record pointer, 6 reference to another
  pointer, 0 other references, 1 pointer, 2 scalar including member pointers, 4
  trivial copy, 5 copy constructor with the C1 id). A copy with default arguments
  or temporaries is diagnosed. The function-try-block of a constructor or
  destructor is `TRY_BEGIN(FUNCTION_TRY)` right after the header (before the
  initializers, `VPTR_INIT` and the destruction prologue, `function_try_open`);
  its handler ends with the front end's implicit rethrow. A plain function's is
  an ordinary `TRY`. The label search for constant `if`s looks into try blocks.
* **The free of a new** (`do_new_delete`, spec encoding 10): with an initialization
  that may throw (`new_has_throwing_initializer`) and an operator delete the front
  end recorded, the size is kept in a local before the allocation, each
  placement operand in a local, the result in a pointer local, then
  `CLEANUP_BEGIN(eh, DEACTIVATABLE)` calls the delete function (sized when it has
  a size parameter, with the placement operands), and `CLEANUP_END` follows the
  initialization (phase 5 of the item). The delete function must have one
  parameter for the pointer, optionally one for the size and one for each
  operand of the allocation function. Nothing for the global placement new.
  A placement operand of a class type is kept in its local (the value of the
  class, stored once and loaded for the allocation function and again for the
  delete) when the class is trivially copyable with a trivial destructor (M6.2,
  N1: Boost.Container's `boost_container_new_t` tag, `aligned-new2`'s `B`);
  another class (a copy constructor or a destructor that the program sees)
  and an array are unsupported, with a reason that says which
  (`writer-cxx-placement-new-class-negative`); the run test is
  `writer-cxx-placement-new-class-run` (the delete runs once with the tag).
* **Partial destruction.** `ARRAY_PARTIAL_DTOR` follows the `ARRAY_CTOR_BEGIN` of a
  loop of default constructions with elements that have a destructor (local arrays
  and `new T[n]`). An aggregate with members or elements that have destructors
  keeps its address in a local (`an_init_level.addr_lid`) and begins
  `CLEANUP_BEGIN(eh, DEACTIVATABLE)` after each entry's initialization (a
  constructor, a constant, an empty list; an array member through an `ARRAY_DTOR`
  loop), ending them before `AGG_INIT_END` (`agg_note_initialized`,
  `agg_emit_partial_cleanup`).
* **Also.** A `ck_void` constant pushes nothing; the typeinfo objects of
  exceptions exist with RTTI off (`ecil_typeinfo_id` has no RTTI check: `typeid`
  and `dynamic_cast` check it); the new-array zero loop and the if-consteval
  statement are in 9.18.
* **Throwing destructors.** A destructor that may throw (`noexcept(false)`) run as a
  normal-path cleanup is fine for locals, temporaries and enclosing scopes: the library
  (the pin) makes calls inside a cleanup region invokes into the enclosing scopes, so the
  cleanups that remain run (log-for-log with g++ in `cxx-s4-eh-cleanup-throw`). Only the
  destructor of an array element that may throw is diagnosed (`emit_cleanup`): the pin
  skips the elements before the one that threw, while clang and g++ destroy them
  ("watch upstream").
* **S5 additions.** `new (std::nothrow) T`: the result is kept in a local and the
  construction is in the arm of a `TERN` on it, with a null arm (`NEW_NOTHROW`,
  `new_null_test_begin`; a free cleanup there gets a `FULLEXPR` of its own).
  `new T[n]{...}` with a run-time `n` (`NEW_LIST`, `new_list_rest`): a check
  `n < k` calls `__cxa_throw_bad_array_new_length` (a runtime function declared on
  first use, `ecil_throw_bad_array_new_length_function`), the first `k` elements are
  initialized through a pointer to the array of `k` (their destruction is a
  `DEACTIVATABLE` cleanup while the others are built), the other `n - k` are a
  loop of the default constructor (with `ARRAY_PARTIAL_DTOR`) or of `INIT_ZERO`.
  A catch, throw or `FUNC_EH_SPEC` in a dropped function leaves its typeinfo
  declared (an incomplete class's is a plain internal one, no facts).
* **Session-3 corrections.**
  * A class that was first met as a pointee and completed later (a template
    instantiation) gets its size and alignment in the G-id table when its
    `TY_RECORD_BODY` is sent, so the size of a `new` of it is right (opt/cleanup1).
  * `CLASS_VFUNCS`: the sig of a virtual function includes the cv-qualification of
    `this` (`rtsp->qualifiers`), so `foo()` and `foo() const` differ (Test38);
    `ECIL_VFUNC_REF_RESULT` (0x08) is set for a function that returns a reference.
  * `E1[E2]` with the integer first (`2[p]`) keeps the integer in a temporary and
    evaluates the pointer after it (C++17 order, `SUBSCRIPT_INT_FIRST`).
  * `new T[n]` with a run-time count, not a nothrow allocation, from C++11 on:
    `NEW_ARRAY_SIZE_THROW` (a negative or overflowing count throws
    `std::bad_array_new_length`); for one-byte elements a negative signed count is
    tested before the conversion to `size_t`, since it does not overflow the size.
  * The free-on-throw of a new expression calls a placement `operator delete(void *,
    void *)` that the program declares; the one from a system header (nothing to
    free) has no cleanup. A destroying operator delete recorded by the front end
    for a new expression is unsupported (a reason, not a wrong call).
  * The LOCAL alignment of a variable of a cv-qualified alignment typedef is that of
    the typedef (`ecil_variable_alignment` walks the typeref chain).
  * In C++17 the front end lists the base entry of `{ .x = 1, .y = 2 }` after the
    members; it is sent as the entry of the base (`stream_next`).
  * A `const int &k = P{T(5), 6}.k` in GNU mode with `--gnu_version=150200` binds to a
    copy and ends the temporary at the end of the declaration: that is the front
    end's IL (g++ 15 and the plain mode extend it), not a writer decision.
* **S5 corpus fixes.**
  * A class conditional whose value is discarded (`(c ? D() : throw 0);`) is a void
    `TERN`: the temporary that holds its value (`is_discarded_conditional_temp`) is
    skipped and each arm is a discarded temporary with its own cleanup, or, when the
    front end builds the arms in the temporary of the conditional (a master entry
    without a variable), the arms build in that temporary (`note_master_dest`).
    `value_is_pushed` is false for such a conditional (eh/cond1).
  * `::delete p` of a polymorphic object (and a delete whose operator delete is not the
    class's) is `DELETE VIRTUAL|GLOBAL` (0x10): the library calls D1 through the vtable
    and then the operator delete the front end chose, even if the destructor throws
    (eh/delete1's `virt_glob`; its `ary` case fails in the library).
  * A reference bound to a temporary array (`auto &&r = Arr{B()};`) is bound to the
    temporary: the array-to-pointer decay and `lvalue_adjust` of an array temporary use
    its storage (`is_array_temp_init`, `CIF_GLV`), and an `lvalue_adjust` between two
    aggregate types is a bitcast of the address.
* **Pointer-to-member builtins.** `__builtin_is_corresponding_member` and
  `__builtin_is_pointer_interconvertible_with_class` (and the MS forms with type
  operands) that the front end could not fold are translated by `do_pm_builtin` as its
  own lowering does: each pointer to a data member is read as a pointer-sized
  integer (`MATERIALIZE_TEMP`, `ADDR`, `CAST bitcast`, `DEREF`, `LOAD`; the null value
  is all ones), and the result is `a == b && a < limit` (`common_initial_sequence_limit`)
  or `a == 0`. A pointer to a member function, or a class that is not standard-layout
  (a union is exempt for interconvertible), gives false after the operands are
  evaluated. A member that cannot be told from the first one by its offset
  (`[[no_unique_address]]` empty members) gives true, as in the front end's lowering.
  `__builtin_launder` is the identity.
* **Known differences from g++ that clang shares (eh/array2, eh/return1).** When the
  destructor of a temporary of the default argument of an array element's constructor
  throws (`array2`), g++ destroys the element that was just built; classic clang (21.1.8
  aborts on the test) and the library do not. Likewise the object returned by value is not
  destroyed when a destructor that runs after its construction throws (CWG 2176,
  `return1`): g++ destroys it, clang and the library do not. The writer no longer
  diagnoses either case.
* **Members of anonymous unions and structs in constructors.** A constructor-initializer
  entry for a member of an anonymous union or struct (`struct { int m = 0; };` in the
  class) is a `MEMINIT` group numbered by the unnamed member that holds it; its body
  reaches the member through `FIELD` of the unnamed member(s) and then of the member
  (`emit_this_field`, `anonymous_member_path`), and the entries of one holder share one
  group (`merge_anon_meminit`). One whose initializer has a destructor stays
  unsupported.
* **Class values returned through a comma or a conditional.** The arms of
  `return X(1), X(2);` and `return c ? X(1) : X(2);` build the return slot: the arm's
  master entry has no variable, and the destination noted by the initialization that owns
  it (`note_master_dest`, 0 is the slot) is used. A destination on the stack (`throw c ?
  B(1) : B(2);`) stays unsupported.
* **More clang-consistent differences (eh/ref-temp1, eh/ref-temp2, rma/eh40).**
  Checked with classic clang 21.1.8 and g++ on the box: `ref-temp1` (a reference-bound
  temporary of a lifetime-extended `A(int)` is not destroyed when the destructor of the
  temporary that holds the member throws) aborts in clang and in the library, exits 0 in
  g++; `ref-temp2` (`auto &&r = Arr{B()};`, the elements built before `B`'s destructor
  throws) exits 3 in clang and in the library, 0 in g++. `rma/eh40` (a placement `new`
  whose constructor throws, no handler: the placement `delete` must run and exit)
  terminates in clang, in g++ and in the library: with no handler the unwinder does not
  run the cleanups; the reference passes only because the front end's own lowering
  wraps the new in a `catch (...)`.
* **The assignment of an empty class copies nothing** (found by the run failure of
  `cpp0x/variadic-tuple`): `tail() = other.tail()` of an empty base (the `tuple<>` of a
  `tuple<std::string>`) was a one-byte `STORE` through a reference to a subobject that shares
  its address with the first member, and overwrote the first byte of the `std::string`.
  `type_is_empty_class` assignments now evaluate the operands and write nothing (probe
  `s5_empty_assign`, `s5_variadic_tuple`; golden `writer-cxx-empty-assign`). A class whose
  only member is an empty base has data size 0 and is already copied by data size.
  "Empty" means no data: `gid_is_empty_class` is true for a complete class with no
  `REC_FIELD`, or with data size 0 (only empty bases: `Tag2 : Tag`, `std::allocator<T>`), so
  `std::get<0>(t) = std::allocator<int>{}` of a `tuple<allocator<int>, int>` writes nothing
  (the assignment evaluates the right operand, as an address if it is an object, then the
  target, and stores nothing: `empty_assign_operand`, `EMPTY_ASSIGN_RHS`/`LHS`). Golden
  `writer-cxx-empty-nodata`; probe `s5_empty_overlap` includes `Tag2` and the tuple.
  The sweep for siblings (probe `s5_empty_overlap`, 45 checks against g++ and clang, an
  empty base or `[[no_unique_address]]` member sharing its address with a `char`): copy and
  move construction, aggregate initialization (`A{'1', {}}`, `C{{}, 'a'}`), a member initialized
  from a function result, delegating constructors, empty arguments and temporaries, defaulted
  copy and move constructors and assignments of classes with empty bases, and
  `new C()` all write nothing already (the library omits the store through a field of an
  omitted empty subobject, `INIT_EMPTY` covers the copy). Two sites wrote the byte through a
  raw pointer and are fixed: the value-initialization of an empty class (`new (p) E()`,
  `emit_zero_object`) and its constant initialization (`new (p) E{}`, `INIT_CONST` of an empty
  aggregate); both now drop the destination (golden `writer-cxx-empty-init`).
  `__builtin_*_overflow_p` against a bit-field is diagnosed (the check is made against the
  width of the bit-field).
* **A constant of another integer type initializes a bool or integer object with the type of
  the object** (`emit_leaf`): `inline constexpr bool is_integral_v<T>` gave a `C_INT` of a
  narrower type, which the library now rejects ("VAR_INIT constant type differs from the
  variable type", `#include <tuple>` in C++20; probe `s5_include_tuple_cxx20`).
* **Known difference from clang (typeinfo of a class completed later).** The first need of a
  typeinfo that comes from a file-scope initializer sees the class already completed
  (`t2_incomplete`: `_ZTIP5Later` is `linkonce_odr` where clang has it internal); only
  which translation units share the object differs (map 7.3).
* **Destroying operator delete.** `delete p` of a class with a destroying operator
  delete and no virtual destructor is `DELETE DESTROYING` (0x20): no destructor
  (`g_dtor` nil), the size and alignment as the function takes them, the empty tag not
  counted in the flags; with a virtual destructor it is `DELETE VIRTUAL` and the
  `STRUCTOR_DELETING` of the class has the flag `DESTROYING` (0x04): D0 calls the
  destroying delete and runs no D1 (the parameter count includes the tag). A destroying
  delete of an array and the destroying delete the front end records as the free function
  of a new expression stay unsupported.
* **Known gaps** (the library or the contract): the destructor of an array element that
  throws (`eh/array3`, `ref-temp1`, `ref-temp2`: map 5.9); `delete[]` of an array of a
  class with a virtual throwing destructor (`eh/delete1`, `ary`).
* **Tests.** Goldens `writer-cxx-exc-{throw,cond-throw,catch,function-try,spec,
  spec-dynamic,nothrow,new,partial,no-rtti,negative,hierarchy}`; probes
  `probes/m4/{e1_try,e1b_catch_kinds,e1c_unnamed_catch,e2_throw,e3_spec,
  e3b_spec17,e4_new,e4b_new_flag,e5_rangefor,e6_ftb,e7_cond_throw}.cpp` (rewritten
  to avoid unspecified evaluation order), `s4_partial.cpp`, `s4_stdexcept.cpp`
  (`<stdexcept>`, `std::string`, `std::vector::at`, `exception_ptr`) and
  `s4_c_frames.sh` (a throw through a C frame built by the back end), `s5_ftb`, `s5_dynspec`, `s5_nothrow_new`, `s5_new_list`, `s5_dropped_catch`, all equal
  to g++; the `imported/gnu/cpp/eh` corpus directory passes 45 of 73, the others
  being the gaps above and vectors, inline assembly and variable length arrays.

## 10. ECIL versions (what the writer sends)

* **1.0** (gate M3): C and core C++ (spec sections 1 to 11). Sections 9.1 to 9.14.
* **1.1** (gate M3.1): the spaceship `CMP3WAY` and the M3 re-look items (section 9.15).
* **1.2** (as implemented, frozen at the M4 gate): the records and flags of spec section 12
  that the writer sends. It is the format the C++ corpus run, the goldens in
  `tests/tests/cir/writer` and the cir-suite are checked against.

  | Area | 1.2 records and flags the writer sends | Code |
  |---|---|---|
  | Polymorphism | `TY_VPTR`, `CLASS_BASES`, `CLASS_VFUNCS` (`PURE`, `DELETED`, `IMPLICIT`, `REF_RESULT` 0x08, the `sig`), `CLASS_OVERRIDES`, `CLASS_MANGLE`, `STRUCTOR_DELETING` (`SIZED`, `ALIGNED`, `DESTROYING` 0x04), `VPTR_INIT`, `CALL` flags `VIRTUAL` and `VTT`, `DELETE` flag `VIRTUAL` | `ecil_type.c` (`ecil_class_vtable_facts`, `deleting_destructor_id`), `ecil_code.c` (`setup_virtual_call`, `do_delete`) |
  | Virtual bases | `REC_FIELD` `VIRTUAL_BASE`, `VBASE_CAST` (`NONNULL`, `COMPLETE`), `VTT_ADDR`, `MEMINIT` kind `vbase`, the C1/C2 and D1/D2 pairs, `INIT_ZERO_BASE` 0xA8 | `ecil_code.c` (`emit_class_cast`, `emit_zero_data_size`), `ecil_type.c` |
  | RTTI | `TYPEINFO_DEF` kinds, `DECL_ABI_DATA` (`DEFINED_HERE`, `COMDAT`, `TU_LOCAL` 0x04: the typeinfo of a TU-local type or of an incomplete class, whose name starts with `*`), `DYNAMIC_CAST` (`REF`), `TYPEID` (`NULL_CHECK`) | `ecil_type.c` (`ecil_typeinfo_id`) |
  | Member pointers | `TY_DATA_MEMBER`, `TY_METHOD`, `CONST_DATA_MEMBER`, `CONST_METHOD`, `C_DATA_MEMBER`, `C_METHOD`, `PM_FIELD`, `PM_CALL`, `PM_CAST` | `ecil_type.c`, `ecil_const.c`, `ecil_code.c` |
  | Exceptions | `HDR_LANG` exceptions, `DECL_FUNC` `NOTHROW`, `FUNC_EH_SPEC`, `TRY_BEGIN`/`CATCH_BEGIN`/`CATCH_PARAM`/`TRY_END`, `THROW_BEGIN`/`THROW_END`, `RETHROW`, `CLEANUP_END` and `DEACTIVATABLE`, `ARRAY_PARTIAL_DTOR` 0xA7, `NEW_ARRAY_SIZE_THROW` 0xA9 | `ecil_code.c` (`do_throw`, `do_try_block`, `new_cleanups`, `emit_ctor_loop`) |
  | Deletion | `DELETE` flags `GLOBAL` 0x10 (`::delete` of a polymorphic object: D1 through the vtable, then the chosen operator delete) and `DESTROYING` 0x20 (a destroying operator delete without a virtual destructor) | `ecil_code.c` (`do_delete`) |

  Additions made during M4b (after the contract gate M4a), all part of 1.2:
  `NEW_ARRAY_SIZE_THROW` (a dynamic-count `new T[n]` that is not a nothrow allocation,
  from C++11), `CLASS_VFUNCS` `REF_RESULT` (a covariant reference result is adjusted
  without a null check), `DELETE` `GLOBAL` and `DESTROYING`, `STRUCTOR_DELETING`
  `DESTROYING` (D0 calls the destroying delete, no D1; the parameter count includes the
  empty tag), `DECL_ABI_DATA` `TU_LOCAL`, and `INIT_ZERO_BASE` (the zero-initialization of
  a base subobject writes only `nvsize` bytes and the null constants of data member
  pointers).
* **Not in 1.2** (diagnosed by the writer, section 9.12 and the map, `il_to_ecil_map_m4.md`):
  see the final status there.
* **1.3** (open from gate M4.1, session 4; frozen at the M5 gate):
  * **Supp key 14 `noinline`** on every `DECL_FUNC` issue of a routine with
    `never_inline` set. `__attribute__((noinline))`, `[[gnu::noinline]]`
    and `__declspec(noinline)` all set that FE bit. The writer state is
    sticky (`decl_noinline`), and the key is part of the re-issue
    comparison in `emit_func_decl_if_changed`, so a later declaration that
    adds the attribute re-issues the `DECL_FUNC`.
  * **Multi-key supp blobs.** The builder in `ecil_write.c` is
    `ecil_supp_begin`, `ecil_supp_true`, `ecil_supp_uint`, `ecil_supp_text`
    and `ecil_rec_supp_end`. Keys go in increasing order (asserted in
    CHECKING builds), each at most once. It replaces
    `ecil_rec_supp_reason`, so a dropped `noinline` function carries
    `supp{13: reason, 14: true}`.
  * **Vague linkage of nested routines and their static locals.** These
    changes are writer behavior, not new records (spec 11.2).
    * `ecil_routine_has_vague_linkage` (`ecil_type.c`) walks a routine that
      lives in a function up to its innermost enclosing namespace-scope
      function. That covers local-class members, lambda call operators,
      static invokers and special members, at any depth.
    * `compute_func_state` gives such routines `linkonce_odr` with `COMDAT`
      when that function has vague linkage and the local class is not
      TU-local. Their static locals and guards follow the same predicate.
    * A static anonymous union is named after its first named member
      (`cir_local_static_source_name`, `cir_first_member_name` in
      `lower_name.c`).
    * `tu_walk` no longer treats a local-class member's `sc_static` as
      TU-local.
    * Proof: a 22-shape probe matches clang's IR in linkage and name.
      73 C++ corpus streams changed (only `DECL_FUNC` linkage and flags,
      plus the pr39188 variables), with 0 status changes. Goldens:
      `writer-cxx-static-local-vague-linkage`, `writer-noinline`,
      `writer-noinline-reissue`, `writer-noinline-c`.
  * **One body per symbol** (`emit_function`). Overloads that share an asm
    label have one G-id. glibc's `gnu_inline` `memchr` pair under
    `__OPTIMIZE__` is the case that showed it.
    * If the G-id already has a body from another routine, an inline-only
      routine (`definition_for_inlining_only` or `suppress_inline_body`) is
      not streamed. It is marked `efs_streamed`, and the static locals and
      lambdas of its body are never introduced.
    * A real definition there is a `cir_be_error`, marked `efs_dropped`
      without the unsupported re-issue, so the first body stays.
    * Goldens: `writer-cxx-gnu-inline-shared-symbol`,
      `writer-cxx-asm-label-two-definitions-negative` and
      `writer-cxx-asm-label-inline-then-definition-negative`.
  * **S2 items (session 4, patches 01 to 06).** Each is a small change to what
    the writer sends; the counts are the C++ / C corpus streams (1958 / 2564
    cases) that changed, and every other stream is byte-identical.
    * **EMPTY_ASSIGN_RHS of a NONTRIVIAL_ABI class value** (0 / 0). The right
      operand of an empty assignment (`ecil_code.c`, the `EMPTY_ASSIGN_RHS`
      path) is not loaded when it is a class value of a class that is passed
      indirectly, and `rhs_designates_object` looks through base/derived class
      casts. It is what boost/multiprecision's `number` needed; golden
      `writer-cxx-empty-assign-nontrivial-abi`.
    * **`CALL` flag `ALLOC_EXPR` 0x40** (195 / 0) on the allocation call and the
      free-on-throw deallocation call of a new-expression, on the call of a
      delete-expression, and on `__builtin_operator_new` and
      `__builtin_operator_delete` calls (found from the special kind of the
      callee's name, because the direct routine is the plain operator).
      Goldens `writer-cxx-alloc-expr-calls`, `writer-cxx-builtin-operator-new`.
    * **The static invoker passes a local** (32 / 0) of the closure type to the
      call operator in place of `CONST_NULL` (spec 11.9, as clang does with its
      `unused.capture` object): `emit_invoker_body` declares it with
      `emit_local` and takes its address. Golden
      `writer-cxx-lambda-invoker-object`.
    * **Supp key 15 `nonnull_ptrs` on `TY_FUNC`** (1197 / 0 together with the
      invoker). Bit 0 is a reference result, bit i+1 is parameter i when it is
      a reference or the object parameter (`this`), up to 63 parameters; it is
      a function of the declared type only, so it is the same at every issue
      of a function, and it is part of the type-interning key (5 words:
      `finish_function_type`). C streams have no such masks. Golden
      `writer-cxx-nonnull-ptrs`.
    * **Supp key 11 `used`** (1 / 3) on `DECL_FUNC` and `DECL_VAR` for
      `__attribute__((used))`. It is sticky like `noinline`: `decl_facts`
      (`ECIL_FACT_NOINLINE`, `ECIL_FACT_USED`) is compared and OR-ed in
      `emit_func_decl_if_changed`, and keys go out in order 11, 13, 14. A
      `used` static or inline variable is emitted even when nothing refers to
      it (`emit_scope_variables`). A used static data member of a class
      template follows the instance: it is emitted when the class instance is
      complete (also by explicit instantiation) and not when only a pointer to
      it is named; g++ 15.3 does the same (golden
      `writer-cxx-used-static-member-template`, checked against g++; clang
      ignores `used` on that declaration with a warning and emits none of
      them, and the extra linkonce definition is harmless). Golden
      `writer-cxx-used-attribute`.
    * **`DECL_FUNC` flag `EXTERN_C` 0x100** (1089 / 0): C++ and
      `name_linkage == nlk_external` (a function declared `extern "C"`; the
      library gives it no `noundef` result). Golden `writer-cxx-extern-c-flag`.
    * **`DECL_FUNC` flag `INLINE_HINT` 0x200 and feature bit 4
      `INLINE_HINTS`** (459 / 217; features 0x1a in C++, 0x12 in C). It is
      clang's `inlinehint`: the function has the inline specifier on any of
      its declarations (`inline`, `__inline`, `__forceinline`; not an in-class
      definition, constexpr or an implicit member, which only have `INLINE`),
      or is an instance of a template that has it, or is a lambda's call
      operator, conversion function or static invoker. Checked function by
      function against clangir on probes. Golden `writer-cxx-inline-hint`,
      `writer-inline-hint` (C) and `writer-cxx-inline-hint-templates`.
      * Exact means exact: the front end tells the writer where the specifier
        is written. This is the one S2 item that needs front end hooks, all
        CIR-gated: `decl_spec.c` sets the new `cir_inline_keyword` bit of
        `a_decl_modifiers_block` at the `inline` keyword (cleared in
        `symbol_tbl.c`, declared in `symbol_tbl.h`), and
        `update_routine_decl_modifiers` (`decls.c`) calls
        `ecil_note_inline_specifier`, which sets a bit in the routine's IL
        entry prefix next to `ecil_id` (`mem_tables.h`; the prefix does not
        grow). The bit dies with the routine's memory region, so a routine
        allocated later at the same address cannot inherit it. Instances of
        templates are not copied: `template_pattern_has_inline_specifier`
        asks the template's routine when the hint is computed, which gives
        clang's answer for a redeclaration that adds `inline` after the
        instance was made and for a member defined out of class with it; an
        explicit specialization is a declaration of its own. A friend
        defined in its class has the hint with the specifier and not
        without.
      * The hook is compiled where `DECL_MODIFIERS_IN_USE` is (Linux, which
        has `thread_local`). In a native macOS cpfe-cir build it is not, and
        the writer then sends no `INLINE_HINT` and does not claim the feature
        (`ECIL_INLINE_HINTS` in `ecil_write.h`); the goldens are recorded on
        Linux.
      * The hint only affects the inliner's cost. The one difference left from
        clang is that clang emits no function for an unused inline explicit
        specialization (`template<> inline int sa2<int>(int)` in the golden)
        and the writer sends it (the library decides what to emit).
  * **Supp keys 4 `pure` and 5 `const`** on `DECL_FUNC` (S2 item 8; the
    consumer gives `memory(read)` / `memory(none)`, nounwind and willreturn,
    const wins). `compute_func_state` sets `ECIL_FACT_PURE` and
    `ECIL_FACT_CONST` in `decl_facts` (sticky, compared at every re-issue; the
    keys go in the blob in increasing order 4, 5, 11, 13, 14). Two sources.
    * The GNU attributes: `routine->is_pure` (pure) and the function type's
      `is_const` (const; the front end keeps it on the routine type
      supplement). A function with both sends both keys.
    * The C library functions that Clang's table marks pure (`U`) or const
      (`c`). The scrapes of `dev_tools/builtins` carry no such data (they record
      `noreturn` only), so `generate-libc-builtins.py` takes it from the pinned
      LLVM's `Builtins.inc` and writes `src/builtin_libc_attrs.h` (name, `U`
      or `c`, and the classes of result and parameters: i integer, f
      floating, p pointer). Only the unconditional letters count: `e` and `g`
      (const when math-errno is off, or when FP exceptions are ignored) do not,
      because Linux has math-errno on, so `sin` and its relatives stay ordinary
      calls; none of the 57 names has a condition letter, and only names of
      `builtin_libc_names` are taken. The set is 21 pure (`isalnum` ...
      `isxdigit`, `tolower`, `toupper`, `nan`, `nanf`, `nanl`, `wcschr`,
      `wcscmp`, `wcslen`, `wcsncmp`) and 36 const (`abs`, `labs`, `llabs`,
      `cbrt`, `ceil`, `copysign`, `fabs`, `floor`, `fmax`, `fmin`,
      `nearbyint`, `round`, `roundeven`, `trunc` and their `f` and `l`
      forms). `library_function_facts` (`ecil_type.c`) applies it to a routine
      that is not a member or static, has no asm label, has C language linkage
      (C, or C++ `extern "C"`), has such a name (also as `__builtin_X`) and
      whose result and parameters have the table's classes (a K&R
      declaration only needs the result). A C++ function, a member or a static
      function named `isalnum` gets nothing.
    * Counts (C++ 1958 / C 2564 corpus streams that change, each step after
      the previous): the GNU attributes 109 / 50 (most are glibc's own
      `__attribute_pure__` / `__attribute_const__`: `strlen`, `strcmp`,
      `__errno_location`), the library table 101 / 45. Goldens
      `writer-pure-const` and `writer-cxx-pure-const`.
    * Proof: `c/torture/builtin-ctype-1` compiles, links and runs at
      `--cir_opt_level=2` with this writer and the library that honors the
      keys, and fails to link (`link_failure_isalnum` ...) with the library
      that does not. The test also uses `isascii` and `toascii`, which
      Clang's table does not list; LLVM's library-function inference gives
      them their attributes.
  * **Two checks for the consumer's loop and `noundef` rules (S2 follow-up).**
    * Loop conditions. The consumer treats a loop as trivially infinite only
      when its condition is a literal constant in the stream; clang folds the
      condition (`EvaluateAsInt`). The front end folds constants, constexpr calls
      and variables, `sizeof`, template parameters and so on in every mode from
      C++11 to C++20 (checked: `while (always())`, `while (k)`, `for (; always();)`,
      `do {} while (k)`, `while (two() == 2)` all reach the stream as `CONST_INT`
      and `TO_BOOL`; the streams of C++11, 14, 17 and 20 differ only in
      `HDR_LANG`). It does not fold a comma expression with a constant right
      operand and pure left operands (`(g, true)`) or `__builtin_expect(1, 1)`,
      both of which clang folds (no `mustprogress` in clang's IR). `loop_condition`
      (`ecil_code.c`) sends the constant for those (the comma's left operands
      are dropped only when `expression_is_pure`, `eok_bool_cast` is looked
      through). `g || true` is not folded by clang either and stays an expression.
      0 corpus streams change. Golden `writer-cxx-loop-condition-fold`.
    * `std::nullptr_t`. `emit_load_if_value` sent a `LOAD` of a nullptr_t, which
      the consumer sees as a pointer that can be undefined (`noundef`), but
      reading a nullptr_t, initialized or not, is defined ([conv.lval]) and clang
      does not read it. The writer now drops the address and sends
      `CONST_NULL` of the type (a volatile one is still read). 2 C++ and 2 C
      corpus streams change (C23 `nullptr` included). Golden
      `writer-cxx-nullptr-load`.
  * **INLINE_ONLY on the issue that drops the definition (S2 follow-up).**
    glibc's `_FORTIFY_SOURCE` wrappers of `open` (`__builtin_va_arg_pack_len`)
    and of `printf`, `sprintf`, `snprintf` and `fprintf` (`__builtin_va_arg_pack`)
    are gnu_inline functions that cannot be written. The `DECL_FUNC` that drops
    one (the re-issue with `UNSUPPORTED`) had `defining` false, so
    `compute_func_state` left out `INLINE_ONLY` and the consumer saw an external
    dropped definition, an error even if nothing refers to it (`-O2
    -D_FORTIFY_SOURCE=2` with `<stdio.h>`: "the definition of 'sprintf' was
    dropped"; the flags were 546, INLINE_HINT|UNSUPPORTED|INLINE, not 562). The
    flag is now set when the routine is inlining-only and the issue defines or
    drops it (`defining || unsupported`). 7 C++ and 7 C corpus streams change
    (inline-only functions that are dropped: va_arg_pack, alloca,
    __builtin_apply, x86 intrinsics; only that flag changes). Goldens `writer-va-arg-pack-drop` and
    `writer-cxx-va-arg-pack-drop`. With cir-lib's library, the `<stdio.h>`
    program built at `--cir_opt_level=2` and `0` with `-D_FORTIFY_SOURCE=2`
    compiles, links and runs.
  * **Review follow-ups to purity and the loop fold (S2/S4).**
    * `expression_is_pure` ignores nothing that is volatile: a node whose access
      is volatile (`access_is_volatile`) is not pure, nor is the access of a
      thread_local variable that is initialized dynamically or declared extern
      (the access makes the initialization happen). Item 4 had made
      `dev->CTRL |= dev->STATUS` (volatile members) read CTRL before STATUS in
      C++17, where the right operand is read first (clang's
      `EmitCompoundAssignLValue`); now both are spilled in the right order, as
      `vctrl |= vstatus` always should have been. The loop fold no longer drops
      the read of `(v, true)`: clang does not fold a volatile read. 5 C++
      corpus streams change (`gnats20912-storage`, `sighandle`,
      `builtin-operator-new-3`, `nrv8`, `pr85334`), 0 C. Goldens
      `writer-cxx-volatile-order` and `writer-cxx-loop-condition-volatile`.
    * `__builtin_expect(c, e)` is folded in a loop condition only when `e` is a
      constant or pure (`while (__builtin_expect(1, f()))` still calls `f`). 0
      corpus streams change.
    * The TU-local memo (S4) does not remember a FALSE for a walk that met a
      closure in a default argument or in an initializer
      (`tu_provisional`): their parent is recorded after the closure is made,
      and the answer can change from external to internal. Before this fix the
      memo gave `S::g(X, int = []{...}())` (X in an unnamed namespace), `fal`
      and `ft<closure of AL>` external where the names-final answer is internal.
      0 corpus streams change; golden `writer-cxx-tu-local-closure`.
  * **S2 round 2 (keys 16 to 18, inline hints, library noreturn).**
    * **Supp keys 16 `always_inline`, 17 `cold`, 18 `hot`** on `DECL_FUNC`, from
      the GNU attributes (`ECIL_FACT_ALWAYS_INLINE`, `ECIL_FACT_COLD`,
      `ECIL_FACT_HOT` in `decl_facts`: sticky, compared at every re-issue; the
      blob order is 4, 5, 11, 13, 14, 16, 17, 18). always_inline is the
      routine's `always_inline` bit; cold and hot have no bit in the front
      end (their `ak_cold` and `ak_hot` have no apply function), so the writer
      looks for the attribute in the routine's attribute list
      (`find_attribute`; both spellings, and a later declaration adds it).
      always_inline without the inline specifier does not make the routine
      inline (gcc 4.7 and later), and the front end used to drop the attribute
      there; under the CIR back end it keeps the bit and leaves the attribute
      recognized, without the warning (`apply_always_inline_attr`, M5.1 W2), so
      that it is sent for the members of class templates that are defined in the
      class and are neither inline nor constexpr (libstdc++'s
      `_GLIBCXX20_CONSTEXPR` members in C++17), for the instances of function
      templates, and for functions that are not inline, as clang does; golden
      `writer-cxx-always-inline-class-template`.
      cold and hot exclude each other
      (LLVM's verifier rejects both, the front end does not diagnose the pair):
      only the one written first is sent, as gcc does, and the one sent first
      stays across declarations (golden `writer-cxx-cold-hot-conflict`). 299
      C++ / 25 C corpus streams change. Goldens `writer-always-inline-cold-hot` and
      `writer-cxx-always-inline-cold-hot`.
    * **`INLINE_HINT` of implicit special members and of always_inline and
      noinline functions.** Clang declares the implicitly declared special
      members (constructors, destructors, assignment operators) inline, so
      they have `inlinehint` (and the base variants C2 and D2 with them), and a
      function with the attribute always_inline or noinline has `alwaysinline`
      or `noinline` and no `inlinehint`. `routine_has_inline_hint` follows
      both (an explicitly defaulted member, `A() = default`, has none, as in
      clang). The attr-diff categories "inlinehint only clangir" (probe 178,
      pinned 37: 122 and 33 of them implicit structors and assignments, the rest
      the complete variants C1 and D1 of the same members and library-made
      thunks) and "only ours" (11: libstdc++'s always_inline templates) were
      these. 705 C++ / 23 C corpus streams change.
    * **noreturn of the library functions** `abort`, `exit`, `_Exit` and
      `_exit`: Clang's table (`Builtins.inc`, letter r) marks them, and a
      declaration that does not say it (a test's `extern void abort(void);`) now
      gets `NORETURN`, under the rule of the pure and const keys (C language
      linkage, library name and signature). The generator writes them to
      `builtin_libc_attrs.h` with the attribute letter `r`. 301 C++ / 815 C
      corpus streams change. Goldens `writer-noreturn-library` and
      `writer-cxx-noreturn-library`.
    * **NOTHROW of the library functions** that Clang's table marks nothrow
      (the letter n), in every stream, C included (M5.1 W1): the
      `NOTHROW` flag of `DECL_FUNC`, under the rule of pure and const (C
      language linkage, library name and signature; a signature may end in
      the ellipsis, and a `va_list` is not checked). The set is the 231 names
      of the table that are in `builtin_libc_names` and have an unconditional
      n: the 21 pure and 36 const names, `abort`, `memcpy`, `memmove`,
      `memset`, `memchr`, `strlen`, the other `str*` and `wmem*` functions, the
      `sprintf` family, and the math functions (also those that are const only
      without math-errno: nothrow is unconditional). Not nothrow: `fprintf`,
      `vprintf` and `vfprintf`, which are cancellation points (glibc declares
      them without nothrow, and the forced unwinding of pthread_cancel runs
      the cleanups of C++ frames); no function that takes a callback or can run
      user code is in the list (`qsort`, `bsearch`, `atexit` and `signal` are
      not marked n by Clang, or not library twins). A wrong NOTHROW silently
      skips cleanups, so the exclusions are in the generator
      (`NOTHROW_EXCLUSIONS`) and are reported by `--report`. 799 C++ / 0 C
      corpus streams change. Golden `writer-cxx-nothrow-library`.

## 11. Writer performance (M5 slice S4)

Targets (m5_design.md section 9): the writer's share of release-FE Ir at least
2 points lower on the 6000-function C TU and at least 4 points lower on the
6000-function C++ TU. Measured with `cg_writer.py` on the release FE
(RelWithDebInfo, library linked): C 18.57% to 16.42%, C++ 24.44% to 20.35%,
templates and lambdas (300 units) 17.35% to 13.10%. Each step was checked with
`stream_sweep.py --body-hash` on both corpora, with the debug and the release
FE.

* **TU-local memo** (`lower_name.c`, `cir_entity_is_tu_local`). Before the
  names are final an answer of TRUE can change (a lambda whose parent is not
  recorded yet is treated as unnamed; an unnamed class can get a name for
  linkage purposes), but an answer of FALSE cannot: nothing the walk looks at
  becomes local to the translation unit later. So FALSE is remembered at once,
  for an entity of the file scope only: the entities of a function's memory
  region are gone when it is freed and their addresses are reused. The
  answers kept before `cir_tu_local_names_are_final` are kept after it. 0
  streams changed.
* **Inline record helpers** (`ecil_write.h`). `ecil_put_uint`,
  `ecil_rec_begin`, `ecil_arg_uint`, `ecil_rec_end` and `ecil_rec0/1/2` are
  inline; the general paths are `ecil_put_uint_slow`, `ecil_rec_begin_slow`
  and `ecil_arg_uint_slow`. CHECKING is TRUE in every build (also release), so
  the helpers keep the per-opcode operand count and introduction checks, now
  from tables (`ecil_arity_table`, `ecil_intro_table`) that the inline code
  reads. 0 streams changed.
* **Purity** (`ecil_code.c`, `expression_is_pure`): `enk_field`, the field
  operand of a member selection, is a leaf. C++17 evaluates the right operand
  of an assignment first and spilled it into a temporary when the left side
  was not pure, which every member selection made it. 199 of the 1958 C++
  corpus streams change (0 of the C ones): the temporary is gone. 23 goldens
  in each configuration are re-recorded (`writer-cxx-assign`, `-members`,
  `-cleanups`, `-class-assign-*`, `-call-assign-order`, and others).
* **The name check** (`ecil_resolve_late_names`). The names of the functions
  that were named when sent are not mangled again, except for the check: in
  CHECKING builds the writer mangles a function again and asserts that the name
  did not change. That is the only repeat; a name is otherwise built once per
  variant (C1, C2, D0..D2 and the late names count separately). The check
  was 2% of the front end's instructions on the 6000-function C++ TU. It looks
  at the first `ECIL_NAME_CHECK_ALL` (2000) eligible functions and at one in
  `ECIL_NAME_CHECK_STRIDE` (16) of the others, a deterministic sample, so every
  corpus case and golden is checked in full. `ECIL_CHECK_ALL_NAMES` in the
  environment checks them all.
* **Measured, no change.** `compute_func_state` has no repeated cost left
  that can be cached safely: what remains is first-time mangling, function
  type construction, the first TU-local walks and interning, each done once per
  entity. The lambda and local-class region keep: m5_writer.md section 6.
* **Tools.** `cg_writer.py` took the callee file of the previous call line when
  a call line gives none, which inflated the writer's inclusive count once
  inline header code existed (the base 19.03% is 18.57% with the fix). The unit
  harness `cir_src/test/writer/unit/run_unit.sh` builds again (it builds the
  writer for a non-CIR back end: `ECIL_INLINE_HINTS` is FALSE there and the
  inline specifier bit does not exist) and its goldens are re-recorded for ECIL
  1.3. It runs on clang4 only (`UNIT_BUILD=build/gcc-cir CXX=g++` in the cir-env
  container); on the Mac it does not build (the native headers lack
  `ec_cir_error`, BSD `od`): the Mac loop is the `macos-arm-clang-debug-cir`
  preset with `ecil-dump` (cookbook).
