//type:fn
//options:--c++17 --gnu_version=150000 --g++ --diag_error=cir_warning --cir_max_depth=48
//require:BACK_END_TYPE 3
// Depth limit (M6.1d): 24 nested switch statements.  The writer counts the
// brackets of the stream exactly as the library does.  The run test sets
// --cir_max_depth to the depth of this source and must compile and run; its
// negative twin sets it one less and is diagnosed.
int f(int x) {
  switch (x) { default: switch (x) { default: switch (x) { default: switch (x) { default: switch (x) { default: switch (x) { default: switch (x) { default: switch (x) { default: switch (x) { default: switch (x) { default: switch (x) { default: switch (x) { default: switch (x) { default: switch (x) { default: switch (x) { default: switch (x) { default: switch (x) { default: switch (x) { default: switch (x) { default: switch (x) { default: switch (x) { default: switch (x) { default: switch (x) { default: switch (x) { default: x += 1; } } } } } } } } } } } } } } } } } } } } } } } }
  return x;
}
int use() { return f(1); }
