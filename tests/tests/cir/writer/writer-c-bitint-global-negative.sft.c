//type:fn
//options:--c23 --gcc --diag_error=cir_warning
//require:BACK_END_TYPE 3
/* An integer constant of a _BitInt type (an opaque type: ECIL has no
   integer value of it) is diagnosed by the writer where it would send C_INT, in
   an initializer.  (In an expression such a value is already an operation on
   an unsupported scalar type: see writer-opaque-negative.) */
_BitInt(100) x = 5;
