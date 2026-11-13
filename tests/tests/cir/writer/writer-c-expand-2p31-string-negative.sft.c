//type:fn
//options:--c99 --diag_error=cir_warning
//require:BACK_END_TYPE 3
/* The same limit for the string form: a string constant (C_STRING) for an
   array of more than 2^31 elements counted from its last non-zero character
   is diagnosed by the writer (a string whose zero tail is at most 2^31 - 1
   elements is accepted). */
static char s[(1u << 31) + 10] = "abc";
int use(void) { return s[1]; }
