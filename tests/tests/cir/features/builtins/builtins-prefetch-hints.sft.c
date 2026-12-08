//type:rp
//options:--gcc:--gcc -O2
//require:BACK_END_TYPE 3
/* __builtin_prefetch and __builtin___clear_cache (M6.2, ECIL 1.4 ids 22 and
   23): every read and write hint at every locality, with the arguments
   omitted, on a valid address, a null pointer and an address that is not
   mapped (a prefetch never faults), and clear_cache over a buffer and an
   empty range.  They are hints with no effect on the result: the sums
   printed here are the same with any lowering, at -O0 and -O2. */
extern int printf(const char *, ...);

int data[64];
volatile unsigned long unmapped_address = 0x10;

__attribute__((noinline)) static int touch(int *p, int n)
{
  int i;
  int sum = 0;

  for (i = 0; i < n; i++) {
    __builtin_prefetch(&p[i]);
    __builtin_prefetch(&p[i], 0);
    __builtin_prefetch(&p[i], 1);
    __builtin_prefetch(&p[i], 0, 0);
    __builtin_prefetch(&p[i], 0, 1);
    __builtin_prefetch(&p[i], 0, 2);
    __builtin_prefetch(&p[i], 0, 3);
    __builtin_prefetch(&p[i], 1, 0);
    __builtin_prefetch(&p[i], 1, 1);
    __builtin_prefetch(&p[i], 1, 2);
    __builtin_prefetch(&p[i], 1, 3);
    sum += p[i];
  }
  return sum;
}

int main(void)
{
  int i;
  char buffer[128];

  for (i = 0; i < 64; i++)
    data[i] = i * 3;
  printf("sum %d\n", touch(data, 64));
  __builtin_prefetch((void *)0, 0, 3);
  __builtin_prefetch((void *)unmapped_address, 1, 0);
  __builtin_prefetch((const void *)data);
  for (i = 0; i < 128; i++)
    buffer[i] = (char)i;
  __builtin___clear_cache(buffer, buffer + 128);
  __builtin___clear_cache(buffer, buffer);
  __builtin___clear_cache((char *)data, (char *)(data + 64));
  printf("buffer %d %d\n", buffer[0], buffer[127]);
  return 0;
}
