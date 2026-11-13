//type:fn
//options:--c++17 --diag_error=cir_warning
//require:BACK_END_TYPE 3
// The virtual function slots of the classes are charged to a budget of their
// own (a class has its slots and the slots of each direct base but its primary
// base): a base with 10000 virtual functions has a vtable of 10000 slots, and each
// of 700 derived classes that adds nothing repeats them in its CLASS_INFO
// (nslots) at a cost of a few hundred bytes of stream.  The writer diagnoses the
// class that takes the sum over half of the budget (2^22 plus 8 per byte)
// instead of sending a stream that the library validator rejects.
#define A(M, p) M(p##0) M(p##1) M(p##2) M(p##3) M(p##4) M(p##5) M(p##6) M(p##7) M(p##8) M(p##9)
#define B(M, p) A(M, p##0) A(M, p##1) A(M, p##2) A(M, p##3) A(M, p##4) A(M, p##5) A(M, p##6) A(M, p##7) A(M, p##8) A(M, p##9)
#define C(M, p) B(M, p##0) B(M, p##1) B(M, p##2) B(M, p##3) B(M, p##4) B(M, p##5) B(M, p##6) B(M, p##7) B(M, p##8) B(M, p##9)
#define VF(n) virtual void f##n() {}
#define DER(n) struct n : Base {}; static Base *mk_##n() { return new n; }
#define ENT(n) mk_##n,
struct Base {
  virtual ~Base() {}
  C(VF, v0) C(VF, v1) C(VF, v2) C(VF, v3) C(VF, v4) C(VF, v5) C(VF, v6) C(VF, v7)
  C(VF, v8) C(VF, v9)
};
B(DER, d0) B(DER, d1) B(DER, d2) B(DER, d3) B(DER, d4) B(DER, d5) B(DER, d6)
Base *(*const table[])() = {
  B(ENT, d0) B(ENT, d1) B(ENT, d2) B(ENT, d3) B(ENT, d4) B(ENT, d5) B(ENT, d6)
};
int use() { return table[3]() != 0; }
