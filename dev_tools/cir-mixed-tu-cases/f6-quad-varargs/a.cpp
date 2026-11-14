#include "common.h"

extern "C" {
void c_va(int n, ...)
{
  va_list ap;
  va_start(ap, n);
  for (int i = 0; i < n; ++i) {
#if 0
    T v = (T)va_arg(ap, double);       // promoted to double
#else
    T v = va_arg(ap, T);
#endif
    show("va", v);
  }
  va_end(ap);
}

void c_va_mixed(const char *fmt, ...)
{
  va_list ap;
  va_start(ap, fmt);
  for (const char *p = fmt; *p; ++p) {
    if (*p == 'i') show_i("vam.i", va_arg(ap, int));
    else if (*p == 'd') show_d("vam.d", va_arg(ap, double));
    else if (*p == 'l') show_i("vam.l", va_arg(ap, long));
    else {
#if 0
      show("vam.T", (T)va_arg(ap, double));
#else
      show("vam.T", va_arg(ap, T));
#endif
    }
  }
  va_end(ap);
}
}
