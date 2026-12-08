//type:rp
//options:--gcc:--gcc -O2
//require:BACK_END_TYPE 3
/* __builtin_return_address(0) and __builtin_frame_address(0) (M6.2, ECIL 1.4
   ids 24 and 25): neither is null, and the frame of a callee is below its
   caller's (the stack grows down on x86-64).  Higher levels depend
   on every frame keeping a frame pointer and are not tested.  The checks run
   at -O0 and -O2. */
extern int printf(const char *, ...);

void *volatile saved_return;
void *volatile saved_frame;

__attribute__((noinline)) static void *callee_frame(void)
{
  void *frame = __builtin_frame_address(0);

  saved_return = __builtin_return_address(0);
  saved_frame = frame;
  return frame;
}

__attribute__((noinline)) static int caller(void)
{
  void *own = __builtin_frame_address(0);
  void *inner = callee_frame();
  int ok = 0;

  if (inner != 0 && own != 0)
    ok |= 1;
  if ((unsigned long)inner < (unsigned long)own)
    ok |= 2;
  if (saved_return != 0)
    ok |= 4;
  if (saved_frame == inner)
    ok |= 8;
  return ok;
}

int main(void)
{
  printf("caller %d\n", caller());
  printf("caller again %d\n", caller());
  return 0;
}
