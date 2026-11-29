/*
Part of the EDG Compiler Project, under the Apache License v2.0 with LLVM
Exceptions.
See https://edgcpp.org/LICENSE.txt for license information.
SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
*/

/*
erase_tree.h -- non-recursive, linear-time destruction of operation trees
(M6.1d, D2).

Operation::erase on an operation that holds nested regions recurses once per
level of nesting (~Operation, ~Region, ~Block) and, worse, every level calls
Region::dropAllReferences over its whole subtree first (~Region and
Block::clear), so the cost is quadratic in the nesting depth: 57 s for a
module of 16,384 nested for loops.  These functions drop the operand and
successor references of every operation of the tree with an explicit work
list, then erase the operations innermost first, so that every region is
empty (and its destructor trivial) when its operation goes.  The result is
the same destroyed operations, in time linear in the size of the tree and
with no use of the caller's stack.  They may run on any thread (the guard
worker, or the caller's own: nothing recurses).
*/

#ifndef EDG_CIR_ERASE_TREE_H
#define EDG_CIR_ERASE_TREE_H 1

#include "mlir/IR/Operation.h"
#include "mlir/IR/Region.h"

namespace edg_cir {

void erase_op_tree(mlir::Operation *an_op);
/*
Erase an_op, as Operation::erase does (an_op leaves its block if it is in one,
and must have no remaining uses outside its own tree), and everything nested
in it.
*/

void erase_region_contents(mlir::Region &a_region);
/*
Erase every operation and block of a_region, leaving it with no blocks.  Uses
of values defined in the region by operations of the region (even across
blocks) are dropped first.
*/

}  /* namespace edg_cir */

#endif /* EDG_CIR_ERASE_TREE_H */
