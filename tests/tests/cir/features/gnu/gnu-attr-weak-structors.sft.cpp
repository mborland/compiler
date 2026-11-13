//type:rp
//options:--g++ --c++17:--g++ --c++17 -O2
//require:BACK_END_TYPE 3
/* gnu_attr.weak, P-8: weak constructors and destructors.  The complete
   variants (C1/D1) must be weak aliases of the base variants (C2/D2), as
   clang emits.  Until M6.1b the library left C1 an undefined weak symbol
   (the program called address 0), then an internal error.  The program
   constructs and destroys the objects, checks the constructor and destructor
   bodies ran, and that a derived class and an array of them work too. */
extern "C" int printf(const char *, ...);

static int destroyed;

struct S {
  S();
  ~S();
  int x;
};
__attribute__((weak)) S::S() : x(42) {}
__attribute__((weak)) S::~S() { ++destroyed; }

struct D : S {
  D() : y(7) {}
  int y;
};

static int use_local()
{
  S s;
  return s.x;
}

int main()
{
  int failures = 0;
  int before = destroyed;

  if (use_local() != 42)
    ++failures;
  if (destroyed != before + 1)
    ++failures;
  {
    D d;
    if (d.x != 42 || d.y != 7)
      ++failures;
  }
  if (destroyed != before + 2)
    ++failures;
  {
    S many[3];
    if (many[0].x != 42 || many[2].x != 42)
      ++failures;
  }
  if (destroyed != before + 5)
    ++failures;
  S *heap = new S;
  if (heap->x != 42)
    ++failures;
  delete heap;
  if (destroyed != before + 6)
    ++failures;
  printf("%d %d\n", failures, destroyed - before);
  return failures;
}
