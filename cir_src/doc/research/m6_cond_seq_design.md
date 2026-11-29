# cxx_cond_seq: N sequential conditional operands with cleanups in one FULLEXPR (M6.1e design note)

M6.1d, 2026-11-28 (cir-lib). A tracked note for M6.1e: the measurement behind the depth cap's tightest kind and the fix that is
not implemented. Streams from `scripts/ecil-stress-gen.py cxx_cond_seq N`; runner `scripts/depth-curves.py`.

## Measurement (final build, default cap, counted depth 4,096, 5 pinned runs)
Stream: `ecil-stress-gen.py cxx_cond_seq 4094`, one nest of 235,955 B (the 200 KB rule: one nest): N sequential `?:` operands, each with a
temporary with a destructor, in one FULLEXPR. Counted depth 4,096 (4,094 active cleanups + FULLEXPR + 1).

| level | wall s (min..max) | verify | CIR passes | lower | RSS MiB |
|---|---|---|---|---|---|
| -O0 | 216.61..223.79 | 7.9 s | 179.5 s | 28.9 s | 161 |
| -O2 | 507.70..566.57 | 6.5 s | 195.2 s | 94.9 s (the rest, about 210 s, is LLVM) | 487 |

Under the rule (CIR-side -O2 cost counts, LLVM-side is documented): CIR passes 195.2 s < 300 s, and -O0 216..224 s < 300 s: the cap stands.
At counted 8,192 (N = 8,191) the run is killed at 600 s. Margin at 4,096: 1.3x at -O0.

## Where the time is
Callgrind at N = 500 (CIR passes 0.48 s, i.e. about N^2.8): CIRCanonicalizePass::runOnOperation 77% inclusive, 61% of it in
`CleanupScopeOp::hasTrait` (ancestor climbs through the nested scopes); verify 11% (`CleanupScopeOp::verify` re-walks its subtree).
A sentinel cannot help (per-op cost, not a first-listed-op climb).

## Cause
`a_emitter::open_conditional_scope` (function.cpp) opens one flag-guarded `cir.cleanup.scope` per outermost conditional record that has a
conditional cleanup; the code that follows the expression lands in the scope body, so the next conditional of the same FULLEXPR is created
inside the previous scope: N sequential conditionals nest N scopes (the validator counts them: each cleanup is on `cleanups_`).

## Fix (M6.1e)
When a conditional cleanup begins and the innermost open cleanup scope (`cleanups_.back()`) is a conditional scope (`entry.conditional`)
whose owner is the same FULLEXPR, reuse it instead of opening a new one: a new flag alloca (`cleanup.cond`), the flag store at the top of
the scope body, and the guarded destruction inserted at the start of its cleanup region, which is what begin_cleanup_code already does for
the second and later cleanups of one conditional record. Valid only when no unconditional cleanup was opened in between (it would sit
inside the shared scope and be destroyed before a later conditional temporary, which was constructed after it: wrong order); that is the
sequential shape. N scopes -> 1 for cxx_cond_seq; unchanged for everything else.
- Off switch: EDG_CIR_TEST_NO_COND_REUSE (test hooks), as for the other library rewrites.
- Pre-registered check: asm byte-identity and identical statuses on both corpora at -O0 and -O2 (cir text may change), plus the
  libstdc++ header sweep and the 12 mixed-TU cases; lit: a new cxx test with a sequence of conditionals and an unconditional cleanup
  between two of them (order checked by a run test), and a canary for cxx_cond_seq 4,094 (bound on CIR passes).
- Risk: medium (emitter change in the cleanup machinery); the validator count could then follow (reused scopes are not nested), but that
  would be a K1 change: leave the over-count.
