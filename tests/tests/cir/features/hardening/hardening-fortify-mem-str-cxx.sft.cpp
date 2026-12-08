//type:rp
//options:--g++ -D_FORTIFY_SOURCE=1 -O2:--g++ -D_FORTIFY_SOURCE=2 -O2:--g++ -D_FORTIFY_SOURCE=3 -O2
//use_system_includes: true
//require:BACK_END_TYPE 3
/* _FORTIFY_SOURCE levels 1, 2 and 3 at -O2 (M6.2, theme F): glibc's wrappers
   pass __builtin_object_size (level 3: __builtin_dynamic_object_size) of the
   destination to __memcpy_chk and the other __*_chk functions, which abort
   (SIGABRT) on an overflow.  Each overflowing memcpy, memmove, memset, strcpy,
   strncpy, strcat and stpcpy aborts where g++ and gcc abort (the M6.2 S3
   table, 23 cases through gcc 15.3.1 and clang 21: the same), and each call in
   bounds runs.  A case runs in a child process; the parent checks for SIGABRT.
   The in-bounds sprintf, snprintf and open (with and without a mode) must run
   and give the right results.
   Documented gaps, not tested (the support table names them):
   - the member-array cases at levels 2 and 3 (glibc asks for the closest
     subobject, type 1, of the destination inside its own always_inline
     wrapper; gcc answers it after inlining, cir.objsize has no subobject): a
     strcpy past a member array inside the object aborts under gcc at levels 2
     and 3 and does not abort here;
   - an overflowing sprintf, snprintf and the other printf-family calls: their
     wrappers use __builtin_va_arg_pack (M6.2b), so the library keeps them
     declarations and the calls reach libc unchecked. */
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <fcntl.h>
#include <unistd.h>

#ifdef __cplusplus
#define NOINL extern "C" __attribute__((noinline))
#else
#define NOINL __attribute__((noinline))
#endif
static volatile char sink;   /* a read keeps the call before it (no asm) */
#define KEEP(p) (sink = *(const volatile char *)(p))

static volatile size_t L8 = 8, L12 = 12, L16 = 16;
static char big[32];    /* 15 characters */
static char small[8];   /* "abc" */
struct S { char a[8]; char b[8]; };

/* The expectation: 0 never aborts, 1 aborts at levels 1 to 3, 3 aborts at
   level 3 only. */
#define NEVER 0
#define ALWAYS 1
#define LEVEL3 3

NOINL void memcpy_over(void) { char buf[8]; memcpy(buf, big, L16); KEEP(buf); }
NOINL void memcpy_over_const(void) { char buf[8]; memcpy(buf, big, 16); KEEP(buf); }
NOINL void memcpy_in(void) { char buf[8]; memcpy(buf, big, L8); KEEP(buf); }
NOINL void memmove_over(void) { char buf[8]; memmove(buf, big, L16); KEEP(buf); }
NOINL void memmove_in(void) { char buf[8]; memmove(buf, big, L8); KEEP(buf); }
NOINL void memset_over(void) { char buf[8]; memset(buf, 1, L16); KEEP(buf); }
NOINL void memset_in(void) { char buf[8]; memset(buf, 1, L8); KEEP(buf); }
NOINL void strcpy_over(void) { char buf[8]; strcpy(buf, big); KEEP(buf); }
NOINL void strcpy_in(void) { char buf[8]; strcpy(buf, small); KEEP(buf); }
NOINL void strncpy_over(void) { char buf[8]; strncpy(buf, big, L16); KEEP(buf); }
NOINL void strncpy_in(void) { char buf[8]; strncpy(buf, big, L8); KEEP(buf); }
NOINL void strcat_over(void) { char buf[8]; strcpy(buf, small); strcat(buf, big); KEEP(buf); }
NOINL void strcat_in(void) { char buf[8]; strcpy(buf, small); strcat(buf, small); KEEP(buf); }
NOINL void stpcpy_over(void) { char buf[8]; char *e = stpcpy(buf, big); KEEP(buf); KEEP(e); }
NOINL void stpcpy_in(void) { char buf[8]; char *e = stpcpy(buf, small); KEEP(buf); KEEP(e); }
/* A member array: the destination is the first member, 12 bytes into an
   object of 16 (inside the object: no abort at any level with type 0). */
NOINL void memcpy_past_member(void) { struct S s; memcpy(s.a, big, L12); KEEP(s.a); }
/* The last member array, 12 bytes into 8: past the object. */
NOINL void memset_past_last(void) { struct S s; memset(s.b, 0, L12); KEEP(s.b); }
/* A heap block whose size is known at run time only: level 3 (dynamic). */
NOINL void heap_over(void) { char *p = (char *)malloc(L8); memcpy(p, big, L16); KEEP(p); free(p); }
NOINL void heap_in(void) { char *p = (char *)malloc(L8); memcpy(p, big, L8); KEEP(p); free(p); }

/* The printf family and open: in bounds, with the results checked (a wrong
   result exits with 3 and the case fails). */
NOINL void sprintf_in(void)
{ char buf[16]; int n = sprintf(buf, "%s-%d", "ab", 7);
  if (n != 4 || strcmp(buf, "ab-7") != 0) _exit(3); }
NOINL void snprintf_in(void)
{ char buf[8]; int n = snprintf(buf, sizeof buf, "%s", "abcdefghij");
  if (n != 10 || strcmp(buf, "abcdefg") != 0) _exit(3); }
NOINL void open_in(void)
{ int fd = open("/dev/null", O_RDONLY);
  if (fd < 0) _exit(3);
  close(fd); }
NOINL void open_mode_in(void)
{ char path[64]; int fd;
  snprintf(path, sizeof path, "/tmp/hardening-fortify-%d", (int)getpid());
  fd = open(path, O_CREAT | O_WRONLY | O_TRUNC, 0600);
  if (fd < 0) _exit(3);
  close(fd);
  unlink(path); }

struct a_case {
  const char *name;
  void (*fn)(void);
  int expect;
};

static const struct a_case cases[] = {
  {"memcpy_over", memcpy_over, ALWAYS},
  {"memcpy_over_const", memcpy_over_const, ALWAYS},
  {"memcpy_in", memcpy_in, NEVER},
  {"memmove_over", memmove_over, ALWAYS},
  {"memmove_in", memmove_in, NEVER},
  {"memset_over", memset_over, ALWAYS},
  {"memset_in", memset_in, NEVER},
  {"strcpy_over", strcpy_over, ALWAYS},
  {"strcpy_in", strcpy_in, NEVER},
  {"strncpy_over", strncpy_over, ALWAYS},
  {"strncpy_in", strncpy_in, NEVER},
  {"strcat_over", strcat_over, ALWAYS},
  {"strcat_in", strcat_in, NEVER},
  {"stpcpy_over", stpcpy_over, ALWAYS},
  {"stpcpy_in", stpcpy_in, NEVER},
  {"memcpy_past_member", memcpy_past_member, NEVER},
  {"memset_past_last", memset_past_last, ALWAYS},
  {"heap_over", heap_over, LEVEL3},
  {"heap_in", heap_in, NEVER},
  {"sprintf_in", sprintf_in, NEVER},
  {"snprintf_in", snprintf_in, NEVER},
  {"open_in", open_in, NEVER},
  {"open_mode_in", open_mode_in, NEVER},
};

static int run_case(const struct a_case *c)
/* Run one case in a child: 1 if it died of SIGABRT, 0 if it returned, -1
   otherwise. */
{
  int status = 0;
  int result = -1;
  pid_t pid;

  fflush(stdout);
  pid = fork();
  if (pid == 0) {
    int devnull = open("/dev/null", 1);   /* the abort message goes there */
    if (devnull >= 0) dup2(devnull, 2);
    signal(SIGABRT, SIG_DFL);
    c->fn();
    _exit(0);
  }
  if (pid > 0 && waitpid(pid, &status, 0) == pid) {
    if (WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT)
      result = 1;
    else if (WIFEXITED(status) && WEXITSTATUS(status) == 0)
      result = 0;
  }
  return result;
}

int main(void)
{
  int failures = 0;
  unsigned k;

  memset(big, 'A', 15);
  big[15] = 0;
  strcpy(small, "abc");
  for (k = 0; k < sizeof cases / sizeof cases[0]; ++k) {
    int expect = cases[k].expect == LEVEL3 ? (_FORTIFY_SOURCE >= 3)
                                           : cases[k].expect;
    int got = run_case(&cases[k]);

    if (got != expect) {
      printf("%s: expected %s, got %d\n", cases[k].name,
             expect ? "abort" : "no abort", got);
      ++failures;
    }
  }
  return failures;
}
