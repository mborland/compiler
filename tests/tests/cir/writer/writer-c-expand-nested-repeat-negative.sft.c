//type:fn
//options:--gcc --diag_error=cir_warning
//require:BACK_END_TYPE 3
/* A repeated aggregate is charged every repeat: a range designator that
   repeats an array of 1500 elements 1500 times makes the library describe
   1500 * 1500 = 2,250,000 elements from a stream of a few hundred bytes.  That
   is over half of the budget (2^22 plus 8 per stream byte), so the writer
   diagnoses it.  writer-c-expand-nested-repeat-under has 1400 * 1400. */
int a[1500][1500] = { [0 ... 1499] = { [0 ... 1499] = 1 } };
