//type:rp
//options:--c++17:--c++17 -O2
//use_system_includes: true
//require:BACK_END_TYPE 3
// The values of volatile aggregates that are initialized element by element
// with volatile stores (writer-cxx-volatile-agg), and of static volatile
// objects that keep their static initialization: a function that changes a
// static volatile and is called twice must see its own change the second
// time, not the initial value again.
#include <stdio.h>
#include <new>

struct S { volatile int a; int b; };
struct N { S s; volatile short t[2]; };
struct M {
  volatile int arr[3];
  S s;
  M() : arr{1, 2, 3}, s{4, 5} {}
};

static int calls;
static int next() { return ++calls * 10; }

static int counter_run()
{
  static volatile int counter = 5;
  static volatile int table[2] = { 1, 2 };
  int before = counter + table[1];

  counter = counter + 100;
  table[1] = table[1] + 1;
  return before;
}

int main()
{
  volatile int arr[3] = { 1, 2, 3 };
  S s1 = { 1, 2 };
  volatile S s2 = { 3, 4 };
  S s3 = { next(), 5 };
  N n = { { 6, 7 }, { 8, 9 } };
  M m;
  volatile int (*p)[2] = new volatile int[2][2]{ { 1, 2 }, { 3, 4 } };
  S *q = new S{ 11, 12 };
  int first = counter_run();
  int second = counter_run();
  int total;

  arr[1] = arr[1] + 1;
  s2.a = s2.a + 1;
  total = arr[0] + arr[1] + arr[2] + s1.a + s1.b + s2.a + s2.b + s3.a +
          s3.b + n.s.a + n.s.b + n.t[0] + n.t[1] + m.arr[0] + m.arr[1] +
          m.arr[2] + m.s.a + m.s.b + p[0][0] + p[1][1] + q->a + q->b;
  printf("%d %d %d %d\n", total, first, second, calls);
  delete[] p;
  delete q;
  return total == 0;
}
