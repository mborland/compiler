// P-17: a pointer to a member function from a default member initializer
// loses its this-adjustment when the class object is an array element.
// Expected (g++): exit 0.
extern "C" int printf(const char *, ...);
struct A { int a = 1; };
struct B { int b = 41; int g() { return b + 1; } };
struct C : A, B {};
struct Q { int (C::*p)() = &C::g; };
int (C::*mp)() = &C::g;
int main() {
  C c;
  Q q[4];
  Q one;
  int r_global = (c.*mp)();
  int r_array = (c.*q[0].p)();
  int r_single = (c.*one.p)();
  printf("global %d array %d single %d\n", r_global, r_array,
                   r_single);
  return (r_global == 42 && r_array == 42 && r_single == 42) ? 0 : 1;
}
