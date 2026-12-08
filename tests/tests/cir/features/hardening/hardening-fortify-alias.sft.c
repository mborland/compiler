//type:rp
//options:--gcc -D_FORTIFY_SOURCE=2 -O1:--gcc -D_FORTIFY_SOURCE=2 -O2:--gcc -D_FORTIFY_SOURCE=3 -O1:--gcc -D_FORTIFY_SOURCE=3 -O2
//use_system_includes: true
//require:BACK_END_TYPE 3
/* The alias wrappers of glibc's fortify headers (M6.2, F3): read, pread, fgets,
   fread, getcwd, gethostname, readlink, realpath, confstr, mbstowcs, wcstombs,
   recv, poll, wmemcpy and wcscpy are always_inline gnu_inline functions whose
   fast path calls an alias of the function itself (__read_alias is
   __asm__("read")).  The library keeps such a body a declaration (it calls its
   own symbol), so these calls reach libc: an in-bounds call must run, with no
   self-recursion and at -O1 as well as -O2.  What they protect (an overflow
   does not abort here) is pinned by hardening-fortify-alias-gap.sft.c. */
#include <fcntl.h>
#include <limits.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>
#include <wchar.h>

int main(void)
{
  int failures = 0;
  char buf[64];
  char path[PATH_MAX];
  wchar_t wbuf[16];
  int fd = open("/dev/zero", O_RDONLY);
  FILE *f = tmpfile();
  int sv[2];
  struct pollfd fds[2];

  memset(buf, 1, sizeof buf);
  if (read(fd, buf, 8) != 8 || buf[0] != 0 || buf[8] != 1) failures |= 1;
  memset(buf, 1, sizeof buf);
  if (pread(fd, buf, 8, 0) != 8 || buf[7] != 0 || buf[8] != 1) failures |= 2;
  if (f != NULL) {
    fputs("hello\nworld\n", f);
    rewind(f);
    if (fgets(buf, sizeof buf, f) != buf || strcmp(buf, "hello\n") != 0)
      failures |= 4;
    if (fread(buf, 1, 5, f) != 5 || memcmp(buf, "world", 5) != 0)
      failures |= 8;
    fclose(f);
  } else {
    failures |= 4;
  }
  if (getcwd(path, sizeof path) == NULL || path[0] != '/') failures |= 16;
  if (gethostname(buf, sizeof buf) != 0) failures |= 32;
  if (readlink("/proc/self/exe", path, sizeof path) <= 0) failures |= 64;
  if (realpath(".", path) == NULL || path[0] != '/') failures |= 128;
  if (confstr(_CS_PATH, buf, sizeof buf) == 0) failures |= 256;
  if (mbstowcs(wbuf, "abc", 16) != 3 || wbuf[2] != L'c') failures |= 512;
  if (wcstombs(buf, L"abc", sizeof buf) != 3 || strcmp(buf, "abc") != 0)
    failures |= 1024;
  if (socketpair(AF_UNIX, SOCK_STREAM, 0, sv) == 0) {
    if (write(sv[0], "xyz", 3) != 3 || recv(sv[1], buf, 8, 0) != 3 ||
        memcmp(buf, "xyz", 3) != 0)
      failures |= 2048;
    close(sv[0]);
    close(sv[1]);
  } else {
    failures |= 2048;
  }
  fds[0].fd = -1;
  fds[0].events = POLLIN;
  fds[1].fd = -1;
  fds[1].events = POLLIN;
  if (poll(fds, 2, 0) != 0) failures |= 4096;
  wmemcpy(wbuf, L"ab", 3);
  if (wbuf[1] != L'b') failures |= 8192;
  wcscpy(wbuf, L"cd");
  if (wbuf[0] != L'c' || wbuf[2] != 0) failures |= 16384;
  close(fd);
  return failures;
}
