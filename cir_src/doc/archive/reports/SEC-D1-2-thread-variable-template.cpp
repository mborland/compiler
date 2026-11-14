/* SEC-D1-2: an instance of a __thread variable template must be
   thread-local.  Exit status 0 when correct, 1 when the threads share it. */
#include <cstdio>
#include <pthread.h>

template<class T> __thread T tv = 10;
template<class T> thread_local T tl = 10;

static int worker_tv, worker_tl;

static void *worker(void *)
{
  worker_tv = tv<int>;
  worker_tl = tl<int>;
  tv<int> = 1;
  tl<int> = 1;
  return nullptr;
}

int main()
{
  pthread_t t;
  tv<int> = 99;
  tl<int> = 98;
  if (pthread_create(&t, nullptr, worker, nullptr) != 0) return 2;
  pthread_join(t, nullptr);
  std::printf("worker saw tv=%d tl=%d; main tv=%d tl=%d\n",
              worker_tv, worker_tl, tv<int>, tl<int>);
  return (worker_tv == 10 && worker_tl == 10 && tv<int> == 99 &&
          tl<int> == 98) ? 0 : 1;
}
