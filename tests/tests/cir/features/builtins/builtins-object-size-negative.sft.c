//type:fn
//options:--gcc --diag_error=cir_warning
//require:BACK_END_TYPE 3
//script:edg-cir-ecil-dump
/* __builtin_object_size whose kind is not a constant 0 to 3: the back end
   has no operation for it, so the call is diagnosed and the function dropped
   (a constant kind, through parentheses and casts, is sent as BUILTIN
   object_size). */
typedef __SIZE_TYPE__ size_t;
size_t object_size(char *p, int kind) { return __builtin_object_size(p, kind); }
