# EDG ClangIR back end — cookbook

How to build, run, test and gate the CIR back end. Read on demand; the
state, decisions and process are in `project.md`.

## 1. Commands

### Host access (x86-64 = clang4; Mac = edit and drive only)
- `ssh -o BatchMode=yes -i ~/.ssh/id_rsa matt@clang4.cpp.al`; rsync `-e 'ssh -o BatchMode=yes -i ~/.ssh/id_rsa'`
- `kernel.randomize_va_space=0` (no ASLR): stack-alignment-dependent results are stable per environment but move
  with its size (project.md §5, `pr78468`).
- Ubuntu 26.04, 172 cores, 251 GB RAM, 443 GB free and a quota of 122 of 290 GB on 2026-12-07; matt is in `docker`, no sudo; shared host,
  often loaded (load average 81 on 2026-11-27, about 200 on 2026-12-07): time with pinned cores and decide on the minimum
  ("Measuring protocol" below).
- Never touch `~/cerastes-m4.5d1` or other people's containers. Old box 192.168.1.167: retired for CIR.
- Trees `~/edg-cir-{config,writer,lib}`; checkpoint trees `~/edg-cir-config/<tree>`; `~/edg-cir-config/llvm-project` at the pin.
- Settings: `EDG_CIR_HOST` (default `matt@clang4.cpp.al`), `EDG_CIR_SSH_KEY` (default `~/.ssh/id_rsa`); optional ControlPath socket
  `EDG_CIR_SSH_SOCKET` (the old `EDG_BOX_SOCKET` is ignored); `EDG_CIR_HOSTNAME` (default clang4): checkpoint and record
  stop unless `ssh HOST hostname -s` says so, before any `--delete` sync or copy-back; `EDG_DOCKER_NICE=N`: edgdocker
  runs every container command under `nice -n N` (the gate and record set 10).
- `docker` works directly for matt; the tools run it without `sg docker` (set `EDG_CIR_SG_DOCKER=1` to bring it back).
- Upload from the Mac runs at about 1 MB/s (a full tree took 25 min): never upload `build/`, `tests/runs/` or `.tmp/`; seed a new
  tree on clang4 by copying a built one (`cp -a ~/edg-cir-config/m6r-int ~/edg-cir-<agent>`), then rsync deltas (`-z`).
- `/tmp` on clang4 is tmpfs (RAM): set `TMPDIR` to a directory on disk for image builds and large jobs.
- `edg-docker-test --jobs N` caps the build and edgy jobs; without it a run uses all 172 CPUs (the gate and `edg-cir-record` pass it); the gate's ctest runs lit with `LIT_OPTS=-jN`, from the read-only mount `/lit` (`--lit-dir`, default
  `~/edg-cir-config/llvm-project/llvm/utils/lit`; since M6.1b the step fails if lit did not run).
- Never record goldens or expectations on the Mac; record on clang4 (same cir-env image).
- Mac-only loops: `macos-arm-clang-debug-cir` (writer, aarch64 triple, not authoritative), `cir-format-only` (no LLVM).
- Sync a tree: `rsync -a --checksum --no-times` (what `edg-cir-checkpoint` does); see §7 for why.
- `cir_src/scripts/box.sh ssh|sync|run JOB CMD|chown|test JOB` (`EDG_CIR_HOST`, `EDG_CIR_SSH_KEY`, optional `EDG_CIR_SSH_SOCKET`, `EDG_CIR_JOBS` (default 48; ninja and lit), `EDG_CIR_SG_DOCKER`, `EDG_BOX_TREE`; run names `cir-lib-JOB-pid`)
- cir-security sandbox (M6.1a; `security.md` §3, project.md decision 58; used only in a Mythos window, decision 65: the
  sessions M6.S2, M6.S3 and M6.12): `dev_tools/bin/edg-cir-sandbox` is installed at
  `/home/matt/cir-sec/bin/` (mode 0555; to reinstall, `chmod 755` the directory, copy, `chmod 555`, record the sha256) and is
  the only way the auditor runs anything on clang4. Scratch is `~/cir-sec-scratch/AUDIT/{snap,work,scripts}`; usage in the
  audit snapshot's `overlay/SANDBOX.md`. Seed a snapshot: `git archive` the audited commit, stream it gzipped, compare the
  sha256 on clang4, extract into `AUDIT/snap`, build at `/edg/workspace` in a cir-env container with `--network none`,
  `chmod -R a+rX`. Files a run creates are owned by UID 65534: remove them through a container.
- The Mac-side guard: `~/.claude/hooks/cir-security-guard.py` (fixtures `test_cir_security_guard.py`, log
  `cir-security-guard.log`), run by the cir-security PreToolUse entry of `~/.claude/settings.json` and the agent's
  frontmatter. The clang4 sandbox is open only while `~/.claude/hooks/cir-security-sandbox.enabled` exists: create it after
  the wrapper is reviewed and installed, delete it when the audit ends; outside a Mythos window it never exists. Prove the
  guard with the canaries before each audit.
- `cir_src/test/writer/tools/box.sh ssh|sync|run LOG SCRIPT|wait LOG [N]|fetch REMOTE DIR` (same variables plus `BOX_TREE`; detached via nohup + `~/LOG.exit`; `run` sets `TMPDIR=$HOME/tmp` and `nice -n 10`)
- `cmp_run.sh`, `rt_run.sh`, `cmp_box.sh`, `rt_box.sh` read `BOX_TREE` (default edg-cir-writer)

### Toolchain and images
- Pin: `cir_src/LLVM_REVISION` = `2d6f180e7dbad81db52f5163a34502c1b8058012`. Bump: change it, rebuild, `ninja check-clang-cir`, rebuild images, run the `toolchain` lean gate (+`library` if cir_src changed).
- Image names follow main's namespace `ghcr.io/edgcpp/<name>` (`edgdocker.IMAGE_NAMESPACE`; M6.R). On clang4 the images
  of 2026-11-05 also carry their old `edgcpp/<name>` tags (same IDs), which older scripts use.
- Images on clang4 (built 2026-11-05): `dev-env` is pulled by digest and tagged (`dev-init.py docker` builds no
  image; it needs PATH and PYTHONPATH set to the tree); `llvm-cir` and `cir-env` are built by `build-edg-env`
  (`~/edg-cir-config/build-images.sh`; `EDG_LLVM_CIR_JOBS` caps the LLVM build, 64 jobs took 12 min, cir-env 6 min more).
  `~/edg-cir-config/llvm-work/build` keeps the LLVM build for incremental rebuilds.
- `dev_tools/bin/edg-build-llvm-cir [--check] [--jobs N] <llvm-project> <build> <prefix>`: run inside the llvm-cir image build, or inside dev-env with bind mounts (keeps it incremental). ~27 min on the old 16-thread box; use `--jobs 64`.
- Images `ghcr.io/edgcpp/llvm-cir` (`dev_tools/docker/llvm-cir`) and `ghcr.io/edgcpp/cir-env` (`dev_tools/docker/cir-env`, FROM dev-env, prefix `/edg/llvm-cir`, LLVM bin not on PATH). Tag `:latest` and `:2d6f180e`.
- cir-env EDG base: `bases/docker/cir-env/gcc`. Track the pin as it is; the `release/24.x` move is retired (project.md §2 Retired).
- Library data after an LLVM bump (diff the NOTHROW set; the generator reports exclusions):
  `python3 dev_tools/builtins/generate-libc-builtins.py --clang-builtins-inc /edg/llvm-cir/include/clang/Basic/Builtins.inc --llvm-sha 2d6f180e --attrs-output src/builtin_libc_attrs.h`
  Only unconditional letters U, c, r, n (not e/g: Linux math-errno on); `src/ecil_kind_names.h`: regenerate with `cir_src/test/writer/tools/gen_kind_names.py` when `il_def.h` enums change.

### Builds (all in Docker: `edg-exec --img cir-env -- ...`)
- Library: `cmake -S cir_src --preset linux-cir-relwithdebinfo` -> `build/cir`; also `linux-cir-release`, `linux-cir-asan`. Test hooks are the CMake option `EDG_CIR_TEST_HOOKS`.
- FE: `linux-gcc-debug-cir` (`build/gcc-cir`, ASan, links the library); `linux-gcc-release-cir` (`build/gcc-release-cir`, no ASan: timing and RSS); `linux-gcc-debug-cir-nopoison` (made by `poison`).
- Fresh FE in a scratch tree: rsync `src cmake include_* lib_src util nt_util bases dev_tools CMakeLists.txt CMakePresets.json`, `cmake --preset linux-gcc-release-cir && ninja -C build/gcc-release-cir cpfe-cir` (30 s); link `build/gcc-cir` to it for dev_tools.
- UBSan (M6.1b, L6): preset `linux-cir-ubsan` (`/usr/sbin/clang++` 21 in the cir-env image, from dev-env, `-fsanitize=undefined
  -fno-sanitize-recover=undefined -shared-libsan` plus an rpath, no `vptr`: the pinned LLVM has no RTTI). g++ has no
  libubsan and the pinned clang no compiler-rt. It is a normal preset, so the gate's ctest step runs it (about 1.5 min).
- Fuzzing (M6.1b, L7; not a gate step, M6.10 decides): harness `cir_src/fuzz/` (`fuzz_format.cpp` for the reader and
  validator, `fuzz_asm.cpp`, the stand-alone seeded mutator `fuzz_driver.cpp`; CMake `EDG_CIR_FUZZ`,
  `EDG_CIR_FUZZ_LIBFUZZER`). On clang4 in `~/edg-cir-lib`, detached, `--network none`, `nice -n 10`:
  `cir_src/scripts/box.sh sync`; `EDG_CIR_JOBS=16 cir_src/scripts/box.sh run fz-build bash cir_src/scripts/box_fuzz.sh build`;
  `... run fz-seeds bash cir_src/scripts/box_fuzz.sh seeds` (needs the corpus streams and `build/cir` after a lit run);
  F-format `EDG_CIR_DOCKER_ARGS="--network none" EDG_CIR_JOBS=16 TIMEOUT_MS=2000 cir_src/scripts/box.sh run fz-fmt bash
  cir_src/scripts/box_fuzz.sh format 16 900` (`box_fuzz.sh` reads `TIMEOUT_MS`, the per-input limit in ms, default 20000; the counted M6.1b run used 2000, M6.1c 20000 because a stream at the vtable-group bound costs about 3.5 s; inputs over 10 s are saved as `slow-*` and are not findings) (JOBS x SECONDS / 3600 core-hours); also `box_fuzz.sh format 8 300
  fuzz_asm_driver`, `box_fuzz.sh libfuzzer 300`, F-full `box_fuzz.sh full 12 600` (`edg-cir` under ASan with
  `EDG_CIR_NO_GUARD`; needs `build/cir-asan`). A finding is a file in `.tmp/fuzz/out` (`crash-`, `hang-`, `slow-` or a
  libFuzzer artifact): make it a `bad_*.txt` fixture or a unit test, fix, rerun. F-format cannot see the emitter's
  expansion budget; F-full can. F-full's LLVM/MLIR assertions on validator-accepted streams are M6.10 (operand types).
- Library on clang4 (`~/edg-cir-lib`, cir-env): `cir_src/scripts/box_allpresets.sh` (4 presets with UBSan, + ctest), `box_all.sh [preset]`, `box_lit.sh [-a "--filter=name -v"]`, `box_ninja.sh`; lit comes from `~/edg-cir-config/llvm-project/llvm/utils/lit`.
- `edg-docker-test --non-interactive --posture cir [filter]` builds library + `cpfe-cir` + util tools; `--posture cir-release` uses the release FE.

### Running
- In-process: `eccp --c11 x.c` or `eccp --c++17 x.cpp` (cir-env base; mode flag required, `.cpp` is C without one), or `cpfe-cir --c11 --gen_c_file_name=x.s x.c`.
- Two-process: `cpfe-cir --c++17 --ecil_output=x.ecil x.cpp`, then `edg-cir [-o out] [--emit=cir|cir-lowered|llvm|bc|asm|obj] [-O0..-O3] x.ecil`; `dev_tools/bin/cpfe-cir-2p` does both for the `_2p` config (takes `--cir_opt_level=N` as `-ON` and the last `--cir_max_depth=N` as `--max-depth=N`).
- Nesting limit (M6.1d): `cpfe-cir --cir_max_depth=N`, `edg-cir --max-depth=N`, `ecil-dump --max-depth=N` (N ≥ 1, 0 = no limit; default `ECIL_MAX_DEPTH_DEFAULT`, `edg-cir --print-default-max-depth`); eccp passes `--cir_max_depth=*` to the front end in the cir-env base only (`EDG_CIR_FE_OPTIONS=1`). `edg-cir --stats` prints "max bracket depth N" (the counted pairs: brackets and THROW) and "destroy X ms".
- edg-cir flags: `--verify-each --keep-going --stats --trace --llvm-arg=ARG --triple=T --version`;
  `--lazy-symbols` (list deferred bodies: replayed/dropped); `--eager-bodies` (disable lazy emission; oracle for `lazy-identity`);
  `--no-llvm-passes` (CIR -> LLVM only; `edg-cir-attr-diff` uses it); `--chunk-functions=N` (default 500); `--chunk-threshold=N` (N emitted bodies; 1 forces; 4294967295 never; by default
  the size rule of project.md decision 14: 1,250,000 emitted-body bytes; `--stats` prints a `chunk decision:` line;
  test hook `EDG_CIR_TEST_CHUNK_BYTES`).
- Peak memory: the `peak RSS KiB` line of `edg-cir --stats --emit=asm` (forced: `--chunk-functions=500 --chunk-threshold=1`).
- Inspect: `ecil-dump x.ecil` (validates); `cir_src/test/writer/tools/stackcheck.py`; `edg-cir-ecil-dump` (goldens).
- eccp in a scratch tree: export the `edg-scrape-compiler` variables, `CPFE=$CPFE_CIR`, `EDG_BASE=bases/docker/cir-env/gcc`, `EDG_USE_SYSTEM_HEADERS=1`, then `util/eccp.sh -O2 --g++ file.cpp`.

### Tests and gates (run on the Mac in the repo root; PATH has dev_tools/bin, PYTHONPATH dev_tools/pylibs)
- Per-program timeout is 120 s (edgtest exec default); posture timeout 300 s; the comment at `edg-docker-test:268` still says 60 s (stale).
- Slice: `edg-cir-checkpoint --tree T --lean AREAS --lean-base REF [--detach] [--jobs 48]` (areas checked against `git diff REF` + untracked before any sync; uncovered or empty set refused; `--allow-empty-change-set`, `--no-area-check` need a stated reason)
- Quick: `--quick` (build, smoke, cpp-smoke). Default steps: build identity smoke corpus asm-diff writer-stress cpp-smoke cpp-writer-stress crash-sweep ctest.
- Milestone: `edg-cir-checkpoint --milestone --tree m6r-int --jobs 48 --detach` (about 3.5 h on clang4, perf about 90 min; `--stress-timeout` defaults to 180 s since M6.1d: `edg-cir-stress` sizes its ladders from `--stats` probes to sit just under the cap (CAP-8), checks one just over (CAP+8, the writer's diagnosis) and one at 2×CAP with the limit raised; about 90 s each at a cap of 16,384): every step, `--perf-realworld pinned --perf-levels 0,2 --perf-targets s1` (`edg-cir-gate-evidence --milestone` applies
  these itself; a given option wins), plus the day baselines. The day baseline is the link `day-base/baseline-64`.
- Re-run one step on the same evidence: `--extra '--only STEP --out <evidence dir>'`; resume with `--out`; `--force` re-runs PASSed steps; `--steps-for AREAS` prints the set.
- Direct (on clang4 as matt, no sg): `edg-cir-gate-evidence --tree T --lean AREAS | --milestone | --steps ...`; `--with-cpp`, `--with-m4`, `--smoke-all-pass`, `--allow-status-changes`, `--jobs 48`.
- Time bounds: `--command-timeout` (7200 s default), `--step-timeout STEP=SECONDS`; a timeout kills the process group and stops containers by `edg.job` label (names `cir-config-<tree>-<step>-*` via `EDG_DOCKER_NAME_PREFIX`). `EDG_CIR_STRESS_TIMEOUT`, `EDG_CIR_STRESS_STACK_KB` (256 KB cpp-stress, 8 MB cpp-stress-asan).
- Crash rules: library crash always fails; FE crash excused only if the reference has the same class and no `ecil_*`/`cir_be*` frame (`tests/.edgy/filters/cir-excused-crashes.txt`); kill and timeout always fail.
- Triage files (`tests/.edgy/filters/`): `cir-status-triage.txt`, `cir-opt-triage.txt`, `cir-lazy-triage.txt`, `cir-attr-known.txt`, `cir-documented-gaps.txt`, `cir-eh-probes-skip.txt`, `cir-identity-allowed.txt`; a line for a case that did not regress is stale and fails.
- `cir-attr-known.txt` rows: `category | level | detail [symbol=GLOB] [unit=GLOB] | reason`; category and position may be globs
  (`param*`); a checked row's reason is `accepted, checked YYYY-MM-DD: why`.
- `cir-identity-allowed.txt`: preprocessed-output differences allowed in the `identity` step (an approved ungated change
  that `day` covers); delete the entries when the identity baseline moves past them (M5.1 session 3 deleted the M5.1b
  `lower_name.c` and `macro.c` entries with the move to `identity-m51b`).
- Baselines (clang4, `~/edg-cir-config`; each has `<name>.images.txt` except the raw data). The asm and status
  defaults since M6.2, cut 2026-12-07 from the M6.2 lean gate on tree `860831a631` (`m6r-int/.tmp/gate-asm/lean`,
  `gate-cpp-asm/lean` and `gate-860831a6…/lean/{corpus,cpp-corpus}`): `m62-base-asm` (`--asm-baseline`; 2564
  files; against M6.1d's it adds the object-size folds and the tests that newly compile), `m62-base-cpp-asm`
  (`--cpp-asm-baseline`; 1958) and `m62-base-status` (`c_*`, `cpp_*`; `--status-baseline`,
  `--opt-baseline-status`; C 1710/2561, C++ 1487/1823). Superseded and removed by the user's prune script
  (`.tmp/agent-cir-plan/prune-m62.sh`): `m61d-base-asm`, `m61c-base-cpp-asm`; `m6r-base-status` stays (the M6.R
  status). The others are the defaults since M6.R or M6.1c: `m61c-base-perf.json` (`--perf-baseline`, regression; cut from the M6.1c gate, +4 to +12% library instructions over `m6r-base-perf.json` accepted by the user, decision 62; never skip the perf step), `m5a-base-perf.json`
  (`--perf-targets-baseline`, S1 targets, built from the M5a code); raw data `m6r-base-rss.txt`,
  `m6r-base-chunk-rss.json`, `m6r-base-attr-diff/`; `identity-m61c` (`--identity-baseline`; M6.1c cut it from a
  clean `git archive b822310afb`, the GH #536 cherry-pick, which changed `decls.h`; `identity-m61b` from
  `b1c6c60d7c` is superseded; the step compares each front-end TU's `-E -P` output and `--dump_configuration`; the
  allow-list empty); `day-base/baseline-64` (`edg_x86_64`, `_cp`; the `day` step) and
  `day-base/baseline-32` (`edg_x86_32`, `_32_cp`; the `day32` step, posture `tests/.edgy/postures/day32.json`, by
  hand `edg-docker-test --posture @tests/.edgy/postures/day32.json`), re-taken at the final M6.R tree. The default
  tree is `m6r-int`.
- Cut a baseline set `<p>-base-*` from a gate's evidence (on clang4, in `~/edg-cir-config`, `T=$PWD`, `M=$T/<tree>`,
  `EV=$M/.tmp/<checkpoint>`; refuse to overwrite an existing name): `cp -r $M/.tmp/gate-asm/<checkpoint> $T/<p>-base-asm`;
  the same for `gate-cpp-asm` to `<p>-base-cpp-asm`; `<p>-base-status/` gets `$EV/corpus/edg_x86_64_cir.json` as
  `c_edg_x86_64_cir.json` and each `$EV/cpp-corpus/edg_x86_64_cir*.json` as `cpp_<name>`; `$EV/perf/perf.json`,
  `$EV/rss/log.txt`, `$EV/chunk-rss/curve.json` and `$EV/attr-diff/` become `<p>-base-perf.json`, `-rss.txt`,
  `-chunk-rss.json` and `-attr-diff/` (milestone gates only: lean gates do not run those steps). Then
  `edg-cir-gate-evidence --record-images $T/<name>` for the status, asm, cpp-asm and perf baselines, and change the tool
  defaults. Copy the asm directories before the next checkpoint on the same tree.
- Re-take `day-base` (milestones and rebases; about 4 h): in the gate tree run `edg-docker-test --non-interactive --jobs 48`
  and then the same with `--posture @tests/.edgy/postures/day32.json` (each under `nice -n 10 timeout 14400`, with its own
  `EDG_DOCKER_NAME_PREFIX`); check that each of the four configurations executed about 45492 cases and has 9
  `suite-*.elog` files; copy the two new `tests/runs/<run>` directories into `day-base/tests/runs/`, repoint the links
  `day-base/baseline-64` and `baseline-32`, and run `--record-images` on both.
- `main`-side comparison points (M6.R): `identity-main` (a capture of `main` `cc408045d4`) and
  `day-main/baseline-{64,32}` (runs of main's sources with the CIR tree's test tooling); against them the CIR tree
  differs only by its approved ungated changes. Both, and the M5.1 set (`m51-base-*`, `m51-int`), were pruned after M6.1a
  (gone on 2026-11-12); re-derive them from `main` if a comparison is needed again. Boost headers 1.92.0 in
  `m6r-int/.tmp/boost-inc` (each tree its own `.tmp/boost-inc`). Images: dev-env `1c1cf78d322b` (`:cir-1c1cf78d322b`), llvm-cir `e92da938d7cc`, cir-env
  `cd5c7f63e579`; a comparison against a baseline taken with other images says so (`IMAGES`).
- RSS ceilings (`RSS_CEILINGS_MB`): the C rows are 1.25 times the M5.1 values, except C release inproc and keep at
  1.25 times the M6.R values (inproc 320, keep 430, 2p-edg-cir 290): the host changed since the M5.1
  record (project.md §9).
  asm baseline: `edg-cir-compare-modes @tests/.edgy/filters/cir-c-corpus.txt --types rp,lp -j 12 --save-asm D --in-process-only` (C++: `--cxx @...cir-cpp-corpus.txt`) in a built tree of the baseline commit. Identity: `edg-macro-identity-check configure|capture --binaries|compare` (docstring recipe) at `fee14b0c21`.
  A missing or unusable baseline stops the gate (status 2) unless `--allow-missing-baselines` (refused with
  `--milestone`; otherwise a WARNING banner opens summary.md); `edg-cir-checkpoint --check-baselines` lists what the selected steps need.
- `edg-cir-summary <run>` buckets a run (overall and CIR-specific vs `tests/expectations/edg_x86_64`); `edg-cir-rto-diff --auto [--documented]` attributes status changes.
- Record C++/CIR expectations: `edg-cir-record --tree T ...` (-W on clang4, 100 KB rule, fetch back; `research/test_plumbing.md` §11.3); then `edg-cir-rto-diff --auto`.
- Writer goldens: `tests/tests/cir/writer` (`//script:edg-cir-ecil-dump`, `//require:BACK_END_TYPE 3`); cirgen run tests `tests/tests/cir/cirgen`; ctest/lit `cir_src/test/lit.cfg.py`, `capi_tests`.
- Tools self-test (no box, no Docker): `python3 dev_tools/bin/edg-cir-tools-test [-v]`; on both hosts.
- Feature probes (M6.1a): `tests/tests/cir/features/<section>/` (part of the `cir` suite; one subdirectory per support JSON,
  owned as project.md §7.1); each probe has an -O0 and an -O2 case. The gate step `support-sweep` (area `support`) runs every
  test the rows name and then `make_support.py --check --gate SUPPORT_GATE` (`edg-cir-gate-evidence`; bump `SUPPORT_GATE` at
  each gate). Render and check by hand: `python3 cir_src/doc/support/make_support.py` then
  `PYTHONPATH=dev_tools/pylibs python3 cir_src/doc/support/make_support.py --check --gate M6.x`.
- Prune: `edg-cir-checkpoint --prune N | --prune-only | --prune-evidence`; it keeps trees with a KEEP file, entries under 6 h, and `PROTECTED_TREES` (`day-base`); the default tree is `m6r-int`. A protected tree (or one with a KEEP file) is refused (exit 2) before any sync or
  `build/cir*` wipe: run it as it is with `--no-sync --incremental`, or override with `--allow-protected`
  (`--prune-only` is exempt; `--check-baselines` needs `--no-sync`).

### Harnesses and box scripts (each has a usage header)
- `cir_src/scripts/depth-curves.py` (M6.1d; run/prep/box/render): the nesting-depth curves and the cap table (packed 200 KB
  streams, 5 pinned runs, `--cpuset-cpus`, `nice -n 10`, `--network none`); kinds from `ecil-stress-gen.py`;
  `make_cap_seeds.py` writes one nest per kind at the cap for the fuzzers (`box_fuzz.sh seeds`, `fuzz_full.py --cap-seeds`).
  Rerun at every pin bump (project.md §5).
- `edg-cir-perf` (cachegrind Ir; `--only cxx`, `--stream KIND:N`, `--targets s1`), `edg-cir-rss` (`--generate-cxx-functions N -o big.cpp`, `--fe-build`), `edg-cir-stress`, `edg-cir-writer-stress[ --cxx]`, `edg-cir-compare-modes [--cxx] [--opt-level N]`, `edg-cir-check-isolation`, `edg-cir-poison-check`.
- A quick perf A/B of the library on two real-world units (about 5 minutes; from a built tree on clang4, with its own `.tmp/boost-inc`):
  `edg-exec --img cir-env -- "bash -c 'python3 dev_tools/bin/edg-cir-perf -j 12 --json /edg/workspace/.tmp/DIR/perf.json --units libstdcxx/iostream,boost/circular_buffer --boost-include .tmp/boost-inc --no-clang --only realworld --levels 0'"`.
  `cir_ir` is the cachegrind total of `edg-cir -O0 --emit=asm` on the stream that the release `cpfe-cir` writes through
  `util/eccp.sh -S --c++17 -w` (`EDG_USE_SYSTEM_HEADERS=1`, `EDG_CPFE_DEFAULT_OPTIONS=--ecil_output=x.ecil`); to profile, make the
  stream once that way and run callgrind on `edg-cir`. Reference (million instructions, iostream / circular_buffer): M6.R 466.9 / 486.9,
  M6.1c 518.5 / 543.8 (the two extra walks of `finish_entities`; item L1, which M6.1d did not start: it is in the shelved M6.1e plan).
- Count the real-world units that compile (15 in `dev_tools/cir-realworld/`, C++17; no gate step counts them, and
  `PINNED_UNITS` in `edg-cir-perf` are only the ones measured), as M6.2's gate did (10 of 15): in the gate tree
  `edg-exec --img cir-env -- "python3 dev_tools/bin/edg-cir-perf -j 12 --json .tmp/DIR/rw.json --only realworld --levels 0,2 --boost-include .tmp/boost-inc --no-clang"`;
  a unit that fails prints "CIR cannot compile it (...)" (edg-cir exit status 4). Then run `edg-cir-run-diff` at -O2
  on every unit that compiled before counting it: copy each unit that compiled at -O2 to `.tmp/DIR/units/` with the
  first line `//options: --c++17 -O2 -w -I/edg/workspace/.tmp/boost-inc` and run
  `edg-exec --img cir-env -- "CPLUS_INCLUDE_PATH=/edg/workspace/.tmp/boost-inc python3 dev_tools/bin/edg-cir-run-diff --timeout 120 .tmp/DIR/units/*.cpp"`
  (M6.2's scripts: `.tmp/m6/s7/gate/gate-run.sh` and `s1/s1-rundiff.sh` of the `cir` worktree, until the next tidy).
- CIR-specific corpus failures by reason: a gate's `corpus/edg_x86_64_cir.json` and `cpp-corpus/edg_x86_64_cir.json`
  hold one entry per test (`path`, `bucket`, `message`, `ref_fail`); count `message` over the entries whose `bucket` is
  not `PASS` and whose `ref_fail` is false. At M6.1d: 379 of the 860 C failures and 154 of the 342 C++ ones (inline
  assembly 92 and 15, vector types 88 and 16 plus 15 vector builtin operations, `_Complex` 26 and 6, VLAs 13 and 7;
  messages are cut at 160 characters, so count by substring). The totals and the
  `reference:` line are in `summary-edg_x86_64_cir.txt` beside them; `edg-cir-summary <run> --top 50` buckets a run.
- `edg-cir-abi-diff batch [--vbases]`, `edg-cir-symbols [--also g++]`, `edg-cir-mixed-tu`, `edg-cir-fe-facts`, `edg-cir-run-diff` (g++ execution differential, `-O<N>`), `edg-cir-attr-diff`, `edg-cir-codequality`, `edg-cir-opt-triage`, `edg-cir-lazy-identity`, `edg-cir-chunk-identity`, `edg-cir-chunk-rss`, `edg-cir-chunk-ir`, `edg-cir-names-check`.
- cir_src/scripts: `box_stress.sh cxx_locals:2000 ...` (kinds in `ecil-stress-gen.py`), `box_m4_stress.sh`, `box_attrdiff2.sh TAG`, `box_chunk_identity.sh TAG --sets pinned`, `box_chunk_o2.py DIR 2`, `box_diff.sh`/`box_side.sh`/`box_diff_m4.sh` (clang shape diff), `box_realfe.sh`, `box_runall.py`/`box_corpus.py`/`box_ccorpus.py`, `box_reasons.py`, `cir-compare.py [--cxx]`, `cir-op-compare.py`, `cir-diff-classify.py`, `ecil-m4-stress-gen.py`.
- Writer tools: `stream_sweep.py [--body-hash|--reasons]`, `cg_writer.py`, `gen_perf_tus.py`, `cmp_cxx_box.sh` (`FE_BUILD=gcc-release-cir`), `cmp_cxx_multi_box.sh`, `unit/run_unit.sh`; fixtures `cir_src/test/format/gen_v12_fixtures.py`, `cir_src/test/cirgen/Inputs/gen_eh.py`.

### Debugging variables
- Library: `EDG_CIR_TEE=<file>`, `EDG_CIR_NO_VERIFY=1`, `EDG_CIR_DEBUG_NOTES=1`, `EDG_CIR_NO_GUARD`, `EDG_CIR_WORKER_STACK_MB`, `EDG_CIR_CHUNK_DUMP`.
- Test hooks (only in builds with `EDG_CIR_TEST_HOOKS`): `EDG_CIR_TEST_LAZY_MISS=<sym>` (lazy-missed-edge.test), `EDG_CIR_TEST_CHUNK_FAIL=N` (chunk-failure.test), `EDG_CIR_TEST_CHUNK_BYTES=N` (replaces the default chunk byte threshold; chunk-bytes-hook.test),
  `EDG_CIR_TEST_NO_ALWAYS_INLINE=1` (-O0 as before M5.1b L2: no AlwaysInliner, the old inline-only rule; used to
  attribute asm differences to L2), also `EDG_CIR_TEST_CRASH`, `_CONSUME_CRASH`, `_NO_WORKER`, `_UPSTREAM_LOWERING`.
  edg-exec does not forward `EDG_CIR_TEST_*`: export them inside the container command.
- Writer: `ECIL_GID_STRESS=1` (move and poison the G-id table), `ECIL_CHECK_ALL_NAMES=1` (full late-name check; default samples 2000 + 1 in 16), `edg-cir --stats`, ASan poisons pooled FE regions.

## 2. Lean gates: area → steps

Read from `AREA_STEPS` in `edg-cir-gate-evidence` (about line 470); `build` is added to every area except `tooling`.

| Area | Steps added |
| --- | --- |
| writer | cir-suite corpus cpp-corpus asm-diff cpp-asm-diff modes cpp-modes poison opt-corpus writer-stress cpp-writer-stress symbols mixed-tu support-sweep perf (lean) |
| library | ctest cir-suite corpus cpp-corpus asm-diff cpp-asm-diff opt-corpus modes cpp-modes support-sweep perf (lean) |
| fe-options / linkage | release-smoke / symbols mixed-tu |
| eccp / support | cir-suite corpus cpp-corpus opt-corpus mixed-tu support-sweep / support-sweep |
| tests / tests-triage / tests-crashes | cir-suite corpus cpp-corpus / opt-corpus / crash-sweep |
| tests-smoke / tests-reference | smoke cpp-smoke opt-corpus release-smoke / day day32 |
| tooling / pylibs / twop | tools-test / smoke day day32 / smoke cpp-smoke modes cpp-modes |
| goldens / summary | cir-suite / smoke cpp-smoke cir-suite corpus cpp-corpus |
| toolchain | ctest smoke cpp-smoke cir-suite corpus cpp-corpus opt-corpus asm-diff cpp-asm-diff mixed-tu symbols eh-probes m4-stress cpp-stress crash-sweep perf rss stress release-smoke support-sweep (TOOLCHAIN_SKIPS for the rest) |
| shared-src | identity isolation (M6.2, T2: day and day32 come only with `tests-reference` or `pylibs`; without them a lean gate whose `identity` is not IDENTICAL fails, the allow-list included) |
| lazy / chunk / names / attr / crashes | lazy-identity / chunk-identity chunk-rss slow-below-threshold / names-check / attr-diff codequality / crash-sweep |
| speed / perf / stress | perf rss stress cpp-stress m4-stress crash-sweep / perf / stress cpp-stress m4-stress (M6.2, T3; not in `FULL_PERF_AREAS`) |
Declared, not derived: lazy speed perf stress crashes attr chunk names. The `prebuild.py` scripts map to `tooling` (the IMAGES
check catches a rebuilt image). Since M6.1d (T1) the writer and library areas run `perf` in its lean form (the real-world units
at -O0, 12 rows, about 2 minutes); the full step (about 95 minutes) runs only with `toolchain`, `speed` or `perf`
(`FULL_PERF_AREAS`), and `--skip perf` needs `--skip-reason`. The other expensive steps (crash-sweep rss stress cpp-stress
m4-stress) run at toolchain and milestone gates or when their area is declared; say in the report why a slice cannot affect
them; a slice that needs only the stress ladders declares `stress`, which keeps perf lean. File -> area rules: `AREA_RULES`; an unmapped file fails the check (add a rule). Step lists: `--with-cpp` = CPP_STEPS, `--with-m4` = M4_STEPS, `--milestone` = both.

### Measuring protocol (every timing that decides something)

From the M6.1d plan, whose runner is `cir_src/scripts/depth-curves.py`. Single runs on clang4 move by 2x with the load, so:

- **Runs.** Each point in a container pinned to one physical core (`--cpuset-cpus`, both hyperthreads reserved, chosen among
  idle cores), `nice -n 10`, `ulimit -s 256`, a 24 GiB cap, killed at 600 s. Five runs where the value decides something near
  its bar, one run otherwise (project.md §7.4). Report the minimum and the maximum, the peak RSS and the load. A decision
  uses the minimum.
- **What is timed.** `edg-cir --emit=obj` at -O0 and at -O2. -O0 gates; at -O2 the costs of CIR's own passes gate and LLVM's
  optimizer time is reported (project.md decision 64). `--emit=cir` is reported only.
- **A nest at depth C** is a stream whose maximum counted depth, as `edg-cir --stats` prints it, is exactly C.
- **A packed stream** is 200,000 bytes (±5%) of independent functions, each at the limit under test in its smallest encoding
  (constant conditions, no locals the kind does not need). If one function is larger, the stream is one function.
- **Kinds.** The generator kinds of `cir_src/scripts/ecil-stress-gen.py`, and front-end streams from source (`real_*`); the
  release front end's own time on those is reported beside the library's and is not CIR's to bound.

## 3. Host hygiene and lessons

- Every command is time-bounded (`timeout`, `--step-timeout`, `--command-timeout`). A hang once cost 2 h (ASan symbolizer in a 256 KB stack): bound compilers and programs, not just steps.
- Parallelism at most 64 jobs (gate `--jobs 48`), prefix `nice -n 10`; run `df -h ~` before large jobs (warn under 40 GB); tell the orchestrator before any job over ~10 min of CPU.
- Containers: `docker run --name cir-<agent>-<job>`; record every PID/ID; stop only by exact ID. Never `pkill -f`, `killall`, `docker ps -q | xargs docker stop`, `docker system prune`. Other people's containers share the account.
- Never touch `~/cerastes-m4.5d1`. Scratch goes under the tree's `build/` or `.tmp/` (or `~/edg-cir-<agent>`), never a shared `/tmp` (agents clobbered each other); `/tmp` inside a container is private to one `run`.
- Long jobs: `nohup ... & ; echo $? > exitfile`, detached, then one Monitor/until-loop; never block or poll in the conversation.
- Root-owned files: posture containers leave them in `build/`; remove via a container (`box.sh chown`, or `docker run --rm -v tree:/w ghcr.io/edgcpp/cir-env chown -R $(id -u):$(id -g) /w/build`); no sudo.
- rsync mtime pitfall: `-a`/`--delete` keeps Mac mtimes, so ninja may see "no work" and test old code. Use `--checksum --no-times` or wipe `build/cir*`, `build/gcc-cir`, `build/gcc-release-cir`; `touch` after a revert. Each checkpoint records and compares a tree fingerprint (src, cir_src, dev_tools/bin, tests/.edgy, cmake).
- Disk: each checkpoint tree is 10-15 GB (ENOSPC killed a run once); prune `build/` and `tests/runs/`, keep `.tmp` evidence.
- ASan: quarantine distorts RSS; measure with `linux-gcc-release-cir` or `ASAN_OPTIONS=quarantine_size_mb=0`. LeakSanitizer "Unable to get registers from thread" is ptrace noise; real reports start `ERROR: AddressSanitizer`. Run `linux-cir-asan` ctest for every library change.
- Never import `dev_tools/bin/edg-docker-test` from Python: it runs `main` at import (a real day run); tests use `--dry-run`.
- Mac zsh/BSD: no word splitting of a quoted list, `sed -i ''`, no `timeout`; unquoted globs error (`no matches found`); put nested commands in a script and scp it; `echo =====` fails in zsh (use printf).
- Measure the release FE, not only debug (test-feature pins cost 5.7% FE instructions). CHECKING is TRUE in every build.
- Wait for the implementer's "tree green" before a checkpoint sync; review on a frozen `build/review-snap-*`.
- Check the reference expectation before calling a run failure a miscompile (`rto-diff --auto`); check a count before using it in a decision.
