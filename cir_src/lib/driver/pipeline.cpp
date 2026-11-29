/*
Part of the EDG Compiler Project, under the Apache License v2.0 with LLVM
Exceptions.
See https://edgcpp.org/LICENSE.txt for license information.
SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
*/

/*
pipeline.cpp -- verify, CIR-to-CIR passes, lowering to LLVM IR, GlobalDCE
(always, also at -O0), optimization and code generation.  Everything here
runs on one worker thread with a large stack (CrashRecoveryContext), inside
an MLIR context with multithreading disabled, so deep verifier/pass
recursion has stack to spare.  A fatal LLVM error or a crash is turned into
EDG_CIR_ERROR_INTERNAL.  Diagnostics are queued and delivered by the caller
after the worker has joined.
*/

#include <algorithm>
#include <condition_variable>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <memory>
#include <new>
#include <mutex>
#include <string>
#include <vector>

#include <pthread.h>
#include <sys/mman.h>
#include <unistd.h>

#include "clang/CIR/CIRToCIRPasses.h"
#include "clang/CIR/Dialect/Builder/CIRBaseBuilder.h"
#include "clang/CIR/Dialect/IR/CIRDialect.h"
#include "clang/CIR/Dialect/Passes.h"
#include "clang/CIR/LowerToLLVM.h"
#include "clang/CIR/Passes.h"
#include "llvm/ADT/DenseMap.h"
#include "llvm/Bitcode/BitcodeWriter.h"
#include "llvm/IR/DiagnosticInfo.h"
#include "llvm/IR/DiagnosticPrinter.h"
#include "llvm/IR/Function.h"
#include "llvm/IR/InstIterator.h"
#include "llvm/IR/Instructions.h"
#include "llvm/IR/LLVMContext.h"
#include "llvm/IR/LegacyPassManager.h"
#include "llvm/IR/Module.h"
#include "llvm/IR/Verifier.h"
#include "llvm/Passes/OptimizationLevel.h"
#include "llvm/Passes/PassBuilder.h"
#include "llvm/Support/CrashRecoveryContext.h"
#include "llvm/Support/ErrorHandling.h"
#include "llvm/Support/raw_ostream.h"
#include "llvm/Transforms/IPO/AlwaysInliner.h"
#include "llvm/Transforms/IPO/GlobalDCE.h"
#include "mlir/IR/Diagnostics.h"
#include "mlir/IR/SymbolTable.h"
#include "mlir/IR/Verifier.h"
#include "mlir/Pass/PassManager.h"
#include "mlir/Target/LLVMIR/Dialect/Builtin/BuiltinToLLVMIRTranslation.h"
#include "mlir/Target/LLVMIR/Dialect/LLVMIR/LLVMToLLVMIRTranslation.h"
#include "mlir/Target/LLVMIR/Dialect/OpenMP/OpenMPToLLVMIRTranslation.h"
#include "mlir/Target/LLVMIR/Export.h"

#include "array_lower.h"
#include "chain_slice.h"
#include "chunk.h"
#include "cir_module.h"
#include "emitter.h"

namespace edg_cir {

namespace {

struct a_fatal_state {
  std::string message;
};  /* a_fatal_state */

#if EDG_CIR_TEST_HOOKS
__attribute__((noinline)) int overflow_the_stack(int depth, int limit)
/*
Recurse until the guard page of the stack is hit (limit is never reached; it
keeps the compiler from seeing an infinite recursion).
*/
{
  volatile char pad[4096];

  pad[0] = static_cast<char>(depth);
  return depth < limit ? overflow_the_stack(depth + 1, limit) + pad[0] : 0;
}  /* overflow_the_stack */
#endif

void fatal_error_handler(void *user_data, const char *reason, bool)
/*
LLVM fatal error handler (process-wide while installed): remember the
message and unwind to the worker's CrashRecoveryContext.
*/
{
  auto *state = static_cast<a_fatal_state *>(user_data);

  state->message = reason;
  if (llvm::CrashRecoveryContext *context =
                                    llvm::CrashRecoveryContext::GetCurrent())
    context->HandleExit(1);
}  /* fatal_error_handler */

class a_stage_timer {
/*
Adds the elapsed time of its scope to one of the session's stage counters
when statistics are requested (no clock is read otherwise).
*/
public:
  a_stage_timer(an_edg_cir_session &owner, uint64_t a_session_stats::*field,
                uint64_t a_session_stats::*peak_field = nullptr)
    : owner_(owner), field_(field), peak_field_(peak_field),
      start_(owner.stats_on ? stats_now_ns() : 0)
    {}
  ~a_stage_timer()
    {
      if (owner_.stats_on) {
        owner_.stats.*field_ += stats_now_ns() - start_;
        if (peak_field_ != nullptr)
          owner_.stats.*peak_field_ = stats_peak_kib();
      }
    }
private:
  an_edg_cir_session       &owner_;
  uint64_t a_session_stats::*field_;
  uint64_t a_session_stats::*peak_field_;   /* Peak RSS after the stage. */
  uint64_t                  start_;
};  /* a_stage_timer */

void llvm_diagnostic(const llvm::DiagnosticInfo *info, void *user_data)
/*
Queue an LLVM diagnostic raised during lowering or code generation.
*/
{
  auto *session = static_cast<an_edg_cir_session *>(user_data);
  std::string text;
  llvm::raw_string_ostream os(text);
  llvm::DiagnosticPrinterRawOStream printer(os);
  an_edg_cir_severity severity = EDG_CIR_SEVERITY_NOTE;

  /* Size and optimization remarks are not diagnostics. */
  if (info->getSeverity() != llvm::DS_Remark) {
    info->print(printer);
    os.flush();
    switch (info->getSeverity()) {
    case llvm::DS_Error:
      severity = EDG_CIR_SEVERITY_ERROR;
      break;
    case llvm::DS_Warning:
      severity = EDG_CIR_SEVERITY_WARNING;
      break;
    default:
      break;
    }
    session->report(severity, edc_llvm, text);
    if (severity == EDG_CIR_SEVERITY_ERROR && session->status == EDG_CIR_OK) {
      session->status = EDG_CIR_ERROR_PIPELINE;
      session->status_message = text;
    }
  }
}  /* llvm_diagnostic */

std::vector<mlir::StringAttr> guard_member_declarations(
    mlir::ModuleOp module)
/*
The CXX ABI lowering of the pin reads the initial value of a global of a
pointer-to-member type without a null check, so an external declaration of
one (`extern int (Z::*m)();`) crashes it.  Give each such declaration the null
constant for the CIR-to-CIR passes; unguard_member_declarations takes it away
again.  Returns the symbols of the guarded globals.
*/
{
  std::vector<mlir::StringAttr> guarded;

  for (mlir::Operation &op : module.getBody()->getOperations()) {
    auto global = mlir::dyn_cast<cir::GlobalOp>(&op);

    if (global && !global.getInitialValue().has_value() &&
        global.getCtorRegion().empty()) {
      mlir::Type type = global.getSymType();

      if (mlir::isa<cir::DataMemberType>(type)) {
        global.setInitialValueAttr(cir::DataMemberAttr::get(
            mlir::cast<cir::DataMemberType>(type)));
        guarded.push_back(global.getSymNameAttr());
      } else if (mlir::isa<cir::MethodType>(type)) {
        global.setInitialValueAttr(cir::MethodAttr::get(
            mlir::cast<cir::MethodType>(type)));
        guarded.push_back(global.getSymNameAttr());
      }
    }
  }
  return guarded;
}  /* guard_member_declarations */

void unguard_member_declarations(mlir::ModuleOp module,
                                 const std::vector<mlir::StringAttr> &guarded)
/*
Make the globals that guard_member_declarations gave a constant declarations
again.
*/
{
  for (mlir::StringAttr name : guarded) {
    if (auto global = module.lookupSymbol<cir::GlobalOp>(name))
      global->removeAttr("initial_value");
  }
}  /* unguard_member_declarations */

std::unique_ptr<llvm::Module> lower_to_llvm_ir(a_cir_module &cm,
                                               mlir::ModuleOp module,
                                               llvm::LLVMContext &context,
                                               bool verify)
/*
cir::direct::lowerDirectlyFromCIRToLLVMIR with the verifiers optional: the
upstream function verifies the module after each of its passes and verifies
the LLVM module (about 17% of the instructions of a compile, 26% of the
lowering stage).  The CIR module was verified before and after the CIR
passes; the per-pass and LLVM verifiers run only for EDG_CIR_FLAG_VERIFY_EACH.
Same pass list, same translation, same module name.
*/
{
  mlir::PassManager pm(&cm.context);
  std::unique_ptr<llvm::Module> result;

  cir::direct::populateCIRToLLVMPasses(pm, /*enableOpenMP=*/false);
  /* MLIR's own debugging options (--mlir-print-ir-after-all,
     --mlir-timing, ...), when the process registered them and got them
     through llvm_args; it fails quietly when they are not registered. */
  (void)mlir::applyPassManagerCLOptions(pm);
  pm.enableVerifier(verify);
  if (mlir::succeeded(pm.run(module))) {
    mlir::registerBuiltinDialectTranslation(cm.context);
    mlir::registerLLVMDialectTranslation(cm.context);
    mlir::registerOpenMPDialectTranslation(cm.context);
    mlir::registerCIRDialectTranslation(cm.context);
    /* P-15: long insertvalue chains are translated in slices (the fold of
       the whole chain is quadratic); the IR is the same either way. */
    std::vector<a_sliced_global> sliced = slice_chains(module);

    for (const a_sliced_global &item : sliced)
      cm.chains_sliced += item.chains.size();

    result = mlir::translateModuleToLLVMIR(
        module, context, module.getName().value_or("CIRToLLVMModule"),
        /*disableVerification=*/!verify);
    if (result && !sliced.empty() && !finish_slices(*result, sliced))
      result.reset();
  }
  return result;
}  /* lower_to_llvm_ir */

void order_always_inline_uses(llvm::Module &module)
/*
Put the call sites of every always_inline function in program order (function
order, then instruction order) in its use list.  The AlwaysInliner takes the
call sites in use-list order, and that order decides where the allocas of the
inlined bodies land; it depends on how the module was made (whole, or merged
from chunks, whose bodies the linker clones in another order), so without this
the output would depend on chunking.
*/
{
  llvm::DenseMap<const llvm::Instruction *, unsigned> position;
  unsigned next = 0;

  for (llvm::Function &fn : module) {
    for (llvm::Instruction &inst : llvm::instructions(fn)) {
      if (auto *call = llvm::dyn_cast<llvm::CallBase>(&inst)) {
        llvm::Function *callee = call->getCalledFunction();

        if (callee != nullptr &&
            callee->hasFnAttribute(llvm::Attribute::AlwaysInline))
          position[call] = next++;
      }
    }
  }
  if (position.empty())
    return;
  auto before = [&](const llvm::Use &left, const llvm::Use &right) {
    auto find = [&](const llvm::Use &use) {
      auto *inst = llvm::dyn_cast<llvm::Instruction>(use.getUser());
      auto found = inst != nullptr ? position.find(inst) : position.end();
      return found != position.end() ? found->second : ~0u;
    };
    return find(left) < find(right);
  };
  for (llvm::Function &fn : module) {
    if (fn.hasFnAttribute(llvm::Attribute::AlwaysInline) && !fn.use_empty())
      fn.sortUseList(before);
  }
}  /* order_always_inline_uses */

void lower_and_emit(an_edg_cir_session &session, mlir::ModuleOp module,
                    llvm::raw_string_ostream &out)
/*
Lower the (CIR-pass-processed) module to LLVM IR, run GlobalDCE and the
optimizer (unless EDG_CIR_FLAG_NO_LLVM_PASSES), and produce the requested
LLVM-level output.  Sets session.status on failure.
*/
{
  a_cir_module &cm = *session.module;
  llvm::LLVMContext llvm_context;
  std::unique_ptr<llvm::Module> lowered;
  bool go = true;

  std::unique_ptr<a_stage_timer> lower_timer(
      new a_stage_timer(session, &a_session_stats::lower_ns,
                        &a_session_stats::rss_lowered_kib));

  llvm_context.setDiagnosticHandlerCallBack(llvm_diagnostic, &session);
#if EDG_CIR_TEST_HOOKS
  /* Test hook: upstream's own lowering function, to compare the output of
     lower_to_llvm_ir with it (lowering-drift.test). */
  if (std::getenv("EDG_CIR_TEST_UPSTREAM_LOWERING") != nullptr)
    lowered = cir::direct::lowerDirectlyFromCIRToLLVMIR(
        module, llvm_context, /*enableOpenMP=*/false);
  else
#endif
  {
    bool verify = (session.flags & EDG_CIR_FLAG_VERIFY_EACH) != 0;
    uint64_t bodies = session.emitter ? session.emitter->emitted_bodies() : 0;
    /* The stream bytes that became code: the reader's offset without the
       bodies that lazy emission dropped. */
    uint64_t consumed = session.reader ? session.reader->offset() : 0;
    uint64_t body_bytes = consumed > session.stats.lazy_dropped_bytes
                              ? consumed - session.stats.lazy_dropped_bytes
                              : 0;
    bool by_bodies = false;
    uint64_t limit = chunk_limit(session, by_bodies);

    session.stats.chunk_decided = true;
    session.stats.chunk_by_bodies = by_bodies;
    session.stats.chunk_body_bytes = body_bytes;
    session.stats.chunk_limit = limit;
    if (chunking_wanted(session, bodies, body_bytes, limit, by_bodies))
      lowered = lower_in_chunks(
          session, module, llvm_context,
          [&](mlir::ModuleOp chunk) {
            return lower_to_llvm_ir(cm, chunk, llvm_context, verify);
          });
    else
      lowered = lower_to_llvm_ir(cm, module, llvm_context, verify);
  }
  if (!lowered) {
    /* (A failed chunk has been diagnosed already.) */
    if (session.status == EDG_CIR_OK)
      session.fail(EDG_CIR_ERROR_PIPELINE, edc_pipeline,
                   "lowering CIR to LLVM IR failed");
    go = false;
  }
  if (go) {
    lowered->setTargetTriple(cm.triple);
    lowered->setDataLayout(cm.layout);
    if ((session.flags & EDG_CIR_FLAG_VERIFY_EACH) &&
        llvm::verifyModule(*lowered, &llvm::errs())) {
      session.fail(EDG_CIR_ERROR_VERIFY, edc_pipeline,
                   "the LLVM verifier rejected the lowered module");
      go = false;
    }
  }
  if (go) {
    llvm::LoopAnalysisManager lam;
    llvm::FunctionAnalysisManager fam;
    llvm::CGSCCAnalysisManager cgam;
    llvm::ModuleAnalysisManager mam;
    llvm::PassBuilder builder(cm.machine.get());
    llvm::ModulePassManager mpm;

    builder.registerModuleAnalyses(mam);
    builder.registerCGSCCAnalyses(cgam);
    builder.registerFunctionAnalyses(fam);
    builder.registerLoopAnalyses(lam);
    builder.crossRegisterProxies(lam, fam, cgam, mam);
    if (session.opt_level <= 0) {
      /* As clang's -O0 pipeline: always_inline functions are inlined (on
         the merged module: with chunked lowering a callee can be in another
         chunk).  The functions that were inlined everywhere and are
         discardable are erased by the pass itself. */
      bool always_inliner = true;

#if EDG_CIR_TEST_HOOKS
      /* Test hook: EDG_CIR_TEST_NO_ALWAYS_INLINE runs -O0 as M5 did, with
         no AlwaysInliner (see also inline_only_keeps_body in lazy.cpp). */
      always_inliner = std::getenv("EDG_CIR_TEST_NO_ALWAYS_INLINE") == nullptr;
#endif
      if (always_inliner) {
        if ((session.flags & EDG_CIR_FLAG_NO_LLVM_PASSES) == 0)
          order_always_inline_uses(*lowered);
        mpm.addPass(
            llvm::AlwaysInlinerPass(/*InsertLifetimeIntrinsics=*/false));
      }
      /* Dead internal functions of streamed regions must go even at -O0. */
      mpm.addPass(llvm::GlobalDCEPass());
    } else {
      llvm::OptimizationLevel level =
          session.opt_level == 1 ? llvm::OptimizationLevel::O1
          : session.opt_level == 2 ? llvm::OptimizationLevel::O2
                                   : llvm::OptimizationLevel::O3;
      mpm = builder.buildPerModuleDefaultPipeline(level);
    }
    /* EDG_CIR_FLAG_NO_LLVM_PASSES: leave the module as lowered (to compare
       the LLVM IR before optimization); code generation is unchanged. */
    if ((session.flags & EDG_CIR_FLAG_NO_LLVM_PASSES) == 0)
      mpm.run(*lowered, mam);
    go = session.status == EDG_CIR_OK;
  }
  lower_timer.reset();
  if (go) {
    a_stage_timer codegen_timer(session, &a_session_stats::codegen_ns);
    switch (session.output_kind) {
    case EDG_CIR_OUTPUT_LLVM_IR: {
      a_stage_timer print_timer(session, &a_session_stats::print_ns);
      lowered->print(out, nullptr);
      out.flush();
      break;
    }
    case EDG_CIR_OUTPUT_LLVM_BC:
      llvm::WriteBitcodeToFile(*lowered, out);
      out.flush();
      break;
    case EDG_CIR_OUTPUT_ASM:
    case EDG_CIR_OUTPUT_OBJECT: {
      llvm::legacy::PassManager codegen;
      llvm::CodeGenFileType kind = session.output_kind == EDG_CIR_OUTPUT_ASM
                                     ? llvm::CodeGenFileType::AssemblyFile
                                     : llvm::CodeGenFileType::ObjectFile;
      llvm::SmallVector<char, 0> buffer;
      llvm::raw_svector_ostream stream(buffer);

      if (cm.machine->addPassesToEmitFile(codegen, stream, nullptr, kind)) {
        session.fail(EDG_CIR_ERROR_PIPELINE, edc_pipeline,
                     "the target cannot emit this output kind");
      } else {
        codegen.run(*lowered);
        session.output.assign(buffer.data(), buffer.size());
      }
      break;
    }
    default:
      break;
    }
  }
}  /* lower_and_emit */

const uint64_t k_simplify_work_limit = 2000000000;   /* See simplify_work. */

uint64_t simplify_work_limit()
/*
The most CIRSimplify work (see simplify_work) for which the pass (-O1 and up)
still runs.  The test hook EDG_CIR_TEST_SIMPLIFY_LIMIT=N (a build with the
test hooks only) changes it: a huge N is the pass always on, the reference of
the corpus comparison, and 0 the pass always off.
*/
{
  uint64_t result = k_simplify_work_limit;

#if EDG_CIR_TEST_HOOKS
  if (const char *text = std::getenv("EDG_CIR_TEST_SIMPLIFY_LIMIT"))
    result = std::strtoull(text, nullptr, 10);
#endif
  return result;
}  /* simplify_work_limit */

uint64_t simplify_work(mlir::ModuleOp module)
/*
An estimate of what CIRSimplify costs: the sum, over every cir.switch,
cir.ternary, cir.select and vector splat of the module, of the square of the
number of operations around it.  CIRSimplify
(clang/lib/CIR/Dialect/Transforms/CIRSimplify.cpp, runOnOperation) hands
exactly these to one greedy driver run whose cost per
listed operation grows with the depth it sits at, and a nest of them is cubic:
25 s at 2,000 nested switches, 33 s for a 200 KB stream of nests of 512, 52 s
for one of 1,024 mixed nests (-O2; M6.1d).  About 2e-8 s per unit measured
(5e-8 at worst).  A few switches in ordinary code, or one at the bottom of a
3,000-rung else-if ladder (9e6), are far below the limit.  Loads are not
counted although the pass's second run (runSimplifyConstantLoad) collects
them: that run is cheap (a nest with a load at every level, real_blocks at
32,768 deep, costs 27 s more at -O2 than at -O0, against 1e13 on this scale;
a load at the bottom of a nest only, nothing).  Non-recursive,
linear in the operations; saturates at 2^63.
*/
{
  struct an_item {
    mlir::Operation *op;
    uint64_t         depth;
  };
  std::vector<an_item> stack;
  uint64_t work = 0;
  const uint64_t cap = uint64_t(1) << 63;

  stack.push_back({module.getOperation(), 0});
  while (!stack.empty()) {
    an_item item = stack.back();

    stack.pop_back();
    if (mlir::isa<cir::SwitchOp, cir::TernaryOp, cir::SelectOp,
                  cir::VecSplatOp>(item.op)) {
      uint64_t square = item.depth > (uint64_t(1) << 31)
                            ? cap : item.depth * item.depth;

      work = work > cap - square ? cap : work + square;
    }
    for (mlir::Region &region : item.op->getRegions()) {
      for (mlir::Block &block : region) {
        for (mlir::Operation &child : block)
          stack.push_back({&child, item.depth + 1});
      }
    }
  }
  return work;
}  /* simplify_work */

void plant_sentinel(mlir::ModuleOp module, bool with_load)
/*
A private function first in the module, with one dead constant (and, with
with_load, a dead load from a new alloca) in its body.  CIRCanonicalize puts
every listed op of the module in ONE list and its greedy driver climbs from
the region of the first one (the first in module order, post-order): a
shallow first op ends the climb at once, so a nest whose first listed op is
its innermost one (4000 nested blocks with one statement only at the
innermost level: 62 s) no longer costs cubic time (M6.1d, SEC-1-5).
CIRSimplify (-O1 and up) does the same with its two lists: the loads
(runSimplifyConstantLoad: a nest of THROWs, each with a cleanup flag it
loads, has its first load innermost: cubic, 2.9 s at 1,024 deep at -O2) and
the first one, of every switch, ternary, select and vector splat (a nest of
do-loops with one switch innermost: 129 s at 4,095 deep, SEC-D3-5).  With
with_load the function also holds a dead load, switch, ternary and select
(the first of each list).
The function is first in the module, so the nests of function bodies and
those of the ctor and dtor regions of globals (a namespace-scope initializer
`bool g = b && (b && ...)`, which is emitted after every function) are all
behind it (R1 finding 1).  The function has no use: remove_sentinels erases
it after the passes, so the module they return is the one they would have
returned.
*/
{
  mlir::MLIRContext *context = module.getContext();
  cir::CIRBaseBuilderTy builder(*context);
  mlir::Location loc = builder.getUnknownLoc();
  auto type = cir::IntType::get(context, 32, true);
  mlir::UnitAttr mark = builder.getUnitAttr();

  /* A name that no symbol of the module has (a stream function or an asm
     label may be called __edg_sentinel: a duplicate would make the passes
     see the sentinel's void() type for the user's calls); remove_sentinels
     finds the function by its attribute. */
  std::string name = "__edg_sentinel";

  while (mlir::SymbolTable::lookupSymbolIn(module, name) != nullptr)
    name += "_";
  builder.setInsertionPointToStart(module.getBody());
  auto function = cir::FuncOp::create(
      builder, loc, name,
      cir::FuncType::get({}, cir::VoidType::get(context)));
  mlir::Block *entry = function.addEntryBlock();

  function.setLinkageAttr(cir::GlobalLinkageKindAttr::get(
      context, cir::GlobalLinkageKind::InternalLinkage));
  function->setAttr("edg.sentinel", mark);
  builder.setInsertionPointToStart(entry);
  if (with_load) {
    mlir::Value slot = builder.createAlloca(
        loc, builder.getPointerTo(type), "edg.sentinel",
        builder.getAlignmentAttr(4));

    cir::LoadOp::create(builder, loc, type, slot);
    {
      /* The structured ops of the first list: dead, and listed first. */
      mlir::Value zero = cir::ConstantOp::create(
          builder, loc, cir::IntAttr::get(type, 0));
      mlir::Value flag = builder.getTrue(loc);

      builder.createSelect(loc, flag, zero, zero);
      cir::TernaryOp::create(
          builder, loc, flag,
          [](mlir::OpBuilder &inner, mlir::Location where) {
            cir::YieldOp::create(inner, where);
          },
          [](mlir::OpBuilder &inner, mlir::Location where) {
            cir::YieldOp::create(inner, where);
          });
      {
        mlir::OpBuilder::InsertionGuard guard(builder);
        auto sw = cir::SwitchOp::create(
            builder, loc, zero,
            [](mlir::OpBuilder &, mlir::Location, mlir::OperationState &) {});

        builder.setInsertionPointToEnd(&sw.getBody().front());
        cir::YieldOp::create(builder, loc);
      }
    }
  }
  cir::ConstantOp::create(builder, loc, cir::IntAttr::get(type, 0));
  cir::ReturnOp::create(builder, loc);
}  /* plant_sentinel */

void remove_sentinels(mlir::ModuleOp module)
/*
Erase the sentinel function if the passes left it (they may have dropped
it).  It has no use: its name was claimed against every symbol of the module
before the passes (plant_sentinel), so no stream symbol refers to it, and no
pass refers to a function nobody calls.  (A use check, symbolKnownUseEmpty,
walks every attribute of the module: 28 M instructions, 3.5% of the library on
a large C++ unit; a reference that a pass did create would be a dangling
symbol and fail the verifier before lowering.)  PIN BUMP: at the pin nothing
calls or merges the sentinel (the passes work on ops, and the constant and
load are alone in their own function); a later pin whose pass pipeline
merges constants or links functions across the module (a region-based greedy
driver with CSE, symbol DCE or inlining of internal functions) must be
re-checked here with the sentinel tests (c-bottom-op-canary,
c-throws-nest-canary, c-global-init-nest-canary, c-sentinel-name-*).
*/
{
  std::vector<cir::FuncOp> found;

  for (auto function : module.getOps<cir::FuncOp>()) {
    if (function->hasAttr("edg.sentinel"))
      found.push_back(function);
  }
  for (cir::FuncOp function : found)
    function->erase();
}  /* remove_sentinels */

void pipeline_body(an_edg_cir_session &session)
/*
Run the stages requested by the session's output kind (the worker thread's
body): verify, textual CIR, CIR-to-CIR passes, then lower_and_emit.
*/
{
  a_cir_module &cm = *session.module;
  mlir::ModuleOp module = cm.module.get();
  mlir::ScopedDiagnosticHandler diagnostics(
      &cm.context, [&session](mlir::Diagnostic &diagnostic) {
        an_edg_cir_severity severity = EDG_CIR_SEVERITY_NOTE;
        switch (diagnostic.getSeverity()) {
        case mlir::DiagnosticSeverity::Error:
          severity = EDG_CIR_SEVERITY_ERROR;
          break;
        case mlir::DiagnosticSeverity::Warning:
          severity = EDG_CIR_SEVERITY_WARNING;
          break;
        default:
          break;
        }
        std::string text = diagnostic.str();
        /* Debug aid: EDG_CIR_DEBUG_NOTES=1 appends the first line of each
           attached note (the verifier puts the offending operation there). */
        if (std::getenv("EDG_CIR_DEBUG_NOTES") != nullptr) {
          for (mlir::Diagnostic &note : diagnostic.getNotes()) {
            std::string line = note.str();
            line = line.substr(0, line.find('\n'));
            text += "\n  note: " + line.substr(0, 400);
          }
        }
        session.report(severity, edc_mlir, text);
        return mlir::success();
      });
  llvm::raw_string_ostream out(session.output);
  bool go = true;

#if EDG_CIR_TEST_HOOKS
  /* Test hooks: prove that a fatal LLVM error or a crash in the worker
     becomes EDG_CIR_ERROR_INTERNAL (see test/driver). */
  if (const char *hook = std::getenv("EDG_CIR_TEST_CRASH"))
    run_test_crash_hook(hook);
#endif

  if (session.stats_on)
    session.stats.rss_emitted_kib = stats_peak_kib();
  if (session.emitter) {
    a_stage_timer timer(session, &a_session_stats::finish_ns,
                        &a_session_stats::rss_finished_kib);
    if (!session.emitter->finish())
      go = false;
  }
  /* A sticky error status (a failure finish recorded and did not return,
     SEC-D2-5) ends the run before the verifier, the passes and the
     lowering: no output is written for it anyway. */
  if (session.status != EDG_CIR_OK)
    go = false;
  /* Test hook: EDG_CIR_NO_VERIFY=1 lets an invalid module be printed.  A
     build without the hooks always verifies. */
#if EDG_CIR_TEST_HOOKS
  bool verify_module = std::getenv("EDG_CIR_NO_VERIFY") == nullptr;
#else
  bool verify_module = true;
#endif
  if (go && verify_module) {
    a_stage_timer timer(session, &a_session_stats::verify_ns,
                        &a_session_stats::rss_verified_kib);
    if (mlir::failed(mlir::verify(module))) {
      session.fail(EDG_CIR_ERROR_VERIFY, edc_pipeline,
                   "the MLIR verifier rejected the module");
      go = false;
    }
  }
  if (go && session.output_kind == EDG_CIR_OUTPUT_NONE)
    go = false;
  if (go && session.output_kind == EDG_CIR_OUTPUT_CIR) {
    a_stage_timer timer(session, &a_session_stats::codegen_ns);
    a_stage_timer print_timer(session, &a_session_stats::print_ns);
    module->print(out);
    out.flush();
    go = false;
  }
  if (go && !(session.flags & EDG_CIR_FLAG_DISABLE_CIR_PASSES)) {
    a_stage_timer timer(session, &a_session_stats::passes_ns,
                        &a_session_stats::rss_passed_kib);
    bool verify_each = (session.flags & EDG_CIR_FLAG_VERIFY_EACH) != 0;
    std::vector<mlir::StringAttr> guarded = guard_member_declarations(module);
    lower_array_ops(module);
    bool simplify = session.opt_level > 0;

    /* CIRSimplify for the whole module or not at all (the pass list is
       upstream's: no per-function run).  What it skips is the CIR-level
       merge of cleanups, switches and ternaries; LLVM's -O2 does the rest. */
    if (simplify) {
      uint64_t work = simplify_work(module);

      if (work > simplify_work_limit() || simplify_work_limit() == 0)
        simplify = false;
      if (session.stats_on)
        session.report(EDG_CIR_SEVERITY_NOTE, edc_stats,
                       "stats: CIRSimplify work estimate " +
                           std::to_string(work) +
                           (simplify ? "" : ": skipped (above the limit)"));
    }
    plant_sentinel(module, simplify);
    bool passed = mlir::succeeded(cir::runCIRToCIRPasses(
            module, cm.context, verify_each, /*enableIdiomRecognizer=*/false,
            /*enableCIRSimplify=*/simplify,
            /*enableLibOpt=*/false, /*libOptOptions=*/"",
            /*enableCallConvLowering=*/true));

    remove_sentinels(module);
    unguard_member_declarations(module, guarded);
    if (!passed) {
      session.fail(EDG_CIR_ERROR_PIPELINE, edc_pipeline,
                   "the CIR-to-CIR passes failed");
      go = false;
    }
  }
  if (go && session.output_kind == EDG_CIR_OUTPUT_CIR_LOWERED) {
    a_stage_timer timer(session, &a_session_stats::codegen_ns);
    a_stage_timer print_timer(session, &a_session_stats::print_ns);
    module->print(out);
    out.flush();
    go = false;
  }
  if (go)
    lower_and_emit(session, module, out);
}  /* pipeline_body */

}  /* anonymous namespace */

#if EDG_CIR_TEST_HOOKS
void run_test_crash_hook(const char *hook)
/*
The test hooks of EDG_CIR_TEST_CRASH (the pipeline) and
EDG_CIR_TEST_CONSUME_CRASH (consuming), see test/driver/capi_tests.cpp:
fatal and usage errors, a signal, an abort, an exit() on the worker (what
the front end's error path does) and a stack overflow.
*/
{
  if (std::strcmp(hook, "fatal") == 0)
    llvm::report_fatal_error("EDG_CIR_TEST hook: fatal");
  else if (std::strcmp(hook, "usage") == 0)
    llvm::reportFatalUsageError("EDG_CIR_TEST hook: usage");
  else if (std::strcmp(hook, "segv") == 0)
    std::raise(SIGSEGV);
  else if (std::strcmp(hook, "abort") == 0)
    std::abort();
  else if (std::strcmp(hook, "exit") == 0)
    std::exit(66);
  else if (std::strcmp(hook, "overflow") == 0)
    (void)overflow_the_stack(0, 0x7fffffff);
}  /* run_test_crash_hook */
#endif

namespace {

std::mutex &guard_mutex()
/*
The one mutex of every guarded section (crash recovery and the fatal error
handler are process-global).
*/
{
  static std::mutex guard;
  return guard;
}  /* guard_mutex */

unsigned crash_recovery_holders = 0;  /* Protected by guard_mutex(). */

thread_local bool on_guard_worker = false;   /* This thread is the worker. */

class an_alt_stack {
/*
The signal stack of a guarded thread.  A stack overflow raises SIGSEGV with
no stack left to run the handler on, so crash recovery needs one (see
make_crash_handlers_use_alt_stack).  The region is mapped with a PROT_NONE
page below it, so that a handler that itself overflows faults instead of
running into other memory (it is not in the heap, and LeakSanitizer does not
track it).  A thread that already has a usable signal stack (the sanitizers
install their own) keeps it: replacing it would lose, or leak, theirs.

A longjmp out of a handler that runs on this stack (the crash recovery
context leaves that way) leaves the kernel's "on stack" state alone on Linux,
where it follows the stack pointer; on Darwin the SS_ONSTACK flag stays set,
and a later SS_DISABLE then fails with EPERM.  This code is Linux-only so
far; remove() ignores the failure, and the cost is the mapping of a thread
that crashed.
*/
public:
  void install()
  {
    static const size_t size = 256u * 1024u;
    stack_t old = {};

    if (sigaltstack(nullptr, &old) == 0 &&
        (old.ss_flags & SS_DISABLE) == 0 && old.ss_sp != nullptr &&
        old.ss_size >= size)
      return;
    size_t page = static_cast<size_t>(sysconf(_SC_PAGESIZE));
    void *map = mmap(nullptr, size + page, PROT_NONE,
                     MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);

    if (map != MAP_FAILED) {
      char *usable = static_cast<char *>(map) + page;
      stack_t alt = {};

      alt.ss_sp = usable;
      alt.ss_size = size;
      alt.ss_flags = 0;
      if (mprotect(usable, size, PROT_READ | PROT_WRITE) == 0 &&
          sigaltstack(&alt, nullptr) == 0) {
        base_ = map;
        length_ = size + page;
      } else {
        munmap(map, size + page);
      }
    }
  }  /* install */

  void remove()
  {
    if (base_ != nullptr) {
      stack_t alt = {};

      alt.ss_flags = SS_DISABLE;
      sigaltstack(&alt, nullptr);
      munmap(base_, length_);
      base_ = nullptr;
    }
  }  /* remove */

private:
  void   *base_ = nullptr;   /* The mapping we made (null: none, or kept
                                the thread's own). */
  size_t  length_ = 0;
};  /* an_alt_stack */

class a_guard_worker {
/*
A thread with a big stack that stays alive between guarded sections: the front
end hands the library one frame at a time, and a thread (with its stack
mapping) per frame cost 25 us each, 3% of a 6000-function translation unit.
The body runs under its own crash recovery context on that thread, as
CrashRecoveryContext::RunSafelyOnThread would run it on a fresh one.

Nothing here waits at process exit: the thread is detached and neither it nor
its state is ever woken or destroyed at exit (a static destructor, an exit()
from the front end's error path or from the worker itself must not block on
it).  The one handle is a leaked heap object (guard_worker), so no destructor
runs: waking the idle worker at exit would let it run its thread-exit work
(tcache flush, arena release, thread_local destructors, about 68K
instructions) in a race with exit(), and under valgrind's serialized threads
the instruction count of a compile then varied by that much from run to run
(the "-j flake" of the slow-below-threshold step).  That is avoided by leaving
the parked thread to the process exit (the state is in static storage that is
never destroyed).  stop() remains for a change of stack size.
*/
public:
  void forget()
  /* After fork(): the child has no worker thread, so the next section starts
     one (the old state is leaked). */
  { state_ = nullptr; }

  bool run(const std::function<void()> &body, unsigned stack_mb)
  {
    bool completed = false;

    bool fallback = false;

#if EDG_CIR_TEST_HOOKS
    /* Test hook: run every section on a thread of its own, as when no
       worker slot is left. */
    fallback = std::getenv("EDG_CIR_TEST_NO_WORKER") != nullptr;
#endif
    if (!fallback && state_ != nullptr && stack_mb_ != stack_mb)
      stop();
    if (!fallback && state_ == nullptr)
      start(stack_mb);
    if (fallback || state_ == nullptr) {
      /* No persistent worker (every slot is used after forks, or
         pthread_create failed): the section runs on a thread of its own,
         with what the worker thread has: the "guarded" flag that keeps the
         guard mutex out of the way of an exit() or a close on it, and a
         signal stack.  If the body crashes, the unwinding by longjmp skips
         the removal of that stack (the mapping is lost with the thread). */
      llvm::CrashRecoveryContext context;
      std::function<void()> wrapped = [&body] {
        an_alt_stack alt;

        on_guard_worker = true;
        alt.install();
        body();
        alt.remove();
        on_guard_worker = false;
      };

      completed = context.RunSafelyOnThread(wrapped,
                                            stack_mb * 1024u * 1024u);
    } else {
      /* The state is used through a local pointer, not through state_, so
         that the wait's predicate never reads a member that stop() clears. */
      a_state *state = state_;
      std::unique_lock<std::mutex> lock(state->mutex);

      state->task = &body;
      ++state->requested;
      state->cv.notify_all();
      state->cv.wait(lock, [state] {
        return state->finished == state->requested;
      });
      state->task = nullptr;
      completed = state->completed;
    }
    return completed;
  }

private:
  struct a_state {
    std::mutex                    mutex;
    std::condition_variable       cv;
    const std::function<void()>  *task = nullptr;
    unsigned long                 requested = 0;   /* Sections handed over. */
    unsigned long                 finished = 0;    /* Sections completed. */
    bool                          stopping = false;
    bool                          completed = false;
    an_alt_stack                  alt;       /* The worker's signal stack. */
  };  /* a_state */

  void start(unsigned stack_mb)
  {
    pthread_attr_t attr;

    if (pthread_attr_init(&attr) == 0) {
      /* The state lives in static storage that is never destroyed: it is
         reachable from a global (no leak report), and nothing runs at exit
         that could wait for the thread.  A slot is used once (the thread
         owns it until the process ends); a few cover a stack size change or
         forks, and after that sections run on a fresh thread each. */
      static const size_t slot_count = 4;
      alignas(a_state) static unsigned char slots[slot_count][sizeof(a_state)];
      static size_t used = 0;
      static bool at_fork_registered = false;
      pthread_t thread;

      if (!at_fork_registered) {
        at_fork_registered = true;
        pthread_atfork(nullptr, nullptr, &a_guard_worker::after_fork);
      }
      if (used < slot_count) {
        a_state *state = new (slots[used++]) a_state;

        pthread_attr_setdetachstate(&attr, PTHREAD_CREATE_DETACHED);
        if (pthread_attr_setstacksize(
                &attr, static_cast<size_t>(stack_mb) * 1024u * 1024u) == 0 &&
            pthread_create(&thread, &attr, &a_guard_worker::entry, state) ==
                0) {
          state_ = state;
          stack_mb_ = stack_mb;
        }
      }
      pthread_attr_destroy(&attr);
    }
  }

  void stop()
  {
    if (state_ != nullptr) {
      std::lock_guard<std::mutex> lock(state_->mutex);

      state_->stopping = true;
      state_->cv.notify_all();
      state_ = nullptr;     /* The thread owns the state from here on. */
    }
  }

  static void after_fork();

  static void *entry(void *state_pointer)
  {
    a_state *state = static_cast<a_state *>(state_pointer);
    std::unique_lock<std::mutex> lock(state->mutex);

    on_guard_worker = true;
    state->alt.install();
    for (;;) {
      state->cv.wait(lock, [state] {
        return state->stopping || state->finished != state->requested;
      });
      if (state->stopping && state->finished == state->requested)
        break;
      const std::function<void()> *task = state->task;

      lock.unlock();
      {
        llvm::CrashRecoveryContext context;

        state->completed = context.RunSafely(*task);
      }
      lock.lock();
      state->finished = state->requested;
      state->cv.notify_all();
    }
    state->alt.remove();
    return nullptr;
  }

  a_state  *state_ = nullptr;
  unsigned  stack_mb_ = 0;
};  /* a_guard_worker */

a_guard_worker &guard_worker()
/*
The one worker of the process (a guarded section holds guard_mutex).  The
handle is leaked on purpose (reachable from this static, so leak checking
stays quiet): its destructor would wake the worker at exit, see a_guard_worker.
*/
{
  static a_guard_worker *worker = new a_guard_worker;

  return *worker;
}  /* guard_worker */

void a_guard_worker::after_fork()
{
  guard_worker().forget();
}  /* a_guard_worker::after_fork */

}  /* anonymous namespace */

namespace {

void make_crash_handlers_use_alt_stack()
/*
LLVM installs its crash-recovery handlers without SA_ONSTACK, so a stack
overflow (SIGSEGV with no stack left to run the handler on) kills the
process instead of reaching the guarded section.  Add the flag to the
handlers that crash recovery has just installed; a thread with a
sigaltstack (the guard worker) then runs them there, and threads without
one are not affected.  Disable() restores the previous handlers whatever
flags these have.

The read-modify-write of each handler is not atomic with respect to the host
program's own threads: one that installs a handler for the same signal
between the read and the write is overwritten.  guard_mutex serializes only
this library's sections, and POSIX has no way to change the flags of an
installed handler in place.
*/
{
  static const int signals[] = {SIGABRT, SIGBUS, SIGFPE, SIGILL, SIGSEGV,
                                SIGTRAP};

  for (int number : signals) {
    struct sigaction action;

    if (sigaction(number, nullptr, &action) == 0 &&
        (action.sa_flags & (SA_ONSTACK | SA_SIGINFO)) == 0 &&
        action.sa_handler != SIG_DFL && action.sa_handler != SIG_IGN) {
      action.sa_flags |= SA_ONSTACK;
      sigaction(number, &action, nullptr);
    }
  }
}  /* make_crash_handlers_use_alt_stack */

void enable_crash_recovery()
/* CrashRecoveryContext::Enable, with the handlers on the alternate stack. */
{
  llvm::CrashRecoveryContext::Enable();
  make_crash_handlers_use_alt_stack();
}  /* enable_crash_recovery */

void take_crash_recovery_hold()
{
  if (crash_recovery_holders++ == 0)
    enable_crash_recovery();
}  /* take_crash_recovery_hold */

void drop_crash_recovery_hold()
{
  if (crash_recovery_holders != 0 && --crash_recovery_holders == 0)
    llvm::CrashRecoveryContext::Disable();
}  /* drop_crash_recovery_hold */

}  /* anonymous namespace */

bool on_guard_worker_thread()
{
  return on_guard_worker;
}  /* on_guard_worker_thread */

void hold_crash_recovery()
/*
Keep LLVM crash recovery enabled until the matching release_crash_recovery.
A session holds it from its first consumed frame to finish, so the signal
handlers are installed once per session and not once per frame.  On the
guard worker the mutex is not taken: the thread that waits for the section
holds it, and the worker is the only thread that can touch the count.
*/
{
  if (on_guard_worker) {
    take_crash_recovery_hold();
  } else {
    std::lock_guard<std::mutex> lock(guard_mutex());

    take_crash_recovery_hold();
  }
}  /* hold_crash_recovery */

void release_crash_recovery()
/*
Drop one hold; the last one restores the previous signal handlers.  Called
on the guard worker (an exit() inside a guarded section runs the static
destructors and atexit handlers on it, and one of them may close the
session), it must not take guard_mutex: the thread that waits for the
section holds it, and waits for the worker.
*/
{
  if (on_guard_worker) {
    drop_crash_recovery_hold();
  } else {
    std::lock_guard<std::mutex> lock(guard_mutex());

    drop_crash_recovery_hold();
  }
}  /* release_crash_recovery */

namespace {

bool run_guarded_here(const std::function<void()> &body, unsigned stack_mb,
                      std::string &message)
/*
Run body under LLVM crash recovery and a fatal-error handler.  Both are
process-global, so one mutex serializes every guarded section of every
session (one active session per process).  Crash recovery stays enabled while
a session holds it (hold_crash_recovery); otherwise it is enabled for this
call only.  stack_mb != 0 runs body on the persistent big-stack worker
(a_guard_worker).  Returns false (and the reason in message) when body
crashed or hit a fatal error.
*/
{
  std::lock_guard<std::mutex> lock(guard_mutex());
  a_fatal_state fatal;
  bool completed;
  bool temporary = crash_recovery_holders == 0;

  if (temporary)
    enable_crash_recovery();
  llvm::install_fatal_error_handler(fatal_error_handler, &fatal);
  {
    llvm::CrashRecoveryContext context;
    completed = stack_mb != 0 ? guard_worker().run(body, stack_mb)
                              : context.RunSafely(body);
  }
  llvm::remove_fatal_error_handler();
  if (temporary)
    llvm::CrashRecoveryContext::Disable();
  message = fatal.message;
  return completed;
}  /* run_guarded_here */

}  /* anonymous namespace */

bool run_guarded(const std::function<void()> &body, unsigned stack_mb,
                 std::string &message)
/*
run_guarded_here, except that a guarded section started from inside the
worker (a callback that calls back into the library) runs on the worker as
it is: the worker is busy with the section that started this one, and the
guard mutex is held by the thread that waits for it.
*/
{
  bool completed;

  if (on_guard_worker) {
    llvm::CrashRecoveryContext inner;

    completed = inner.RunSafely(body);
    message.clear();
  } else {
    completed = run_guarded_here(body, stack_mb, message);
  }
  return completed;
}  /* run_guarded */

an_edg_cir_status run_pipeline(an_edg_cir_session &session)
/*
Run the pipeline on a big-stack worker thread and return the session status.
*/
{
  std::string reason;
  bool completed;

  session.in_worker = true;
  completed = run_guarded([&session] { pipeline_body(session); },
                          static_cast<unsigned>(EDG_CIR_WORKER_STACK_MB),
                          reason);
  session.in_worker = false;
  session.deliver_queue();
  if (!completed) {
    session.poisoned = true;
    session.fail(EDG_CIR_ERROR_INTERNAL, edc_internal,
                 reason.empty()
                     ? "the CIR pipeline crashed (signal)"
                     : "internal error in the CIR pipeline: " + reason);
  } else if (session.status != EDG_CIR_OK && session.status_message.empty()) {
    session.fail(session.status, edc_pipeline, "the CIR pipeline failed");
  }
  return session.status;
}  /* run_pipeline */

}  /* namespace edg_cir */
