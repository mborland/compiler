# P-25: `__builtin_constant_p` of a local's address folds to 1

A front-end defect report for `main`. It was found by cir-writer during
M6.2's C1 (2026-12-07, clang4, the cir-env `cpfe-cir`), in the constant
evaluator, not in CIR code. The CIR register entry is `security.md` §5,
P-25.

## The defect

```c++
constexpr int f(const int *p) { return __builtin_constant_p(p); }

int main() {
  int x = 0;
  return f(&x);   // the front end folds the call to 1; g++ 15.2 gives 0
}
```

The call `f(&x)` is evaluated by the front end at the call site, and
`__builtin_constant_p(p)` answers 1 for the address of a local, which is
not a constant. The stream of `main` holds `CONST_INT 1`. g++ 15.2
returns 0 at -O0 and -O2 (and so does clang: the address of an automatic
variable is not a constant expression).

## Scope

- Seen under CIR, where `always_fold_calls_to_builtin_constant_p` is
  TRUE. **To confirm on the reference configuration** (`cpfe` of a
  C-generating back end with a gcc target, where the flag is FALSE): the
  fold happens in the constexpr evaluator of the call, so it is expected
  to be the same, but nobody has run it.
- The wrong answer is only harmful where code relies on it: a "constant"
  path taken for a run-time pointer (libstdc++ and glibc use
  `__builtin_constant_p` to choose constant-folded fast paths; a pointer
  operand is rare there).

## Where to look

`scan_builtin_pseudo_call` (`src/expr.c`, the `__builtin_constant_p`
case) and the constexpr interpreter's handling of the builtin for a
pointer operand that designates an object with automatic storage.
