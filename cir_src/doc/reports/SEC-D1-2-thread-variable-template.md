# SEC-D1-2: an instance of a `__thread` variable template is not thread-local

A front-end defect report for `main`. It is not a CIR defect: the reference
`cpfe` (the C-generating back end) shows it too. The CIR register entry is
`security.md` §5, SEC-D1-2 (found by the M6.1b delta review, 2026-11-12).

Written 2026-11-12. Reproducer: `SEC-D1-2-thread-variable-template.cpp`
(beside this file, self-checking, exit status 1 on a wrong result; host
clang++ `-std=c++17 -pthread` at -O0 and -O2 prints
`worker saw tv=10 tl=10; main tv=99 tl=98` and exits 0).

## Summary

```cpp
template<class T> __thread T tv = 10;
```

Every instance of a GNU `__thread` variable template gets static storage
duration instead of thread storage duration: all threads share one object.
No diagnostic. The `thread_local` spelling of the same template is correct.

## Evidence

- **CIR** (`edg_x86_64_cir`, cir-security sandbox run 1 on `40c1a4a04a`):
  `@_Z2tvIiE = linkonce_odr dso_local global i32 10`, without
  `thread_local`; the worker thread reads main's value and main reads the
  worker's, at -O0 and -O2. g++ 15 keeps them apart.
- **Reference cpfe** (`edg_x86_64`, `eccp --g++`, C compiled by gcc;
  cir-writer on clang4): `worker saw tv=99 tl=10; main tv=100 tl=98` for
  the same pattern, so the C-generating back end shares the object too. The
  generated C was not read; that it lacks `__thread` is inferred.
- **Correct (controls):** the `thread_local` variable template; a
  `__thread` static data member of a class template; a block-scope
  `static __thread int c = f();`.

## Cause (static reading, line numbers of `cir` at `40c1a4a04a`)

`instantiate_template_variable` (`src/templates.c:7715-8148`) calls
`update_variable_decl_info` (`:7922`) but never
`update_variable_decl_modifiers`. In the ordinary declaration path that
call copies the keyword's `DM_THREAD` to the variable (`src/decls.c:7913`,
`:5616`). `thread_local` is not a declaration modifier, which is why the
`thread_local` template is correct. Static data members of class templates
take a different path (`src/class_decl.c:19115`) and are correct.

Suggested fix: make the instantiation apply the template's declaration
modifiers the way the ordinary path does. Add a regression test with the
reproducer, run in every configuration.
