//type:fp
//options:--c11 --gnu_version=140000
//require:BACK_END_TYPE 3
//script:edg-cir-ecil-dump
/* Long address chains through the address walk (M6.2, SEC-I1-4): &p->a[i1].a[i2]
   ... .c[ik] with 6, 8 and 10 subscripts is sent, whatever the depth.  The walk
   keeps at most 8 operands that are values of one address (ADDR_MAX_HEADS) and
   falls back to the plain walk (which gives the unknown constant) if a chain
   needs more; in C and C++ every array subscript is on a decayed pointer, so
   the walk meets the nested address once per level and the bound cannot be
   reached from source: this test shows that deep chains are neither a stack
   overflow nor unknown. */
typedef unsigned long size_t;
struct L10 { char c[2]; };
struct L9 { struct L10 a[2]; char c[2]; };
struct L8 { struct L9 a[2]; char c[2]; };
struct L7 { struct L8 a[2]; char c[2]; };
struct L6 { struct L7 a[2]; char c[2]; };
struct L5 { struct L6 a[2]; char c[2]; };
struct L4 { struct L5 a[2]; char c[2]; };
struct L3 { struct L4 a[2]; char c[2]; };
struct L2 { struct L3 a[2]; char c[2]; };
struct L1 { struct L2 a[2]; char c[2]; };
size_t h6(struct L1 *p, long i1, long i2, long i3, long i4, long i5, long i6)
{
  return __builtin_object_size(&p->a[i1].a[i2].a[i3].a[i4].a[i5].c[i6], 0);
}
size_t h8(struct L1 *p, long i1, long i2, long i3, long i4, long i5, long i6, long i7, long i8)
{
  return __builtin_object_size(&p->a[i1].a[i2].a[i3].a[i4].a[i5].a[i6].a[i7].c[i8], 0);
}
size_t h10(struct L1 *p, long i1, long i2, long i3, long i4, long i5, long i6, long i7, long i8, long i9, long i10)
{
  return __builtin_object_size(&p->a[i1].a[i2].a[i3].a[i4].a[i5].a[i6].a[i7].a[i8].a[i9].c[i10], 0);
}
