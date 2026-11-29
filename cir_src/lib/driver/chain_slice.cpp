/*
Part of the EDG Compiler Project, under the Apache License v2.0 with LLVM
Exceptions.
See https://edgcpp.org/LICENSE.txt for license information.
SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
*/

/* See chain_slice.h. */

#include "chain_slice.h"

#include <algorithm>
#include <cstdlib>
#include <map>
#include <set>
#include <string>

#include "llvm/ADT/DenseMap.h"
#include "llvm/ADT/DenseSet.h"
#include "llvm/IR/ConstantFold.h"
#include "llvm/IR/Constants.h"
#include "llvm/IR/DerivedTypes.h"
#include "llvm/IR/GlobalVariable.h"
#include "llvm/IR/Module.h"
#include "mlir/Dialect/LLVMIR/LLVMDialect.h"
#include "mlir/Dialect/LLVMIR/LLVMTypes.h"
#include "mlir/IR/Builders.h"
#include "mlir/IR/IRMapping.h"
#include "mlir/IR/SymbolTable.h"
#include "mlir/Interfaces/SideEffectInterfaces.h"

namespace edg_cir {

namespace {

const uint64_t k_default_threshold = 4096;  /* Links before slicing. */
const uint64_t k_slice_size = 1024;         /* Elements per helper global. */

uint64_t threshold()
/*
The number of links above which a chain is sliced.  The test hook
EDG_CIR_TEST_CHAIN_SLICE=N (a build with the test hooks only) lowers it so
that small streams take the path.
*/
{
  uint64_t result = k_default_threshold;

#if EDG_CIR_TEST_HOOKS
  if (const char *text = std::getenv("EDG_CIR_TEST_CHAIN_SLICE"))
    result = std::strtoull(text, nullptr, 10);
#endif
  return result;
}  /* threshold */

uint64_t slice_size()
/* Elements per helper global (the test hook shrinks it with the threshold). */
{
  uint64_t result = k_slice_size;

#if EDG_CIR_TEST_HOOKS
  if (const char *text = std::getenv("EDG_CIR_TEST_CHAIN_SLICE"))
    result = std::max<uint64_t>(std::strtoull(text, nullptr, 10), 1);
#endif
  return result;
}  /* slice_size */

struct a_found {
  std::vector<mlir::LLVM::InsertValueOp> links;  /* In order. */
  mlir::LLVM::LLVMArrayType              type;
  bool                                   from_zero = false;
  mlir::Value                            end;    /* The last link's result. */
  std::vector<unsigned>                  path;   /* Root to the array. */
};  /* a_found */

bool is_array_link(mlir::Operation *op, mlir::LLVM::LLVMArrayType &type)
/* An insertvalue of one element into an array (not a record). */
{
  auto link = mlir::dyn_cast<mlir::LLVM::InsertValueOp>(op);
  bool result = false;

  if (link && link.getPosition().size() == 1) {
    type = mlir::dyn_cast<mlir::LLVM::LLVMArrayType>(link.getRes().getType());
    result = static_cast<bool>(type);
  }
  return result;
}  /* is_array_link */

bool trace_path(mlir::Value value, std::vector<unsigned> &path)
/*
The indices from the value of the initializer (its return operand) down to
value: every use must be the only one, and an insertvalue of value as the
inserted element adds a level, one that takes it as the container (the parent
aggregate being built) none.  False when the value reaches the result in
another way.
*/
{
  std::vector<std::vector<unsigned>> levels;  /* Innermost first. */
  bool ok = true;
  bool done = false;

  while (ok && !done) {
    if (!value.hasOneUse()) {
      ok = false;
    } else {
      mlir::Operation *user = *value.getUsers().begin();

      if (mlir::isa<mlir::LLVM::ReturnOp>(user)) {
        done = true;
      } else if (auto insert = mlir::dyn_cast<mlir::LLVM::InsertValueOp>(
                     user)) {
        if (insert.getValue() == value && insert.getContainer() != value) {
          std::vector<unsigned> level;

          for (int64_t index : insert.getPosition()) {
            if (index < 0)
              ok = false;
            level.push_back(static_cast<unsigned>(index));
          }
          levels.push_back(level);
          value = insert.getRes();
        } else if (insert.getContainer() == value) {
          value = insert.getRes();
        } else {
          ok = false;
        }
      } else {
        ok = false;
      }
    }
  }
  path.clear();
  if (ok) {
    for (auto level = levels.rbegin(); level != levels.rend(); ++level)
      path.insert(path.end(), level->begin(), level->end());
  }
  return ok;
}  /* trace_path */

void find_chains(mlir::LLVM::GlobalOp global, uint64_t limit,
                 std::vector<a_found> &found)
/*
The chains of more than limit links in the initializer of global: each link
is an insertvalue into an array whose container is the previous link (the
first one's the undef of the array type, or its zero when the array has
trailing zeros) and every intermediate value is used once; the last link is
not itself the container of another link.
*/
{
  mlir::Block *block = global.getInitializerBlock();

  if (block == nullptr)
    return;
  for (mlir::Operation &op : *block) {
    mlir::LLVM::LLVMArrayType type;

    if (!is_array_link(&op, type))
      continue;

    auto link = mlir::cast<mlir::LLVM::InsertValueOp>(op);
    mlir::Value result = link.getRes();
    mlir::LLVM::LLVMArrayType next_type;

    /* Not the end of a chain when its only use is another link. */
    if (result.hasOneUse() &&
        is_array_link(*result.getUsers().begin(), next_type) &&
        mlir::cast<mlir::LLVM::InsertValueOp>(*result.getUsers().begin())
                .getContainer() == result)
      continue;

    a_found item;
    mlir::Value current = result;

    item.type = type;
    item.end = result;
    for (;;) {
      auto step = current.getDefiningOp<mlir::LLVM::InsertValueOp>();

      if (!step || !is_array_link(step, next_type) ||
          current.getType() != type || !current.hasOneUse())
        break;
      item.links.push_back(step);
      current = step.getContainer();
    }
    if (item.links.size() > limit && current.hasOneUse() &&
        current.getType() == type &&
        (current.getDefiningOp<mlir::LLVM::UndefOp>() ||
         current.getDefiningOp<mlir::LLVM::ZeroOp>()) &&
        trace_path(item.end, item.path)) {
      bool in_range = true;

      item.from_zero = current.getDefiningOp<mlir::LLVM::ZeroOp>() != nullptr;
      std::reverse(item.links.begin(), item.links.end());
      for (mlir::LLVM::InsertValueOp step : item.links) {
        if (step.getPosition()[0] < 0 ||
            static_cast<uint64_t>(step.getPosition()[0]) >=
                type.getNumElements())
          in_range = false;
      }
      if (in_range)
        found.push_back(std::move(item));
    }
  }
}  /* find_chains */

void collect_defs(mlir::Value value, llvm::DenseSet<mlir::Operation *> &seen,
                  std::vector<mlir::Operation *> &order)
/*
The operations that define value, transitively, each once, with the
definitions of an operation before it (non-recursive).
*/
{
  struct a_item {
    mlir::Operation *op;
    bool             expanded;
  };
  std::vector<a_item> stack;

  if (mlir::Operation *def = value.getDefiningOp())
    stack.push_back({def, false});
  while (!stack.empty()) {
    a_item item = stack.back();

    stack.pop_back();
    if (item.expanded) {
      order.push_back(item.op);
    } else if (seen.insert(item.op).second) {
      stack.push_back({item.op, true});
      for (mlir::Value operand : item.op->getOperands()) {
        mlir::Operation *def = operand.getDefiningOp();

        if (def != nullptr && !seen.count(def))
          stack.push_back({def, false});
      }
    }
  }
}  /* collect_defs */

}  /* anonymous namespace */

std::vector<a_sliced_global> slice_chains(mlir::ModuleOp module)
/*
Slice every chain of more than threshold() links.  The links of the position
range [k * size, (k + 1) * size) go, in their order, to the k-th helper global
of that many elements; the chain's array becomes its zero in the initializer
(a chain that starts from the zero of the array, with trailing zeros, makes
helpers that start from their zero too).  A helper's name is claimed against
every symbol of the module (a stream global or an asm label may be named
"__edg_slice.x"): finish_slices finds the helpers again by these names, so a
name must be the helper's alone.
*/
{
  std::vector<a_sliced_global> result;
  uint64_t limit = threshold();
  uint64_t size = slice_size();
  mlir::OpBuilder builder(module.getContext());
  std::vector<mlir::LLVM::GlobalOp> globals;
  std::set<std::string> taken;      /* every symbol name of the module. */

  for (auto global : module.getBody()->getOps<mlir::LLVM::GlobalOp>())
    globals.push_back(global);
  for (mlir::Operation &op : *module.getBody()) {
    if (auto symbol = op.getAttrOfType<mlir::StringAttr>(
            mlir::SymbolTable::getSymbolAttrName()))
      taken.insert(symbol.getValue().str());
  }
  for (mlir::LLVM::GlobalOp global : globals) {
    std::vector<a_found> found;
    a_sliced_global item;
    unsigned chain_number = 0;

    find_chains(global, limit, found);
    /* A chain inside an element of another chain goes along with that
       chain's slice (its own path would conflict with the outer one). */
    {
      llvm::DenseSet<mlir::Operation *> inside;
      std::vector<mlir::Operation *> order;
      std::vector<a_found> outermost;

      for (const a_found &chain : found) {
        for (mlir::LLVM::InsertValueOp link : chain.links)
          collect_defs(link.getValue(), inside, order);
      }
      for (a_found &chain : found) {
        if (!inside.count(chain.end.getDefiningOp()))
          outermost.push_back(std::move(chain));
      }
      found = std::move(outermost);
    }
    if (found.empty())
      continue;
    item.name = global.getSymName().str();
    for (a_found &chain : found) {
      a_sliced_chain sliced;
      uint64_t total = chain.type.getNumElements();
      uint64_t count = (total + size - 1) / size;
      std::vector<std::vector<mlir::LLVM::InsertValueOp>> groups(count);
      mlir::Type element_type = chain.type.getElementType();

      sliced.path = chain.path;
      for (mlir::LLVM::InsertValueOp link : chain.links)
        groups[link.getPosition()[0] / size].push_back(link);
      for (uint64_t k = 0; k < count; ++k) {
        uint64_t base = k * size;
        uint64_t length = std::min<uint64_t>(size, total - base);
        std::string name = "__edg_slice." + item.name + "." +
                           std::to_string(chain_number) + "." +
                           std::to_string(k);

        while (!taken.insert(name).second)
          name += "_";
        auto slice_type = mlir::LLVM::LLVMArrayType::get(
            module.getContext(), element_type, static_cast<unsigned>(length));

        builder.setInsertionPointToEnd(module.getBody());
        auto helper = mlir::LLVM::GlobalOp::create(
            builder, global.getLoc(), slice_type, /*isConstant=*/false,
            mlir::LLVM::Linkage::Private, name, mlir::Attribute());
        mlir::Block *block =
            builder.createBlock(&helper.getInitializerRegion());
        mlir::IRMapping mapping;
        llvm::DenseSet<mlir::Operation *> seen;
        mlir::Value previous;

        builder.setInsertionPointToStart(block);
        previous = chain.from_zero
            ? mlir::Value(mlir::LLVM::ZeroOp::create(
                  builder, global.getLoc(), slice_type))
            : mlir::Value(mlir::LLVM::UndefOp::create(
                  builder, global.getLoc(), slice_type));
        for (mlir::LLVM::InsertValueOp link : groups[k]) {
          std::vector<mlir::Operation *> defs;
          mlir::Value value = link.getValue();

          collect_defs(value, seen, defs);
          for (mlir::Operation *def : defs)
            builder.clone(*def, mapping);
          previous = mlir::LLVM::InsertValueOp::create(
              builder, link.getLoc(), previous,
              mapping.lookupOrDefault(value),
              llvm::ArrayRef<int64_t>{link.getPosition()[0] -
                                      static_cast<int64_t>(base)});
        }
        mlir::LLVM::ReturnOp::create(builder, global.getLoc(), previous);
        sliced.slices.push_back(name);
        sliced.lengths.push_back(length);
      }
      /* The array of the initializer becomes its zero. */
      builder.setInsertionPointAfterValue(chain.end);
      mlir::Value zero = mlir::LLVM::ZeroOp::create(builder, global.getLoc(),
                                                    chain.type);
      chain.end.replaceAllUsesWith(zero);
      item.chains.push_back(std::move(sliced));
      ++chain_number;
    }
    /* The chains' operations are dead now: erase them (and what only they
       used), last operation first. */
    {
      mlir::Block *block = global.getInitializerBlock();
      std::vector<mlir::Operation *> ops;

      for (mlir::Operation &op : *block)
        ops.push_back(&op);
      for (auto it = ops.rbegin(); it != ops.rend(); ++it) {
        if (!mlir::isa<mlir::LLVM::ReturnOp>(*it) &&
            mlir::isOpTriviallyDead(*it))
          (*it)->erase();
      }
    }
    result.push_back(std::move(item));
  }
  return result;
}  /* slice_chains */

namespace {

bool helpers_are_ours(llvm::Module &module,
                      const std::vector<a_sliced_global> &sliced)
/*
True when every helper that slice_chains made is in the module as it made it:
a private global with an initializer, of an array type of the recorded
length.  A global of the stream that is not one of them is never read or
erased (SEC-D3-4: the names are claimed to be unique, and this is the check).
*/
{
  bool ok = true;

  for (const a_sliced_global &item : sliced) {
    for (const a_sliced_chain &chain : item.chains) {
      for (size_t k = 0; k < chain.slices.size(); ++k) {
        llvm::GlobalVariable *helper = module.getNamedGlobal(chain.slices[k]);
        llvm::ArrayType *type = helper == nullptr
            ? nullptr : llvm::dyn_cast<llvm::ArrayType>(helper->getValueType());

        if (type == nullptr || !helper->hasPrivateLinkage() ||
            !helper->hasInitializer() ||
            type->getNumElements() != chain.lengths[k])
          ok = false;
      }
    }
  }
  return ok;
}  /* helpers_are_ours */

}  /* anonymous namespace */

bool finish_slices(llvm::Module &module,
                   const std::vector<a_sliced_global> &sliced)
/*
Put the chains back: for every sliced global, each chain's array is built from
the elements of its helpers' constants and replaces the zero at the chain's
path (the constant folder rebuilds the aggregates above it), and the helpers
are erased.  A global that lost its initializer in the translation (external
weak) keeps none.  False, with the helpers untouched, when one is not what
slice_chains made (helpers_are_ours), or when the path of a chain does not
lead to an array of the global's initializer; the caller drops the module.
*/
{
  bool ok = helpers_are_ours(module, sliced);

  for (size_t at = 0; ok && at < sliced.size(); ++at) {
    const a_sliced_global &item = sliced[at];
    llvm::GlobalVariable *global = module.getNamedGlobal(item.name);
    std::vector<llvm::GlobalVariable *> helpers;

    if (global != nullptr && global->hasInitializer()) {
      llvm::Constant *root = global->getInitializer();

      for (size_t c = 0; ok && c < item.chains.size(); ++c) {
        const a_sliced_chain &chain = item.chains[c];
        std::vector<llvm::Constant *> parents;   /* root, then each level. */
        llvm::Constant *child = nullptr;
        std::vector<llvm::Constant *> elements;
        llvm::ArrayType *array_type = nullptr;

        parents.push_back(root);
        for (size_t level = 0; ok && level < chain.path.size(); ++level) {
          llvm::Constant *element =
              parents.back()->getAggregateElement(chain.path[level]);

          if (element == nullptr)
            ok = false;
          else
            parents.push_back(element);
        }
        /* The array type: that of the zero it replaces. */
        if (ok)
          array_type = llvm::dyn_cast<llvm::ArrayType>(
              parents.back()->getType());
        if (array_type == nullptr)
          ok = false;
        if (!ok)
          continue;
        for (const std::string &name : chain.slices) {
          llvm::GlobalVariable *helper = module.getNamedGlobal(name);
          llvm::Constant *init = helper->getInitializer();
          auto *helper_type = llvm::cast<llvm::ArrayType>(init->getType());

          helpers.push_back(helper);
          for (uint64_t k = 0; k < helper_type->getNumElements(); ++k)
            elements.push_back(init->getAggregateElement(
                static_cast<unsigned>(k)));
        }
        child = llvm::ConstantArray::get(array_type, elements);
        for (size_t level = chain.path.size(); level > 0; --level) {
          unsigned index = chain.path[level - 1];

          child = llvm::ConstantFoldInsertValueInstruction(
              parents[level - 1], child, llvm::ArrayRef<unsigned>(&index, 1));
        }
        root = child;
      }
      if (ok)
        global->setInitializer(root);
    } else {
      for (const a_sliced_chain &chain : item.chains) {
        for (const std::string &name : chain.slices)
          helpers.push_back(module.getNamedGlobal(name));
      }
    }
    for (llvm::GlobalVariable *helper : helpers) {
      /* The constant of the helper goes with it (the translation does the
         same for the aggregates it leaves dangling). */
      llvm::Constant *init = helper->getInitializer();

      helper->eraseFromParent();
      if (init->user_empty() && llvm::isa<llvm::ConstantAggregate>(init))
        init->destroyConstant();
    }
  }
  return ok;
}  /* finish_slices */

}  /* namespace edg_cir */
