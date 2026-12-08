//type:fn
//options:--c11 --gnu_version=140000
//require:BACK_END_TYPE 3
/* The library error for a definition that was dropped because it asks
   __builtin_alloca_with_align for an alignment that the writer cannot send:
   one that is not a constant, one that is not a whole power of two of bytes,
   and one above ECIL_ALLOCA_ALIGN_MAX (2^28 bytes, 2^31 bits).  Alignments of
   up to 128 bits, and the power-of-two ones above, are translated
   (writer-alloca-align-warn). */
extern void use(void *);
void unknown(unsigned long n, unsigned long a) {
  use(__builtin_alloca_with_align(n, a));
}
void odd(unsigned long n) { use(__builtin_alloca_with_align(n, 136)); }
void huge(unsigned long n) { use(__builtin_alloca_with_align(n, 1UL << 32)); }
void ok(unsigned long n) { use(__builtin_alloca_with_align(n, 128)); }
