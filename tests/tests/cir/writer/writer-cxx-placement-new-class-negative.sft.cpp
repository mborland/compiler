//type:fn
//options:--c++17
//require:BACK_END_TYPE 3
// A new expression with a placement operand of a class that is not trivially
// copyable, or has a destructor, and an operator delete to call if the
// constructor throws (M6.2, N1): the operand is kept for the delete only for a
// trivially copyable class with a trivial destructor (writer-cxx-placement-new-
// class-run), so this one is diagnosed.
typedef decltype(sizeof 0) size_t;
struct tag { tag(const tag &); ~tag(); };
void *operator new(size_t, void *p, tag) { return p; }
void operator delete(void *, void *, tag) noexcept {}
struct Boom { Boom(); int v; };
Boom *make(void *p, tag t) { return new (p, t) Boom; }
