# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
# lit configuration of the cir_src tests (the tools come from the build tree).
import os
import lit.formats

config.name = "edg-cir"
config.test_format = lit.formats.ShTest(execute_external=False)
config.suffixes = [".test"]
config.test_source_root = os.path.join(config.edg_cir_source_dir, "test")
config.excludes = ["format", "writer", "driver", "Inputs"]
config.test_exec_root = os.path.join(config.edg_cir_binary_dir, "test", "lit")

# The test hooks (EDG_CIR_TEST_HOOKS) are compiled into the library only in
# the presets that ask for them; the tests that drive one say
# `REQUIRES: test-hooks`, so that a build without them skips them instead of
# failing or passing vacuously.
if config.edg_cir_test_hooks.upper() in ("ON", "1", "TRUE", "YES"):
    config.available_features.add("test-hooks")

bin_dir = os.path.join(config.edg_cir_binary_dir, "bin")
tool_dir = os.path.join(config.edg_cir_binary_dir, "tools")
llvm_bin = os.path.join(config.edg_llvm_cir_prefix, "bin")

config.substitutions.append(("%ecil-asm", os.path.join(
    config.edg_cir_binary_dir, "tools", "ecil-asm", "ecil-asm")))
config.substitutions.append(("%ecil-dump", os.path.join(
    config.edg_cir_binary_dir, "tools", "ecil-dump", "ecil-dump")))
config.substitutions.append(("%edg-cir", os.path.join(bin_dir, "edg-cir")))
config.substitutions.append(("%FileCheck", os.path.join(llvm_bin, "FileCheck")))
config.substitutions.append(("%not", os.path.join(llvm_bin, "not")))
# The slicing oracle (P-15, M6.1d): EDG_CIR_TEST_CHAIN_SLICE=N makes the
# library slice insertvalue chains of more than N links (test hooks only), so
# the whole suite runs through the slicing path: `EDG_CIR_TEST_CHAIN_SLICE=1
# ctest -R lit`.
for name in ("EDG_CIR_TEST_CHAIN_SLICE", "EDG_CIR_TEST_ZERO_TAIL_MIN",
             "EDG_CIR_TEST_NO_ARRAY_LOWER", "EDG_CIR_TEST_NO_OVERALIGN",
             "EDG_CIR_TEST_SIMPLIFY_LIMIT"):
    if name in os.environ:
        config.environment[name] = os.environ[name]
config.environment["LD_LIBRARY_PATH"] = os.path.join(
    config.edg_cir_binary_dir, "lib")
config.substitutions.append(("%clang", os.path.join(llvm_bin, "clang")))
config.substitutions.append(("%rtlibdir", os.path.join(
    config.edg_cir_binary_dir, "lib")))
config.substitutions.append(("%python", "python3"))
config.substitutions.append(("%scripts", os.path.join(
    config.edg_cir_source_dir, "scripts")))
