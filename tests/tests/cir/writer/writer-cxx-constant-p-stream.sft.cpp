//type:fp
//options:--g++ --c++17
//require:BACK_END_TYPE 3
//script:edg-cir-ecil-dump
// The stream of a __builtin_constant_p call that the front end leaves in the
// IL (M6.2, C1): in a constexpr function, constructor and lambda and in a
// function template, and in a default member initializer of a local class
// (which the front end folds itself).  Each is `CONST_INT 0` or `C_INT 0`: no
// BUILTIN, and none of the operand's records (the call of bump, the store to
// g, the increment, the load of g).
extern int g;
int bump(void);

constexpr int with_call(int v) { return __builtin_constant_p(bump() + v); }
constexpr int with_assign(int v) { return __builtin_constant_p(g = v); }
constexpr int with_incr(int v) { return __builtin_constant_p(v++); }
constexpr int pure(int v) { return __builtin_constant_p(v + g); }
constexpr int not_scalar(const int *p) { return __builtin_constant_p(p); }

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

int local_class(void)
{
  struct L {
    int a = __builtin_constant_p(bump());
    int b = __builtin_constant_p(g = 9);
  };
  L l;
  return l.a + l.b;
}
int use(int v) { return Ctor(v).z + with_lambda(v) + with_template(v) + with_call(v) + with_assign(v) + with_incr(v) + pure(v) + not_scalar(&v); }
