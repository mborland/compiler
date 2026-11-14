//type:rp
//options:--c23 --gcc --gnu_version=150000:--c23 --gcc --gnu_version=150000 -O2
//use_system_includes: true
//require:BACK_END_TYPE 3
/* c23.float_types: floating constants of the IEEE interchange and extended
   types (_Float16, _Float32, _Float64, _Float128, _Float32x, _Float64x) are
   translated, in initializers and in function bodies; the bit patterns equal
   gcc's (they were diagnosed, and the function or variable dropped, before
   the half and quad constants were encoded). */
#include <stdio.h>
#include <string.h>

_Float16 h1 = 1.5f16, h2 = 0x1p-24f16, h3 = 65504.0f16, h4 = -2.0f16,
         h5 = 0.1f16;
_Float128 q1 = 2.5f128, q2 = 1.0f128 / 3, q3 = -0.1f128,
          q4 = 0x1.fffffffffffffffffffffffffffp+16383f128;
_Float32 f1 = 2.5f32;
_Float64 d1 = 3.5f64;
_Float32x e1 = 4.5f32x;
_Float64x x1 = 5.5f64x;

static int failures;

static void check16(const char *name, const void *p, unsigned want)
{
  unsigned short have;

  memcpy(&have, p, 2);
  if (have != want) {
    ++failures;
    printf("FAIL %s: %04x, want %04x\n", name, (unsigned)have, want);
  }
}

static void check_bytes(const char *name, const void *p, int size,
                        const char *want)
{
  unsigned char b[16];
  char text[40];
  int i;

  memcpy(b, p, size);
  for (i = 0; i < size; ++i)
    sprintf(text + 2 * i, "%02x", b[size - 1 - i]);
  if (strcmp(text, want) != 0) {
    ++failures;
    printf("FAIL %s: %s, want %s\n", name, text, want);
  }
}

_Float16 half_constant(void) { return 1.5; }

int main(void)
{
  _Float16 hl = 0.3f16;
  _Float128 ql = 7.25f128;

  check16("h1", &h1, 0x3e00);
  check16("h2", &h2, 0x0001);
  check16("h3", &h3, 0x7bff);
  check16("h4", &h4, 0xc000);
  check16("h5", &h5, 0x2e66);
  check16("hl", &hl, 0x34cd);
  check_bytes("q1", &q1, 16, "40004000000000000000000000000000");
  check_bytes("q2", &q2, 16, "3ffd5555555555555555555555555555");
  check_bytes("q3", &q3, 16, "bffb999999999999999999999999999a");
  check_bytes("q4", &q4, 16, "7ffefffffffffffffffffffffffffff0");
  check_bytes("ql", &ql, 16, "4001d000000000000000000000000000");
  check_bytes("f1", &f1, 4, "40200000");
  check_bytes("d1", &d1, 8, "400c000000000000");
  check_bytes("e1", &e1, 8, "4012000000000000");
  check_bytes("x1", &x1, 10, "4001b000000000000000");
  if ((int)(half_constant() * 2) != 3)
    ++failures;
  if (failures == 0)
    puts("c23.float_types constants ok");
  return failures != 0;
}
