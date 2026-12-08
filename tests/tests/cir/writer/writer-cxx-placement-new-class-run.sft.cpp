//type:rp
//options:--c++17:--c++17 -O2
//use_system_includes: true
//require:BACK_END_TYPE 3
// A new expression whose placement operand is a class (M6.2, N1): Boost.Container
// calls `::new (p, boost_container_new_t()) T`, where the tag is an empty class
// passed by value.  When the constructor throws, the matching placement delete
// `operator delete(void *, void *, tag)` runs once, with a copy of the operand
// that the new expression evaluated once (a side effect in it happens once, and
// the delete sees the same value).  Empty and non-empty classes; a throw-free
// construction does not call the delete.
#include <stdio.h>
#include <stddef.h>

struct empty_tag {};
struct pair_tag { int a; long b; };

static int deletes;
static int made;
static void *last_ptr;
static int last_a;
static long last_b;
static char storage[64];

static empty_tag make_empty() { ++made; return empty_tag(); }
static pair_tag make_pair(int a, long b) { ++made; pair_tag t = { a, b }; return t; }

void *operator new(size_t n, void *p, empty_tag) { (void)n; return p; }
void operator delete(void *p, void *q, empty_tag) noexcept
{
  ++deletes;
  last_ptr = q;
  last_a = 0;
  last_b = 0;
  (void)p;
}
void *operator new(size_t n, void *p, pair_tag) { (void)n; return p; }
void operator delete(void *p, void *q, pair_tag t) noexcept
{
  ++deletes;
  last_ptr = q;
  last_a = t.a;
  last_b = t.b;
  (void)p;
}

struct Boom { Boom() { throw 7; } int v; };
struct Fine { Fine() : v(5) {} int v; };

static void report(const char *what, int thrown)
{
  printf("%s thrown=%d deletes=%d made=%d ptr_ok=%d a=%d b=%ld\n", what, thrown,
         deletes, made, last_ptr == (void *)(storage + 8), last_a, last_b);
}

int main()
{
  int thrown;

  deletes = made = 0;
  last_ptr = 0;
  thrown = 0;
  try { (void)new (storage + 8, make_empty()) Boom; } catch (int) { thrown = 1; }
  report("empty throw", thrown);

  deletes = made = 0;
  last_ptr = 0;
  thrown = 0;
  try { (void)new (storage + 8, make_pair(3, 40000000000L)) Boom; }
  catch (int) { thrown = 1; }
  report("pair throw", thrown);

  deletes = made = 0;
  last_ptr = 0;
  thrown = 0;
  try {
    Fine *f = new (storage + 8, make_pair(1, 2)) Fine;
    printf("fine v=%d\n", f->v);
  } catch (int) { thrown = 1; }
  report("pair fine", thrown);

  deletes = made = 0;
  last_ptr = 0;
  {
    pair_tag named = { 9, 8 };
    thrown = 0;
    try { (void)new (storage + 8, named) Boom; } catch (int) { thrown = 1; }
    report("named throw", thrown);
  }
  return 0;
}
