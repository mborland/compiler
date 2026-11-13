//type:rp
//options:--c++17:--c++17 -O2
//use_system_includes: true
//require:BACK_END_TYPE 3
// The other two places that copy an array of class objects (P-5, after the
// member initializers of writer-cxx-array-copy-run): the capture of an array by
// a lambda (`[arr]`), and the structured binding of an array (`auto [a, b] =
// arr;`, and with std::move, which moves the elements).  Each element of the new
// array is constructed from the element of the source at the same index; a
// throw at an index above zero destroys the elements already built (for the
// capture also when a later capture throws).  std::string arrays and a
// two-dimensional array for both.  The output is compared with g++.
#include <stdio.h>
#include <string>
#include <utility>

static int live;
static int copies;
static int moves;
static int throw_at = -1;

struct E {
  int v;
  E() : v(0) { ++live; }
  explicit E(int x) : v(x) { ++live; }
  E(const E &o) : v(o.v + 100)
  {
    if (copies == throw_at) throw 7;
    ++copies;
    ++live;
  }
  E(E &&o) : v(o.v + 1000) { ++moves; ++live; }
  ~E() { --live; }
};

static int bind_copy(E (&arr)[3])
{
  auto [a, b, c] = arr;
  return a.v * 10000 + b.v * 100 + c.v;
}

static int bind_move(E (&arr)[3])
{
  auto [a, b, c] = std::move(arr);
  return a.v + b.v + c.v;
}

static int bind_2d(E (&arr)[2][3])
{
  auto [x, y] = arr;
  return x[0].v + x[2].v + y[0].v + y[2].v;
}

static int capture_copy(E (&arr)[3])
{
  auto f = [arr] { return arr[0].v * 10000 + arr[1].v * 100 + arr[2].v; };
  return f();
}

static int capture_2d(E (&arr)[2][3])
{
  auto f = [arr] { return arr[0][0].v + arr[0][2].v + arr[1][0].v +
                          arr[1][2].v; };
  return f();
}

static int capture_two(E (&arr)[3], const E &e)
{
  auto f = [arr, e] { return arr[0].v + arr[2].v + e.v; };
  return f();
}

int main()
{
  E a3[3];
  E a23[2][3];
  E one(5);
  int base;
  int r;

  for (int i = 0; i < 3; ++i) a3[i].v = i + 1;
  for (int i = 0; i < 2; ++i)
    for (int j = 0; j < 3; ++j) a23[i][j].v = 10 * i + j;
  copies = moves = 0;
  r = bind_copy(a3);
  printf("bind copy %d copies=%d\n", r, copies);
  r = bind_move(a3);
  printf("bind move %d moves=%d\n", r, moves);
  copies = 0;
  r = bind_2d(a23);
  printf("bind 2d %d copies=%d\n", r, copies);
  copies = 0;
  r = capture_copy(a3);
  printf("capture copy %d copies=%d\n", r, copies);
  copies = 0;
  r = capture_2d(a23);
  printf("capture 2d %d copies=%d\n", r, copies);
  copies = 0;
  r = capture_two(a3, one);
  printf("capture two %d copies=%d\n", r, copies);
  for (int at = 0; at < 3; ++at) {
    base = live;
    copies = 0;
    throw_at = at;
    try {
      bind_copy(a3);
      printf("no throw\n");
    } catch (int x) {
      printf("bind throw at %d: copies=%d live delta=%d\n", at, copies,
             live - base);
    }
    base = live;
    copies = 0;
    try {
      capture_copy(a3);
      printf("no throw\n");
    } catch (int x) {
      printf("capture throw at %d: copies=%d live delta=%d\n", at, copies,
             live - base);
    }
    throw_at = -1;
  }
  base = live;
  copies = 0;
  throw_at = 3;
  try {
    capture_two(a3, one);
  } catch (int x) {
    printf("capture two throw: copies=%d live delta=%d\n", copies,
           live - base);
  }
  throw_at = -1;
  {
    std::string s[2] = { "the first string is long enough to be heap allocated",
                         "second" };
    auto bind = [](std::string (&p)[2]) {
      auto [x, y] = p;
      return x + "|" + y;
    };
    auto bindm = [](std::string (&p)[2]) {
      auto [x, y] = std::move(p);
      return x + "|" + y;
    };
    auto cap = [](std::string (&p)[2]) {
      auto f = [p] { return p[0] + "|" + p[1]; };
      return f();
    };
    std::string r1 = bind(s);
    std::string r2 = cap(s);
    std::string r3 = bindm(s);
    printf("string bind [%s]\n", r1.c_str());
    printf("string capture [%s]\n", r2.c_str());
    printf("string bind move [%s] moved-from sizes %d %d\n", r3.c_str(),
           (int)s[0].size(), (int)s[1].size());
  }
  printf("live=%d\n", live - 3 - 6 - 1);
  return 0;
}
