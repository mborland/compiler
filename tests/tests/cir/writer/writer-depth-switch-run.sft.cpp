//type:rp
//options:--c++17 --cir_max_depth=49:--c++17 --cir_max_depth=49 -O2
//use_system_includes: true
//require:BACK_END_TYPE 3
// Depth limit (M6.1d): 24 nested switch statements.  The writer counts the
// brackets of the stream exactly as the library does.  The run test sets
// --cir_max_depth to the depth of this source and must compile and run; its
// negative twin sets it one less and is diagnosed.
#include <stdio.h>
int f(int x) {
  switch (x) { default: switch (x) { default: switch (x) { default: switch (x) { default: switch (x) { default: switch (x) { default: switch (x) { default: switch (x) { default: switch (x) { default: switch (x) { default: switch (x) { default: switch (x) { default: switch (x) { default: switch (x) { default: switch (x) { default: switch (x) { default: switch (x) { default: switch (x) { default: switch (x) { default: switch (x) { default: switch (x) { default: switch (x) { default: switch (x) { default: switch (x) { default: x += 1; } } } } } } } } } } } } } } } } } } } } } } } }
  return x;
}
int main() {
  printf("%d\n", f(1));
  return 0;
}
