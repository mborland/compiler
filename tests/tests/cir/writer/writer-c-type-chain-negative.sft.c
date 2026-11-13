//type:fn
//options:--c99 --diag_error=cir_warning
//require:BACK_END_TYPE 3
/* The library rejects a chain of more than 1024 pointer or array types
   (the walks over types follow it).  The writer diagnoses the type that would
   be the 1025th link: 1025 pointers here (S11 is 1024 of them), from macros
   that double. */
#define S1 *
#define S2 S1 S1
#define S3 S2 S2
#define S4 S3 S3
#define S5 S4 S4
#define S6 S5 S5
#define S7 S6 S6
#define S8 S7 S7
#define S9 S8 S8
#define S10 S9 S9
#define S11 S10 S10
int S11 * deep;
int use(void) { return deep != 0; }
