//type:rp
//options:--c99:--c99 -O2
//use_system_includes: true
//require:BACK_END_TYPE 3
/* A chain of exactly 1024 pointer types is accepted (the limit is the library's
   bound on the chain, see writer-c-type-chain-negative): a variable and its use. */
#include <stdio.h>

#define S1 *
#define S2 S1 S1
#define S3 S2 S2
#define S4 S3 S3
#define S5 S4 S4
#define S6 S5 S5
#define S7 S6 S6
#define S8 S7 S7
#define S9 S8 S8
#define S10 S9 S9
#define S11 S10 S10
int S11 deep = 0;

int main(void)
{
  int failures = deep != 0;

  if (failures == 0) puts("type chain ok");
  return failures != 0;
}
