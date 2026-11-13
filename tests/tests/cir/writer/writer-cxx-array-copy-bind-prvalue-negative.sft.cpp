//type:fn
//options:--c++20 --diag_error=cir_warning
//require:BACK_END_TYPE 3
// The source of the structured binding's array copy has to be a glvalue (its
// address is taken once, before the loop); an array prvalue (here a
// list-initialized temporary) is diagnosed ("the copy of an array of
// objects").
struct E {
  E();
  E(const E &);
  ~E();
  int v;
};
using A2 = E[2];
int h() { auto [a, b] = A2{ E(), E() }; return a.v + b.v; }
