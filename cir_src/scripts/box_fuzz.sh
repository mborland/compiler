#!/bin/bash
# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
# Inside cir-env, from the tree root: the fuzz runs of M6.1b L7 (clang 21 of
# the image: ASan, UBSan, libFuzzer).  See doc/cookbook.md for the host side.
#
#   box_fuzz.sh build            F-format drivers (ASan+UBSan, build/cir-fuzz),
#                                the libFuzzer builds (build/cir-fuzz-lf)
#   box_fuzz.sh seeds            .tmp/fuzz/{seeds,seeds_txt}: the format fixtures
#                                assembled with ecil-asm (and as text) and real
#                                corpus streams of .tmp/meas (see box_collect_streams.py)
#                                and, at the depth cap (make_cap_seeds.py), one nest of
#                                every kind: seeds/cap_*.ecil, seeds_txt/cap_*.txt and
#                                seeds_cap/ (the F-full cap seeds)
#   box_fuzz.sh format JOBS SECONDS [TARGET]
#                                JOBS drivers of fuzz_format_driver (TARGET
#                                fuzz_asm_driver for the assembler), SECONDS
#                                each, seeds 1..JOBS; findings in .tmp/fuzz/out;
#                                prints the exit status of every job
#   box_fuzz.sh libfuzzer SECONDS   one libFuzzer run (-fork=JOBS not used)
#   box_fuzz.sh full JOBS SECONDS   F-full: edg-cir --emit=cir on mutated small
#                                streams (scripts/fuzz_full.py), build/cir-asan
# Core-hours = JOBS x SECONDS / 3600.
cmd=$1; shift
F=build/cir-fuzz
export ASAN_OPTIONS=abort_on_error=1:detect_leaks=1:allocator_may_return_null=0:max_allocation_size_mb=2048:hard_rss_limit_mb=6144:symbolize=1
export UBSAN_OPTIONS=abort_on_error=1:print_stacktrace=1
case "$cmd" in
build)
  RT=/usr/lib/clang/21/lib/x86_64-redhat-linux-gnu
  SAN="-fsanitize=address,undefined -fno-sanitize-recover=undefined -fno-sanitize=vptr -fno-omit-frame-pointer -O1 -g"
  cmake -S cir_src -B build/cir-fuzz -G Ninja -DEDG_CIR_FORMAT_ONLY=ON \
    -DEDG_CIR_FUZZ=ON -DEDG_CIR_BUILD_TESTS=OFF -DCMAKE_BUILD_TYPE=RelWithDebInfo \
    -DCMAKE_CXX_COMPILER=/usr/sbin/clang++ "-DCMAKE_CXX_FLAGS=$SAN" >/dev/null &&
  cmake -S cir_src -B build/cir-fuzz-lf -G Ninja -DEDG_CIR_FORMAT_ONLY=ON \
    -DEDG_CIR_FUZZ=ON -DEDG_CIR_FUZZ_LIBFUZZER=ON -DEDG_CIR_BUILD_TESTS=OFF \
    -DCMAKE_BUILD_TYPE=RelWithDebInfo -DCMAKE_CXX_COMPILER=/usr/sbin/clang++ \
    "-DCMAKE_CXX_FLAGS=$SAN -fsanitize=fuzzer-no-link" >/dev/null &&
  ninja -C build/cir-fuzz -j"${EDG_CIR_JOBS:-16}" fuzz_format_driver fuzz_asm_driver ecil-asm &&
  ninja -C build/cir-fuzz-lf -j"${EDG_CIR_JOBS:-16}" fuzz_format_lf fuzz_asm_lf
  ;;
seeds)
  rm -rf .tmp/fuzz/seeds .tmp/fuzz/seeds_txt; mkdir -p .tmp/fuzz/seeds .tmp/fuzz/seeds_txt .tmp/fuzz/out
  n=0
  for f in cir_src/test/format/fixtures/*.txt; do
    b=$(basename $f .txt)
    cp $f .tmp/fuzz/seeds_txt/$b.txt
    if $F/tools/ecil-asm/ecil-asm $f -o .tmp/fuzz/seeds/fx_$b.ecil 2>/dev/null; then n=$((n+1)); fi
  done
  echo "fixtures assembled: $n"
  # one nest of every kind at the default depth limit (D4); the limit is the
  # library's, never written here
  cap=$(build/cir/bin/edg-cir --print-default-max-depth)
  python3 cir_src/scripts/make_cap_seeds.py --asm $F/tools/ecil-asm/ecil-asm --edg-cir build/cir/bin/edg-cir --cap $cap \
    --out-bin .tmp/fuzz/seeds_cap --out-txt .tmp/fuzz/seeds_txt && cp .tmp/fuzz/seeds_cap/*.ecil .tmp/fuzz/seeds/
  # real streams: up to 400 of at most 100 KB, spread over both corpora
  for k in c cxx; do
    ls -S -r .tmp/meas/$k/*.ecil 2>/dev/null | awk 'NR%5==0' | head -200 |
      while read s; do [ $(stat -c %s "$s") -le 102400 ] && cp "$s" .tmp/fuzz/seeds/real_${k}_$(basename $s); done
  done
  ls .tmp/fuzz/seeds | wc -l
  # F-full seeds: small real streams, and the streams of the lit tests of
  # cir_src/test/cirgen (build/cir must have run lit once)
  rm -rf .tmp/fuzz/seeds_full; mkdir -p .tmp/fuzz/seeds_full
  for k in c cxx; do
    ls .tmp/meas/$k/*.ecil 2>/dev/null | awk 'NR%6==0' | head -150 |
      while read s; do [ $(stat -c %s "$s") -le 24576 ] && cp "$s" .tmp/fuzz/seeds_full/real_${k}_$(basename $s); done
  done
  for s in build/cir/test/lit/cirgen/Output/*.test.tmp.ecil; do
    [ -f "$s" ] && [ $(stat -c %s "$s") -le 24576 ] && cp "$s" .tmp/fuzz/seeds_full/lit_$(basename $s)
  done
  ls .tmp/fuzz/seeds_full | wc -l
  ;;
format)
  jobs=$1; secs=$2; tgt=${3:-fuzz_format_driver}
  sd=.tmp/fuzz/seeds; [ "$tgt" = fuzz_asm_driver ] && sd=.tmp/fuzz/seeds_txt
  mkdir -p .tmp/fuzz/out; pids=""
  for i in $(seq 1 $jobs); do
    ( $F/fuzz/$tgt -seeds=$sd -out=.tmp/fuzz/out -seed=$((i + ${SEED_BASE:-0})) -seconds=$secs \
        -timeout_ms=${TIMEOUT_MS:-20000} -max_len=${MAX_LEN:-262144} > .tmp/fuzz/job$i.log 2>&1; echo $? > .tmp/fuzz/job$i.rc ) &
    pids="$pids $!"
  done
  wait $pids
  echo "job exit statuses: $(cat .tmp/fuzz/job*.rc | sort | uniq -c | tr '\n' ' ')"
  ls .tmp/fuzz/out | wc -l
  ;;
libfuzzer)
  secs=$1; mkdir -p .tmp/fuzz/lfcorpus .tmp/fuzz/out
  cp .tmp/fuzz/seeds/* .tmp/fuzz/lfcorpus/
  build/cir-fuzz-lf/fuzz/fuzz_format_lf -max_total_time=$secs -timeout=20 -rss_limit_mb=4096 \
    -artifact_prefix=.tmp/fuzz/out/ .tmp/fuzz/lfcorpus
  ;;
full)
  python3 cir_src/scripts/fuzz_full.py "$@" --cap-seeds .tmp/fuzz/seeds_cap
  ;;
*) echo "usage: box_fuzz.sh build|seeds|format|libfuzzer|full ..." >&2; exit 2 ;;
esac
