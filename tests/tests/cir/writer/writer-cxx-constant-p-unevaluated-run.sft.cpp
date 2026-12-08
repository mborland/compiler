//type:rp
//options:--g++ --c++17:--g++ --c++17 -O2
//use_system_includes: true
//require:BACK_END_TYPE 3
// A __builtin_constant_p call that the front end leaves in the IL (M6.2, C1):
// in a constexpr function that runs at run time (also in a constexpr
// constructor, a lambda and a function template), and in default member
// initializers, which the front end answers itself.  The writer never
// evaluates the operand of a call it gets: a
// side effect in it does not happen, as with g++, and the call answers 0 for
// it.  For an operand without side effects g++ may answer 1 at -O2 (after
// inlining), so the test prints only that the answer is 0 or 1.  The output is
// compared with g++ at -O0 and -O2.
#include <stdio.h>

static int g;

static int bump(void)
{
  return ++g;
}

constexpr int with_call(int v) { return __builtin_constant_p(bump() + v); }
constexpr int with_assign(int v) { return __builtin_constant_p(g = v); }
constexpr int with_incr(int v) { return __builtin_constant_p(v++); }
constexpr int pure(int v) { return __builtin_constant_p(v + g); }
constexpr int pure_fp(double d) { return __builtin_constant_p(d * 2.0); }

struct Ctor {
  int z;
  constexpr Ctor(int v) : z(__builtin_constant_p(bump() + v)) {}
};

constexpr int with_lambda(int v)
{
  auto l = [=] { return __builtin_constant_p(v + bump()); };
  return l();
}

template <class T>
constexpr int with_template(T v) { return __builtin_constant_p(v == bump()); }

struct Plain {
  int a = __builtin_constant_p(bump());
  int b = __builtin_constant_p(g);
};

static int local_class(void)
{
  struct L {
    int a = __builtin_constant_p(bump());
    int b = __builtin_constant_p(g = 9);
    int c = __builtin_constant_p(g);
  };
  L l;
  L m;
  return l.a + l.b + m.a + m.b + (l.c > 1) * 100 + (m.c > 1) * 200;
}

int main()
{
  int x = 5;

  printf("with_call %d g=%d\n", with_call(x), g);
  printf("with_assign %d g=%d\n", with_assign(x + 1), g);
  printf("with_incr %d x=%d\n", with_incr(x), x);
  printf("ctor %d g=%d\n", Ctor(x).z, g);
  printf("lambda %d g=%d\n", with_lambda(x), g);
  printf("template %d g=%d\n", with_template(x), g);
  printf("pure %d\n", pure(x) == 0 || pure(x) == 1);
  printf("pure_fp %d\n", pure_fp(1.5) == 0 || pure_fp(1.5) == 1);
  {
    Plain p;
    printf("plain %d %d g=%d\n", p.a, p.b == 0 || p.b == 1, g);
  }
  printf("local %d g=%d\n", local_class(), g);
  return 0;
}
