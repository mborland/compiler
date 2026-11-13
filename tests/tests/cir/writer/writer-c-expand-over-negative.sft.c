//type:fn
//options:--c99 --diag_error=cir_warning
//require:BACK_END_TYPE 3
/* The library limits the array elements that the constants of one stream
   make it materialize (a budget of 2^22 elements plus 8 per stream byte; a
   constant that passes it is a format error).  The writer diagnoses a constant
   that passes half of the budget instead of sending it, so valid source such
   as a huge sparse initializer ends as a front end diagnostic.  Here the
   first array alone is over, and the charge is cumulative: a1 and a2
   together are exactly 2^21 elements (accepted), a3 passes it (diagnosed). */
int huge[1 << 26] = { [(1 << 26) - 1] = 1 };
int a1[1 << 20] = { [(1 << 20) - 1] = 1 };
int a2[1 << 20] = { [(1 << 20) - 1] = 1 };
int a3[1 << 20] = { [(1 << 20) - 1] = 1 };
