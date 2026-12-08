//type:fn
//options:--gcc --gnu_version=100000
//require:BACK_END_TYPE 3
/* A builtin that the front end declares implicitly (an old --gnu_version) can
   be called with operands that the stream cannot carry (M6.2, R1 G2): the
   record's operand count comes from the table ECIL_BUILTINS, and the types of
   the operands that the library checks are checked by the writer, so such a
   call is diagnosed instead of sent as a stream the library rejects.
   __builtin_popcountg with two operands; __builtin_dynamic_object_size with
   an int where a pointer is needed. */
int count(unsigned a, unsigned b) { return __builtin_popcountg(a, b); }
unsigned long size(void) { return __builtin_dynamic_object_size(0, 0); }
