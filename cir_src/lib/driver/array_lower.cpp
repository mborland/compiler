/*
Part of the EDG Compiler Project, under the Apache License v2.0 with LLVM
Exceptions.
See https://edgcpp.org/LICENSE.txt for license information.
SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
*/

/*
See array_lower.h.  The loop construction is the code of the pinned
LoweringPrepare.cpp (lowerArrayDtorCtorIntoLoop, LLVM Project, Apache-2.0
WITH LLVM-exception), with the body moved instead of cloned.
*/

#include "array_lower.h"

#include <cstdlib>
#include <vector>

#include "clang/CIR/Dialect/Builder/CIRBaseBuilder.h"
#include "clang/CIR/Dialect/IR/CIRDialect.h"
#include "mlir/IR/IRMapping.h"

namespace edg_cir {

namespace {

void move_body_into(cir::CIRBaseBuilderTy &builder, mlir::Block *source,
                    mlir::Value replacement)
/*
Put the operations of source (but its terminator) at the insertion point of
builder, the block argument replaced by the current element pointer.  The
operations move: nothing is copied.
*/
{
  source->getArgument(0).replaceAllUsesWith(replacement);
  while (!source->empty() && !mlir::isa<cir::YieldOp>(source->front()))
    source->front().moveBefore(builder.getInsertionBlock(),
                               builder.getInsertionPoint());
}  /* move_body_into */

void lower_one(cir::CIRBaseBuilderTy &builder, unsigned size_type_width,
               mlir::Operation *op, mlir::Type element_type,
               mlir::Value addr, mlir::Value num_elements,
               uint64_t array_length, bool is_ctor)
/*
cir.array.ctor or cir.array.dtor into a do-while loop over every element (the
partial destruction of a constructor, or of a destructor that may throw, in
a cleanup scope around it).  The body moves into the loop.
*/
{
  mlir::Location loc = op->getLoc();
  bool is_dynamic = num_elements != nullptr;
  mlir::Value begin, end;

  if (is_dynamic) {
    begin = addr;
    end = cir::PtrStrideOp::create(builder, loc, element_type, begin,
                                   num_elements);
  } else {
    mlir::Value end_offset =
        builder.getUnsignedInt(loc, array_length, size_type_width);

    begin = cir::CastOp::create(builder, loc, element_type,
                                cir::CastKind::array_to_ptrdecay, addr);
    end = cir::PtrStrideOp::create(builder, loc, element_type, begin,
                                   end_offset);
  }

  mlir::Value start = is_ctor ? begin : end;
  mlir::Value stop = is_ctor ? end : begin;
  cir::IfOp if_op;

  if (is_dynamic) {
    mlir::Value guard;

    if (is_ctor) {
      mlir::Value zero = builder.getUnsignedInt(loc, 0, size_type_width);

      guard = cir::CmpOp::create(builder, loc, cir::CmpOpKind::ne,
                                 num_elements, zero);
    } else {
      guard = cir::CmpOp::create(builder, loc, cir::CmpOpKind::ne, start,
                                 stop);
    }
    if_op = cir::IfOp::create(builder, loc, guard, /*withElseRegion=*/false,
                              [&](mlir::OpBuilder &, mlir::Location) {});
    builder.setInsertionPointToStart(&if_op.getThenRegion().front());
  }

  mlir::Value tmp_addr = builder.createAlloca(
      loc, builder.getPointerTo(element_type), "__array_idx",
      builder.getAlignmentAttr(1));

  builder.createStore(loc, start, tmp_addr);

  mlir::Block *body_block = &op->getRegion(0).front();
  mlir::Block *partial_block = nullptr;
  mlir::Region spare;   /* A copy of the body, for the partial destruction. */

  if (auto array_ctor = mlir::dyn_cast<cir::ArrayCtor>(op)) {
    mlir::Region &partial = array_ctor.getPartialDtor();

    if (!partial.empty())
      partial_block = &partial.front();
  } else if (auto array_dtor = mlir::dyn_cast<cir::ArrayDtor>(op)) {
    if (array_dtor.getDtorMayThrow()) {
      /* The body serves twice (the loop and the reverse loop of the
         cleanup): one use gets this copy, made before the body moves. */
      mlir::IRMapping map;

      op->getRegion(0).cloneInto(&spare, map);
      partial_block = &spare.front();
    }
  }

  auto emit_loop = [&]() {
    builder.createDoWhile(
        loc,
        /*condBuilder=*/
        [&](mlir::OpBuilder &, mlir::Location) {
          auto current = cir::LoadOp::create(builder, loc, element_type, tmp_addr);
          auto cmp = cir::CmpOp::create(builder, loc, cir::CmpOpKind::ne,
                                        current, stop);
          builder.createCondition(cmp);
        },
        /*bodyBuilder=*/
        [&](mlir::OpBuilder &, mlir::Location) {
          auto current = cir::LoadOp::create(builder, loc, element_type, tmp_addr);

          if (is_ctor) {
            move_body_into(builder, body_block, current);
            mlir::Value stride = builder.getUnsignedInt(loc, 1,
                                                        size_type_width);
            auto next = cir::PtrStrideOp::create(builder, loc, element_type,
                                                 current, stride);
            builder.createStore(loc, next, tmp_addr);
          } else {
            mlir::Value stride = builder.getSignedInt(loc, -1,
                                                      size_type_width);
            auto previous = cir::PtrStrideOp::create(builder, loc,
                                                     element_type, current,
                                                     stride);
            builder.createStore(loc, previous, tmp_addr);
            move_body_into(builder, body_block, previous);
          }
          cir::YieldOp::create(builder, loc);
        });
  };

  if (partial_block != nullptr) {
    cir::CleanupScopeOp::create(
        builder, loc, cir::CleanupKind::EH,
        /*bodyBuilder=*/
        [&](mlir::OpBuilder &, mlir::Location) {
          emit_loop();
          cir::YieldOp::create(builder, loc);
        },
        /*cleanupBuilder=*/
        [&](mlir::OpBuilder &, mlir::Location) {
          auto cur = cir::LoadOp::create(builder, loc, element_type, tmp_addr);
          auto cmp = cir::CmpOp::create(builder, loc, cir::CmpOpKind::ne, cur,
                                        begin);

          cir::IfOp::create(
              builder, loc, cmp, /*withElseRegion=*/false,
              [&](mlir::OpBuilder &, mlir::Location) {
                builder.createDoWhile(
                    loc,
                    /*condBuilder=*/
                    [&](mlir::OpBuilder &, mlir::Location) {
                      auto el = cir::LoadOp::create(builder, loc, element_type,
                                                    tmp_addr);
                      auto neq = cir::CmpOp::create(
                          builder, loc, cir::CmpOpKind::ne, el, begin);
                      builder.createCondition(neq);
                    },
                    /*bodyBuilder=*/
                    [&](mlir::OpBuilder &, mlir::Location) {
                      auto el = cir::LoadOp::create(builder, loc, element_type,
                                                    tmp_addr);
                      mlir::Value neg_one =
                          builder.getSignedInt(loc, -1, size_type_width);
                      auto prev = cir::PtrStrideOp::create(
                          builder, loc, element_type, el, neg_one);

                      builder.createStore(loc, prev, tmp_addr);
                      move_body_into(builder, partial_block, prev);
                      builder.createYield(loc);
                    });
                cir::YieldOp::create(builder, loc);
              });
          cir::YieldOp::create(builder, loc);
        });
  } else {
    emit_loop();
  }
  if (if_op)
    cir::YieldOp::create(builder, loc);
  op->erase();
}  /* lower_one */

}  /* anonymous namespace */

void lower_array_ops(mlir::ModuleOp module)
/*
Lower the array constructors and destructors of the module, innermost first
(the order of a post-order walk, as LoweringPrepare's).  The size type width
is the module's cir.size_type_width, which create_cir_module (cir_module.cpp,
the HDR_TYPE_ROLE size_t entry) sets from the stream's size_t type; a stream
without that role gets 64, the only pointer width the module accepts (the
x86_64 Linux and 64-bit checks of create_cir_module).
*/
{
  std::vector<mlir::Operation *> ops;
  unsigned size_type_width = 64;

#if EDG_CIR_TEST_HOOKS
  if (std::getenv("EDG_CIR_TEST_NO_ARRAY_LOWER") != nullptr)
    return;
#endif
  if (auto width = module->getAttrOfType<mlir::IntegerAttr>(
          cir::CIRDialect::getSizeTypeWidthAttrName()))
    size_type_width = static_cast<unsigned>(width.getInt());
  module.walk([&](mlir::Operation *op) {
    if (mlir::isa<cir::ArrayCtor, cir::ArrayDtor>(op))
      ops.push_back(op);
  });
  for (mlir::Operation *op : ops) {
    cir::CIRBaseBuilderTy builder(*module.getContext());
    mlir::Type element_type = op->getRegion(0).getArgument(0).getType();

    builder.setInsertionPointAfter(op);
    if (auto ctor = mlir::dyn_cast<cir::ArrayCtor>(op)) {
      if (ctor.getNumElements())
        lower_one(builder, size_type_width, op, element_type, ctor.getAddr(),
                  ctor.getNumElements(), 0, true);
      else
        lower_one(builder, size_type_width, op, element_type, ctor.getAddr(),
                  nullptr,
                  mlir::cast<cir::ArrayType>(
                      ctor.getAddr().getType().getPointee()).getSize(), true);
    } else {
      auto dtor = mlir::cast<cir::ArrayDtor>(op);

      if (dtor.getNumElements())
        lower_one(builder, size_type_width, op, element_type, dtor.getAddr(),
                  dtor.getNumElements(), 0, false);
      else
        lower_one(builder, size_type_width, op, element_type, dtor.getAddr(),
                  nullptr,
                  mlir::cast<cir::ArrayType>(
                      dtor.getAddr().getType().getPointee()).getSize(), false);
    }
  }
}  /* lower_array_ops */

}  /* namespace edg_cir */
