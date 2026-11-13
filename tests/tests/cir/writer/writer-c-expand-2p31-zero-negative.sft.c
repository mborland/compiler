//type:fn
//options:--c99 --diag_error=cir_warning
//require:BACK_END_TYPE 3
/* The 2^31 limit counts from the last non-zero element, as the library does
   (writer-c-expand-2p31-array-negative): an explicit zero after it does not
   move the end.  The last listed index here is 1999 (a zero), but the last
   non-zero element is 0, and 2^31 + 1000 - 1 elements follow it. */
static int a[(1u << 31) + 1000] = { 1, [1999] = 0 };
int use(void) { return a[0]; }
