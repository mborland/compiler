# P-17: a member-function pointer from a default member initializer loses its this-adjustment

A front-end defect report for `main`. It is not a CIR defect: the reference
(C-generating) front end produces the same wrong value. The CIR register entry
is `security.md` §5, P-17 (found by cir-writer on 2026-11-28 while turning
`writer-cxx-constexpr-ctor-array-under` back into a run test in M6.1d).

Written 2026-11-28. Evidence: the Mac `build/clang` configuration (default
back end, `eccp --c++17`) and clang4 (`cpfe-cir` streams and the reference
front end's generated C); clang++ and g++ for the expected value.

## Summary

When a pointer to a member function of a non-primary base is the default
member initializer of a class member, the constant stored in an object of
that class has this-adjustment 0 instead of the base's offset. A namespace-
scope variable initialized from the same expression is right. No diagnostic.

Reproducer: `P-17-default-member-init-method-pointer-adjustment.cpp` (beside
this file).

| | clang++ / g++ | Front end (default configuration) | CIR |
| --- | --- | --- | --- |
| `(c.*mp)()`, `mp` a namespace-scope variable | 42 | 42 | 42 |
| `(c.*q[0].p)()`, `Q q[4]` | 42 | 2 | wrong (73729 on clang4) |
| `(c.*one.p)()`, `Q one` | 42 | 2 | wrong |

`B::g` runs on the `A` subobject (`a + 1 = 2`), because the adjustment that
moves `this` to `B` is missing.

## Where

The generated C of the default configuration has
`{(void(*)())&_ZN1B1gEv, 0L}` for the member's initializer against `8L` for
`mp`; the CIR stream has `C_METHOD g adj=0` against `adj=4` (clang4,
`--c++20`). cir-writer's reading of the front end: the constant's
`casting_base_class` is set when the initializer is first evaluated and is
NULL in the copy that goes into the class object's initializer.

## Impact

Silent wrong code in every configuration for any class whose default member
initializer takes the address of a member function of a non-primary base.
High under `security.md` §2 (wrong values from valid code).

## Proposed handling

Fixed by the user on `main`, ungated, with its own Changes entry and a test
under `tests/tests/edg` (as P-7 and P-9 to P-13); it reaches `cir` by
cherry-pick or rebase. Until then the CIR test that met it does not call
through the pointer and says why.
