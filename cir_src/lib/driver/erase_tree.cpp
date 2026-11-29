/*
Part of the EDG Compiler Project, under the Apache License v2.0 with LLVM
Exceptions.
See https://edgcpp.org/LICENSE.txt for license information.
SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
*/

/*
erase_tree.cpp -- see erase_tree.h.
*/

#include <vector>

#include "erase_tree.h"

namespace edg_cir {

namespace {

void push_nested_operations(mlir::Operation *an_op,
                            std::vector<mlir::Operation *> &a_stack)
/*
Push the operations directly inside the regions of an_op.
*/
{
  for (mlir::Region &region : an_op->getRegions())
    for (mlir::Block &block : region)
      for (mlir::Operation &nested : block)
        a_stack.push_back(&nested);
}  /* push_nested_operations */

void erase_collected(std::vector<mlir::Operation *> &an_order)
/*
Erase the operations of an_order, which lists every operation after the
operation it is nested in: first drop all their operand and successor
references (none of the operations has a use left), then erase them last to
first, so that nested operations go before the operations that hold them.
*/
{
  for (mlir::Operation *op : an_order) {
    for (mlir::OpOperand &operand : op->getOpOperands())
      operand.drop();
    for (mlir::BlockOperand &successor : op->getBlockOperands())
      successor.drop();
  }
  for (auto it = an_order.rbegin(); it != an_order.rend(); ++it)
    (*it)->erase();
}  /* erase_collected */

}  /* anonymous namespace */

void erase_op_tree(mlir::Operation *an_op)
{
  if (an_op->getNumRegions() == 0) {
    an_op->erase();
  } else {
    std::vector<mlir::Operation *> stack;
    std::vector<mlir::Operation *> order;

    stack.push_back(an_op);
    while (!stack.empty()) {
      mlir::Operation *op = stack.back();

      stack.pop_back();
      order.push_back(op);
      push_nested_operations(op, stack);
    }
    erase_collected(order);
  }
}  /* erase_op_tree */

void erase_region_contents(mlir::Region &a_region)
{
  std::vector<mlir::Operation *> stack;
  std::vector<mlir::Operation *> order;

  for (mlir::Block &block : a_region)
    for (mlir::Operation &op : block)
      stack.push_back(&op);
  while (!stack.empty()) {
    mlir::Operation *op = stack.back();

    stack.pop_back();
    order.push_back(op);
    push_nested_operations(op, stack);
  }
  erase_collected(order);
  /* Every block is empty now, and nothing refers to it. */
  a_region.getBlocks().clear();
}  /* erase_region_contents */

}  /* namespace edg_cir */
