/*
Part of the EDG Compiler Project, under the Apache License v2.0 with LLVM
Exceptions.
See https://edgcpp.org/LICENSE.txt for license information.
SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
*/

/*
Slicing of long insertvalue chains (P-15, M6.1d).

The conversion of an array constant of records that holds a leaf the bulk
path of upstream's lowerConstArrayAttr gives up on (the address of a
function, an address with indices, a pointer to a member function lowered as
{ i64, i64 }, ...) is a chain of insertvalue operations in the initializer
region of the llvm.mlir.global: one per element.  The translation to LLVM IR
folds each link into a new constant aggregate (a copy of all its operands), so
the cost is quadratic in the elements: 265 s for 125,000 function pointers.

slice_chains moves the links of such a global into private helper globals of
a bounded number of elements each (their chains are short) and leaves the
global zero-initialized; after the translation finish_slices builds the final
constant from the elements of the helpers once, sets it as the initializer of
the global and erases the helpers.  Nothing about the constants is
re-implemented: upstream still converts every leaf.  The LLVM IR is the same
as without slicing (the test hook EDG_CIR_TEST_CHAIN_SLICE=N lowers the
threshold to N links so that the cirgen tests prove it).

Covered: every chain of more than the threshold of insertvalue links into
an array in the initializer of a global, wherever the array sits: the whole
value, an outer array of small arrays or records, a member of a record, a row
of a [2][N] array.  The chain's array is replaced by its zero; the path of
indices from the global's value down to it is kept, and finish_slices puts the
rebuilt array back along it with the constant folder (the function the
translation itself uses).  Not covered: a chain whose array is used more than
once, or reaches the value in some other way (a chain below the threshold
costs what it always did).
*/

#ifndef EDG_CIR_CHAIN_SLICE_H
#define EDG_CIR_CHAIN_SLICE_H

#include <cstdint>
#include <string>
#include <vector>

#include "mlir/IR/BuiltinOps.h"

namespace llvm {
class Module;
}

namespace edg_cir {

struct a_sliced_chain {
  std::vector<unsigned>    path;     /* Indices from the global's value to
                                        the array (empty: it is the value). */
  std::vector<std::string> slices;   /* The helper globals, in order. */
  std::vector<uint64_t>    lengths;  /* The element count of each. */
};  /* a_sliced_chain */

struct a_sliced_global {
  std::string                name;     /* The global that was sliced. */
  std::vector<a_sliced_chain> chains;
};  /* a_sliced_global */

std::vector<a_sliced_global> slice_chains(mlir::ModuleOp module);
/* Slice the long chains of the LLVM-dialect module (before translation). */

bool finish_slices(llvm::Module &module,
                   const std::vector<a_sliced_global> &sliced);
/* Build the initializers of the sliced globals and erase the helpers (after
   translation).  False when a helper is not what slice_chains made (not found,
   not private, not an array of its length: nothing is read or erased then) or
   a chain's path does not lead to an array; the caller drops the module. */

}  /* namespace edg_cir */

#endif /* EDG_CIR_CHAIN_SLICE_H */
