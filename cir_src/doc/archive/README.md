# Archived session handoffs (historical)

These are the handoffs written at the end of sessions 1 to 4 of the EDG
ClangIR back end project. They are kept unchanged as a record. They are not
required reading, and they are not kept up to date.

| File | Written at | Session |
| --- | --- | --- |
| `handoff.md` | gate M2 (`59a33cffa7`) | 1 |
| `handoff_2.md` | gate M3 (`3592b2b3f7`) | 2 |
| `handoff_3.md` | gate M4 (`0ce8b90333`) | 3 |
| `handoff_4.md` | gate M5 (`1a6d11c284`), user answers in `89013a6337` | 4 |

The living document is `cir_src/doc/project.md`. Every decision, gap and
re-look item that was still live in these files was carried into it, or it
is listed in its "Retired" table. Where an archived file and `project.md`
disagree, `project.md` wins. The binding brief is `cir_src/doc/brief.md`.

Paths and baselines in these files refer to the retired x86-64 box
`192.168.1.167`, whose home directory was wiped on 2026-10-28.

## Archived defect reports (`reports/`)

Front-end defect reports written for `main` (project.md decision 59) move
here once the user has upstreamed the fix. They are kept unchanged; the
register rows in `cir_src/doc/security.md` §5 carry the current state.

| Files | Finding | Fix | Archived |
| --- | --- | --- | --- |
| `reports/P-7-structured-binding-pack-by-reference.{md,cpp}` | P-7 | GH #525 (`origin/fix/525`), cherry-picked as `b1c6c60d7c` | 2026-11-13 |
| `reports/SEC-D1-2-thread-variable-template.{md,cpp}` | SEC-D1-2 | GH #536 (`origin/fix/536`), cherry-picked as `b822310afb` | 2026-11-13 |
