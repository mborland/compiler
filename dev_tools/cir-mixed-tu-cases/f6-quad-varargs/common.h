// F6: calling-convention probes for __float128 as the type T, all functions
// extern "C" (no mangling differences between the compilers).
#ifndef F6_COMMON_H
#define F6_COMMON_H
#include <cstdio>
#include <cstring>
#include <cstdarg>
#include <stdfloat>

typedef __float128 T;
typedef unsigned long long u64;

static inline void show(const char *what, T v)
{
#if 1
  u64 w[2];
  std::memcpy(w, &v, 16);
  std::printf("%s %016llx%016llx\n", what, w[1], w[0]);
#else
  unsigned short s;
  std::memcpy(&s, &v, 2);
  std::printf("%s %04x\n", what, (unsigned)s);
#endif
}

static inline void show_i(const char *what, long v)
{
  std::printf("%s %ld\n", what, v);
}

static inline void show_d(const char *what, double v)
{
  u64 w;
  std::memcpy(&w, &v, 8);
  std::printf("%s %016llx\n", what, w);
}

// Run-time values (never constants): a few distinct bit patterns.
static inline T mk(int k)
{
  volatile float tab[8] = { 1.5f, -2.5f, 0.1f, 1000.25f, 3.0f, -0.0f,
                            1.1f, 12345.0f };
  volatile int three = 3;
  T v = (T)tab[k & 7];
#if 1
  v = v / (T)three;
#endif
  return v;
}

struct S1 { T a; };
struct S2 { T a; T b; };
struct S3 { T a; float f; };
struct S4 { float f; T a; };
struct S5 { T a; T b; T c; };
struct S6 { T a; int i; double d; };
struct S7 { T a[9]; };
struct S8 { T a; T b; float f; };

extern "C" {
void c_args1(T a);
void c_args_mixed(int i, T a, double d, T b, float f, long l, T c);
void c_args_many(T a0, int i0, T a1, int i1, T a2, int i2, T a3, int i3,
                 T a4, int i4, T a5, int i5, T a6, int i6, T a7, int i7,
                 T a8, double d0, T a9, double d1, double d2, double d3,
                 double d4, double d5);
T c_ret(int k);
T c_ret_pass(T a);
T c_ret_select(int s, T a, T b);
void c_s1_arg(S1 s);
void c_s2_arg(S2 s);
void c_s3_arg(S3 s);
void c_s4_arg(S4 s);
void c_s5_arg(S5 s);
void c_s6_arg(S6 s);
void c_s7_arg(S7 s);
void c_s8_arg(int i, S8 s, double d);
S1 c_s1_ret(int k);
S2 c_s2_ret(int k);
S3 c_s3_ret(int k);
S4 c_s4_ret(int k);
S5 c_s5_ret(int k);
S6 c_s6_ret(int k);
S7 c_s7_ret(int k);
S8 c_s8_ret(int k);
S1 c_s1_pass(S1 s);
S2 c_s2_pass(S2 s);
S3 c_s3_pass(S3 s);
S4 c_s4_pass(S4 s);
S5 c_s5_pass(S5 s);
S6 c_s6_pass(S6 s);
S7 c_s7_pass(S7 s);
S8 c_s8_pass(S8 s);
void c_va(int n, ...);
void c_va_mixed(const char *fmt, ...);
}

static inline void show_s(const char *w, S1 s) { show(w, s.a); }
static inline void show_s(const char *w, S2 s) { show(w, s.a); show(w, s.b); }
static inline void show_s(const char *w, S3 s)
{ show(w, s.a); show_d(w, s.f); }
static inline void show_s(const char *w, S4 s)
{ show_d(w, s.f); show(w, s.a); }
static inline void show_s(const char *w, S5 s)
{ show(w, s.a); show(w, s.b); show(w, s.c); }
static inline void show_s(const char *w, S6 s)
{ show(w, s.a); show_i(w, s.i); show_d(w, s.d); }
static inline void show_s(const char *w, S7 s)
{ for (int i = 0; i < 9; ++i) show(w, s.a[i]); }
static inline void show_s(const char *w, S8 s)
{ show(w, s.a); show(w, s.b); show_d(w, s.f); }

static inline S1 mk_s1(int k) { S1 s = { mk(k) }; return s; }
static inline S2 mk_s2(int k) { S2 s = { mk(k), mk(k + 1) }; return s; }
static inline S3 mk_s3(int k) { S3 s = { mk(k), 2.5f + (float)k }; return s; }
static inline S4 mk_s4(int k) { S4 s = { 2.5f + (float)k, mk(k) }; return s; }
static inline S5 mk_s5(int k)
{ S5 s = { mk(k), mk(k + 1), mk(k + 2) }; return s; }
static inline S6 mk_s6(int k)
{ S6 s = { mk(k), 7 + k, 0.5 + (double)k }; return s; }
static inline S7 mk_s7(int k)
{ S7 s; for (int i = 0; i < 9; ++i) s.a[i] = mk(k + i); return s; }
static inline S8 mk_s8(int k)
{ S8 s = { mk(k), mk(k + 3), 4.25f + (float)k }; return s; }
#endif
