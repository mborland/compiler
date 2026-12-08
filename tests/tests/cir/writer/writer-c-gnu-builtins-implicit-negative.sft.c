//type:fn
//options:--gcc --gnu_version=30300
//require:BACK_END_TYPE 3
/* With an old --gnu_version the front end declares __builtin___clear_cache
   implicitly, returning int (M6.2, X3): BUILTIN clear_cache has no value, so
   the call is diagnosed rather than sent with a result the library would reject
   (writer-c-object-size-implicit-run converts instead, where a value exists). */
void clear(char *a, char *b) { __builtin___clear_cache(a, b); }
