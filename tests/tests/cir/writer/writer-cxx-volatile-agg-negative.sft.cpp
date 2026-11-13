//type:fn
//options:--c++17 --diag_error=cir_warning
//require:BACK_END_TYPE 3
// A volatile aggregate with more than 256 volatile elements is not stored
// element by element (P-4, the rest of writer-cxx-volatile-init): the
// initialization keeps INIT_CONST, whose stores are not volatile, and the
// writer warns "does not support" (an error here, with --diag_error; only the
// first one is shown: the stream stops).  The other cases that the walker does
// not cover are in writer-cxx-volatile-agg-residue.
void big() { volatile char buf[1 << 20] = {}; (void)buf; }
