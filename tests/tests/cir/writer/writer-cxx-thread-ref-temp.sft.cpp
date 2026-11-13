//type:rp
//options:--g++:--g++ -O2
//use_system_includes: true
//require:BACK_END_TYPE 3
// A block-scope thread_local (or GNU __thread) reference bound to a class
// temporary: the temporary that the reference extends (_ZGR..., constructed
// by the reference's STATIC_INIT) is per thread too, as the reference and its
// guard are.  It used to be emitted without thread storage duration, so a
// thread saw the object another thread had built.
#include <pthread.h>
#include <stdio.h>

static pthread_mutex_t dtor_lock = PTHREAD_MUTEX_INITIALIZER;
static int dtors;               // the destructor runs of all threads

struct C {
  int v;
  C(int x) : v(x) {}
  ~C()
  {
    pthread_mutex_lock(&dtor_lock);
    ++dtors;
    pthread_mutex_unlock(&dtor_lock);
  }
};

static const C &get_tl(int set)
{
  thread_local const C &rc = C(set);
  return rc;
}

static const C &get_th(int set)
{
  static __thread const C &rc = C(set);
  return rc;
}

static int seen[4];

static void *worker(void *)
{
  seen[0] = get_tl(8).v;              // a fresh temporary: 8, not main's 43
  seen[1] = get_th(18).v;             // 18, not main's 143
  seen[2] = get_tl(0).v;              // already built in this thread
  seen[3] = get_th(0).v;
  return 0;
}

int main()
{
  pthread_t thread;
  int failures = 0;

  if (get_tl(43).v != 43 || get_th(143).v != 143) ++failures;
  pthread_create(&thread, 0, worker, 0);
  pthread_join(thread, 0);
  if (seen[0] != 8 || seen[2] != 8) { printf("tl %d %d\n", seen[0], seen[2]); ++failures; }
  if (seen[1] != 18 || seen[3] != 18) { printf("th %d %d\n", seen[1], seen[3]); ++failures; }
  // The temporary of the worker's thread_local reference is destroyed when
  // the worker exits (one run); main's are destroyed at its exit.
  printf("destructor runs after the join: %d\n", dtors);
  if (get_tl(0).v != 43 || get_th(0).v != 143) {
    printf("main %d %d\n", get_tl(0).v, get_th(0).v);
    ++failures;
  }
  if (failures == 0) puts("thread ref temp ok");
  return failures != 0;
}
