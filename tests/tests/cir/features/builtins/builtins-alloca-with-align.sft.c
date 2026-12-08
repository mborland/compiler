//type:rp
//options:--gcc:--gcc -O2
//require:BACK_END_TYPE 3
/* __builtin_alloca_with_align(size, bits): up to 128 bits (16 bytes) the
   library's alloca is already aligned to 16; above that (M6.2, ECIL 1.4) the
   call is the aligned alloca, with 256 bits (32 bytes), 512 (64 bytes) and
   32768 (4,096 bytes) here.  The test checks the addresses and uses the
   memory at -O0 and -O2. */
typedef __SIZE_TYPE__ size_t;

__attribute__((noinline)) static int fill(size_t n, int salt)
{
  unsigned char *p = __builtin_alloca_with_align(n, 128);
  unsigned char *q = __builtin_alloca_with_align(n + 3, 64);
  unsigned char *r = __builtin_alloca_with_align(1, 8);
  unsigned char *a32 = __builtin_alloca_with_align(n, 256);
  unsigned char *a64 = __builtin_alloca_with_align(n + 1, 512);
  unsigned char *a4k = __builtin_alloca_with_align(n + 2, 32768);
  size_t i;
  int sum = 0;

  for (i = 0; i < n; i++)
    p[i] = (unsigned char)(i + salt);
  for (i = 0; i < n; i++)
    sum += p[i];
  q[0] = 5;
  r[0] = 9;
  for (i = 0; i < n; i++)
    a32[i] = (unsigned char)(i + 1);
  a64[n] = 3;
  a4k[n + 1] = 4;
  if (((size_t)p & 15) != 0 || ((size_t)q & 7) != 0)
    return -1;
  if (((size_t)a32 & 31) != 0)
    return -2;
  if (((size_t)a64 & 63) != 0)
    return -3;
  if (((size_t)a4k & 4095) != 0)
    return -4;
  if (a32[n - 1] != (unsigned char)n || a64[n] != 3 || a4k[n + 1] != 4)
    return -5;
  return sum + q[0] + r[0];
}

int main(void)
{
  int failures = 0;

  if (fill(10, 1) != 55 + 14)
    failures |= 1;
  if (fill(100, 0) != 4950 + 14)
    failures |= 2;
  return failures;
}
