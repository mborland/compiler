//type:fn
//options:--c99 --diag_error=cir_warning
//require:BACK_END_TYPE 3
/* The library keeps the trailing zeros of an array constant in an int
   (upstream), so a constant of more than 2^31 elements after its last non-zero
   one is not accepted.  The writer diagnoses it (an array that is all zero is
   fine: `char zero[1ull << 33] = {0}` is accepted). */
static char big[(1u << 31) + 2] = { 1 };
char zero[1ull << 33] = { 0 };
int use(void) { return big[0] + zero[5]; }
