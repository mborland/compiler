//type:rp
//options:--gcc --gnu_version=100000:--gcc --gnu_version=100000 -O2
//use_system_includes: true
//require:BACK_END_TYPE 3
/* With an older --gnu_version the front end declares __builtin_dynamic_object_size
   implicitly, returning int (M6.2): BUILTIN object_size needs a size_t result, so
   the writer sends it and converts to int (the library rejects any other type).
   Unknown is all ones; a known object is its size.  gcc's answer at -O0 and at
   -O2 may differ, so the test prints only that the answer is one of the two. */
#include <stdio.h>

static char buf[16];

int dyn(char *p, int kind)
{
  return kind == 0 ? __builtin_dynamic_object_size(p, 0)
                   : __builtin_dynamic_object_size(p, 2);
}

int main(void)
{
  int a = dyn(buf, 0);
  int b = dyn(buf, 1);

  printf("max %d min %d\n", a == -1 || a == 16, b == 0 || b == 16);
  return 0;
}
