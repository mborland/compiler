//type:rp
//options:--g++:--g++ -O2
//require:BACK_END_TYPE 3
/* Casts the writer sends as ECIL bitcasts (the rule of spec 8.8, SEC-I1-6: only
   between two pointers or two integer, floating or vector types of the same
   size): pointers to data members and to member functions (conversions up and
   down a hierarchy, bool conversion, null, equality, a union with an array of
   bytes), at -O0 and -O2.  None may reach the format error.  (reinterpret_cast
   of a member pointer is not translated: the writer diagnoses it.) */
extern "C" int printf(const char *, ...);
struct A { int x; long y; virtual void v() { printf("A::v\n"); } void f() { printf("A::f %d\n", x); } void g(int a) { printf("A::g %d\n", a + x); } static int s; };
int A::s = 3;
struct B : A { int z; void v() { printf("B::v\n"); } };
typedef int A::*dmp; typedef long A::*dmp2;
typedef void (A::*mfp)(); typedef void (A::*mfp2)(int);
int B::*conv(int A::*p) { return p; }
int A::*back(int B::*p) { return static_cast<int A::*>(p); }
bool tobool(dmp p) { return p; }
bool tobool2(mfp p) { return p; }
bool nb(mfp p) { return !p; }
void (B::*convf(void (A::*p)()))() { return p; }
union U { mfp m; char c[16]; };
union V { dmp m; long c; };
int main() {
  A a; a.x = 5; a.y = 9; B b; b.x = 7; b.z = 11;
  dmp p = &A::x; mfp f = &A::f; mfp2 g = &A::g; mfp vf = &A::v;
  printf("%d %d %d %d\n", tobool(p), tobool2(f), nb(f), tobool(nullptr));
  printf("%d\n", a.*p);
  (a.*f)(); (a.*(g == 0 ? f : f))();
  (a.*g)(1); (b.*vf)();
  int B::*bp = conv(p); printf("%d\n", b.*bp);
  printf("%d\n", b.*back(bp));
  void (B::*bf)() = convf(f); (b.*bf)();
  printf("%d\n", p == back(bp));
    U u; u.m = f; V v; v.m = p; printf("%d %ld\n", (int)u.c[0] != 99, v.c);
  mfp m2 = u.m; (a.*m2)();
  return 0;
}
