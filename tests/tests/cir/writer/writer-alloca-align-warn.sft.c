//type:fp
//options:--c11 --gnu_version=140000
//require:BACK_END_TYPE 3
//script:edg-cir-ecil-dump
/* __builtin_alloca_with_align with an alignment of 128 bits (16 bytes) or
   less is BUILTIN alloca, whose storage the library aligns to 16 bytes; a
   constant alignment above that, a power of two of bytes, is BUILTIN
   alloca_aligned with CONST_INT of the bytes (M6.2, A1).  One that is not a
   constant is not expressed: the function is dropped with a reason. */
extern void use(void *);
void wide(unsigned long n) { use(__builtin_alloca_with_align(n, 256)); }
void unknown(unsigned long n, unsigned long a) {
  use(__builtin_alloca_with_align(n, a));
}
void narrow(unsigned long n) { use(__builtin_alloca_with_align(n, 128)); }
void narrower(unsigned long n) { use(__builtin_alloca_with_align(n, 8)); }
