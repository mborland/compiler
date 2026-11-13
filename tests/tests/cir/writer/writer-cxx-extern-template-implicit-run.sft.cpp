//type:rp
//options:--c++17:--c++17 -O2
//use_system_includes: true
//require:BACK_END_TYPE 3
// An extern template declaration says that another translation unit
// instantiates the members of the class template; the members that the
// compiler defines implicitly (the implicit ones, and the ones that are
// explicitly defaulted in the class) are not instantiated by it and are not in
// libstdc++ for its extern templates either: every translation unit that uses
// one defines it (g++ and clang++ do).  The front end marks the bodies of an
// extern template instance as not to be emitted (INLINE_ONLY in the stream), which
// kept the explicitly defaulted copy constructor of
// std::__shared_ptr<_Dir_stack> from being emitted: an undefined reference
// at link time (W4, M6.1b).  Here no member is user-provided, so g++ links
// the program too.
#include <stdio.h>

static int copies;
static int moves;
static int live;

struct N {
  int v;
  N(int x = 0) : v(x) { ++live; }
  N(const N &o) : v(o.v + 100) { ++copies; ++live; }
  N(N &&o) : v(o.v + 1000) { ++moves; ++live; }
  ~N() { --live; }
};

template<class T> struct D {
  T t;
  D() = default;
  D(const D &) = default;
  D(D &&) = default;
  ~D() = default;
};
template<class T> struct W { T t; };
extern template struct D<N>;
extern template struct W<N>;

int main()
{
  int total;

  {
    D<N> a;
    a.t.v = 5;
    D<N> b(a);
    D<N> c(static_cast<D<N> &&>(a));
    W<N> w;
    w.t.v = 7;
    W<N> w2(w);
    W<N> w3(static_cast<W<N> &&>(w));
    total = a.t.v + b.t.v + c.t.v + w.t.v + w2.t.v + w3.t.v;
    printf("%d copies=%d moves=%d live=%d\n", total, copies, moves, live);
  }
  printf("live=%d\n", live);
  return 0;
}
