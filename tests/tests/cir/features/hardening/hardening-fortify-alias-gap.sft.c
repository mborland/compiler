//type:rp
//options:--gcc -D_FORTIFY_SOURCE=2 -O2:--gcc -D_FORTIFY_SOURCE=3 -O2
//use_system_includes: true
//require:BACK_END_TYPE 3
/* What the alias wrappers protect (M6.2, F3), pinned: overflowing calls of
   read, fread, fgets, getcwd, gethostname, readlink, recv and mbstowcs into a
   buffer of 8 bytes.  gcc and clang abort in all of them (glibc's __*_chk
   function, or the compile-time diagnosis it turns into).  Under the CIR
   back end fread, fgets and recv abort too; read, getcwd, gethostname,
   readlink and mbstowcs do not: the library keeps those wrapper bodies as
   declarations (they call their own symbol), so the calls reach libc
   unchecked (they return or crash).  The output records which calls abort
   (the recording for the CIR configurations differs from gcc's on purpose:
   this is the documented gap of hardening.fortify; when the wrappers gain
   their __*_chk path the output changes and the row can move). */
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <unistd.h>
#include <wchar.h>

static volatile char sink;   /* a read keeps the call before it (no asm) */
#define KEEP(p) (sink = *(const volatile char *)(p))
static volatile size_t L16 = 16, L256 = 256;

__attribute__((noinline)) void c_read(void)
{ char b[8]; int fd = open("/dev/zero", O_RDONLY); read(fd, b, L16); KEEP(b); }
__attribute__((noinline)) void c_fread(void)
{ char b[8]; FILE *f = fopen("/dev/zero", "r"); fread(b, 1, L16, f); KEEP(b); }
__attribute__((noinline)) void c_fgets(void)
{ char b[8]; FILE *f = tmpfile(); fputs("hello world, more\n", f); rewind(f);
  fgets(b, (int)L256, f); KEEP(b); }
__attribute__((noinline)) void c_getcwd(void)
{ char b[8]; getcwd(b, L256); KEEP(b); }
__attribute__((noinline)) void c_gethostname(void)
{ char b[8]; gethostname(b, L256); KEEP(b); }
__attribute__((noinline)) void c_readlink(void)
{ char b[8]; readlink("/proc/self/exe", b, L256); KEEP(b); }
__attribute__((noinline)) void c_recv(void)
{ char b[8]; int sv[2]; socketpair(AF_UNIX, SOCK_STREAM, 0, sv);
  write(sv[0], "0123456789abcdef", 16); recv(sv[1], b, L16, 0); KEEP(b); }
__attribute__((noinline)) void c_mbstowcs(void)
{ wchar_t w[8]; mbstowcs(w, "0123456789abcdef", L16); KEEP(w); }

struct a_case { const char *name; void (*fn)(void); };
static const struct a_case cases[] = {
  {"read", c_read}, {"fread", c_fread}, {"fgets", c_fgets},
  {"getcwd", c_getcwd}, {"gethostname", c_gethostname},
  {"readlink", c_readlink}, {"recv", c_recv}, {"mbstowcs", c_mbstowcs},
};

int main(void)
{
  unsigned k;

  for (k = 0; k < sizeof cases / sizeof cases[0]; ++k) {
    int status = 0;
    pid_t pid;

    fflush(stdout);
    pid = fork();
    if (pid == 0) {
      int devnull = open("/dev/null", O_WRONLY);
      if (devnull >= 0) dup2(devnull, 2);
      signal(SIGABRT, SIG_DFL);
      cases[k].fn();
      _exit(0);
    }
    waitpid(pid, &status, 0);
    /* An overflow that is not caught may also crash, depending on the stack
       layout: only SIGABRT counts as the check. */
    printf("%s: %s\n", cases[k].name,
           WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT ? "abort"
                                                              : "no abort");
  }
  return 0;
}
