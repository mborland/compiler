//type:rp
//options:--gcc --gnu_version=100000:--gcc --gnu_version=100000 -O2
//use_system_includes: true
//require:BACK_END_TYPE 3
/* The unknown answer of __builtin_dynamic_object_size (a pointer read through
   a pointer, which gcc never evaluates for its size: M6.2, G1) with an older
   --gnu_version, where the front end declares the builtin implicitly returning
   int: the all-ones constant is made in size_t and converted to int (the
   library rejects a constant that does not fit the call's type, and the whole
   translation unit with it). */
#include <stdio.h>

static char buf[8];

int unknown(char **q)
{
  return __builtin_dynamic_object_size(*q, 0);
}

int main(void)
{
  char *p = buf;

  printf("%d\n", unknown(&p));
  return 0;
}
