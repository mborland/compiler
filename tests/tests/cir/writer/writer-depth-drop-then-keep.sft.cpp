//type:fp
//options:--c++17 --cir_max_depth=10
//require:BACK_END_TYPE 3
//script:edg-cir-ecil-dump
// Depth limit (M6.1d): a function that passes the limit is dropped, and the
// functions after it are kept: the counter starts again at 0 for each
// function (no drift).  deep nests 20 blocks (depth 21, over the limit of
// 10); shallow, after and main are under it and are in the stream.  A
// dropped function with external linkage is an error of the library, so
// this is a stream golden, not a run test.
int g(int v) { return v + 1; }

int deep(int x) {
  { { { { { { { { { { { { { { { { { { { { x = g(x); } } } } } } } } } } } } } } } } } } } }
  return x;
}

int shallow(int x) { { x = g(x); } return x; }

int after(int x) {
  if (x) { while (x > 3) { x = x - 1; } }
  return x + 1;
}

int main() { return shallow(1) + after(5); }
