//type:fn
//options:--c11 --gnu_version=140000
//require:BACK_END_TYPE 3
/* The library error for a definition that was dropped because the kind of
   __builtin_object_size is not a constant 0 to 3 (M6.2, O1): the writer
   cannot decide between the unknown constant and the query.  The others are
   translated (writer-c-object-size-stream). */
typedef unsigned long size_t;
size_t variable(char *p, int k) { return __builtin_object_size(p, k); }
size_t large(char *p) { return __builtin_object_size(p, 4); }
size_t dyn_variable(char *p, int k) {
  return __builtin_dynamic_object_size(p, k);
}
