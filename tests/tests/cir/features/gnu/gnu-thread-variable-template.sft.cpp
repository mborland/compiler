//type:rp
//options:--g++:--g++ -O2
//use_system_includes: true
//require:BACK_END_TYPE 3
//require:THREAD_LOCAL_STORAGE_SPECIFIER_ALLOWED 1
// gnu_lang.tls_variable_template: every instance of a "__thread" variable
// template has thread storage duration, as an instance of a "thread_local"
// variable template does (the front end fix of GH #536; before it the
// instances were ordinary static variables, shared by all threads).  Two
// threads see separate objects, each initialized from the template, and an
// explicit specialization that is not __thread stays shared.
#include <pthread.h>
#include <stdio.h>

template<class T> __thread T tv = 10;
template<class T> __thread T *tv<T*> = nullptr;   // Partial specialization.
template<> long tv<long> = 10;    // Explicit specialization: not thread-local.
template<class T> thread_local T tl = 10;         // Control.
struct S { template<class T> static __thread T m; };
template<class T> __thread T S::m = 10;
template<class T> static __thread T st = 10;

static int *main_addrs[4], *worker_addrs[4];
static int worker_saw[4];
static int **main_ptr_addr, **worker_ptr_addr;
static int *worker_saw_ptr;
static long *worker_long_addr;
static long worker_saw_long;

static void addresses(int **a)
{
  a[0] = &tv<int>;  a[1] = &tl<int>;  a[2] = &S::m<int>;  a[3] = &st<int>;
}

static void *worker(void *)
{
  addresses(worker_addrs);
  for (int i = 0; i < 4; ++i) {
    worker_saw[i] = *worker_addrs[i];
    *worker_addrs[i] = 1;
  }
  worker_ptr_addr = &tv<int*>;
  worker_saw_ptr = tv<int*>;
  tv<int*> = &tv<int>;
  worker_long_addr = &tv<long>;
  worker_saw_long = tv<long>;
  return nullptr;
}

int main()
{
  int fails = 0;
  pthread_t t;

  addresses(main_addrs);
  for (int i = 0; i < 4; ++i) *main_addrs[i] = 99;
  main_ptr_addr = &tv<int*>;
  tv<int*> = main_addrs[0];
  tv<long> = 99;
  if (pthread_create(&t, nullptr, worker, nullptr) != 0) return 100;
  pthread_join(t, nullptr);
  for (int i = 0; i < 4; ++i) {
    if (worker_addrs[i] == main_addrs[i]) fails |= 1;   // Separate objects.
    if (worker_saw[i] != 10) fails |= 2;                // Initialized afresh.
    if (*main_addrs[i] != 99) fails |= 4;               // Main's is untouched.
  }
  if (worker_ptr_addr == main_ptr_addr || worker_saw_ptr != nullptr ||
      tv<int*> != main_addrs[0])
    fails |= 8;
  // The explicit specialization tv<long> is shared by the threads.
  if (worker_long_addr != &tv<long> || worker_saw_long != 99) fails |= 16;
  if (fails == 0) puts("gnu_lang.tls_variable_template ok");
  return fails;
}
