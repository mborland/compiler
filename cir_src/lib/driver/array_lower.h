/*
Part of the EDG Compiler Project, under the Apache License v2.0 with LLVM
Exceptions.
See https://edgcpp.org/LICENSE.txt for license information.
SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
*/

/*
Lowering of cir.array.ctor and cir.array.dtor to loops, without the cubic
cost (SEC-1-5, M6.1d).

Upstream's LoweringPreparePass::lowerArrayDtorCtorIntoLoop (the pinned
clang/lib/CIR/Dialect/Transforms/LoweringPrepare.cpp) builds the loop and
CLONES the body of the operation into it, then erases the operation, which
destroys the old body recursively.  For a nest of array constructors (a
default argument that constructs an array, repeated) the clones of the
clones make the time cubic: 146 s at 1,000 levels.

lower_array_ops does the same lowering, operation for operation, but MOVES
the body into the loop (the operations keep their identity, nothing is
copied) and only copies what upstream copies twice: the body of an
cir.array.dtor whose destructor may throw is used for the loop and for the
partial destruction, so one use gets a clone.  The result is the IR that
upstream makes (the oracle: lowered CIR, LLVM IR and assembly byte
identical on both corpora and every cirgen stream, `lowering-drift` style,
with EDG_CIR_TEST_NO_ARRAY_LOWER=1 as the reference), in time linear in
the nesting.  It runs before the upstream CIR passes (their pass list is not
ours: runCIRToCIRPasses builds it) and leaves no array operation for
LoweringPrepare to find.  PIN BUMP: compare this file with
lowerArrayDtorCtorIntoLoop and run the oracle.
*/

#ifndef EDG_CIR_ARRAY_LOWER_H
#define EDG_CIR_ARRAY_LOWER_H

#include "mlir/IR/BuiltinOps.h"

namespace edg_cir {

void lower_array_ops(mlir::ModuleOp module);
/* Lower every cir.array.ctor and cir.array.dtor of the module, innermost
   first. */

}  /* namespace edg_cir */

#endif /* EDG_CIR_ARRAY_LOWER_H */
