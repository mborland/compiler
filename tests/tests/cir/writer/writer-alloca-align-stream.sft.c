//type:fp
//options:--c11 --gnu_version=140000
//require:BACK_END_TYPE 3
//script:edg-cir-ecil-dump
/* The stream of __builtin_alloca_with_align above 16 bytes (M6.2, A1): the
   size, then CONST_INT of the alignment in bytes (the builtin's operand is in
   bits), then BUILTIN alloca_aligned (id 19, 2 operands) with the result
   type void *.  The largest alignment is 2^28 bytes. */
extern void use(void *);
void a32(unsigned long n) { use(__builtin_alloca_with_align(n, 256)); }
void a64(unsigned long n) { use(__builtin_alloca_with_align(n, 512)); }
void a4096(unsigned long n) { use(__builtin_alloca_with_align(n, 4096 * 8)); }
void amax(unsigned long n) { use(__builtin_alloca_with_align(n, 1UL << 31)); }
void a16(unsigned long n) { use(__builtin_alloca_with_align(n, 128)); }
