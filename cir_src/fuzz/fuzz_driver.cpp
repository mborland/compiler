/*
Part of the EDG Compiler Project, under the Apache License v2.0 with LLVM
Exceptions.
See https://edgcpp.org/LICENSE.txt for license information.
SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
*/

/*
fuzz_driver.cpp -- a small stand-alone driver for the LLVMFuzzerTestOneInput
targets, for hosts without libFuzzer: a seeded mutator over a corpus of
seeds (byte flips and edits, operand-tag edits, truncation, insertion, frame
duplication, deletion and splices between seeds), with a hang watchdog and
a crash handler that save the input that was running.

  fuzz_*_driver [-seeds=DIR]... [-out=DIR] [-seed=N] [-seconds=N] [-runs=N]
                [-timeout_ms=N] [-max_len=N] [-print_every=N] [FILE...]

Findings are written to DIR (default ".") as crash-<hash>, hang-<hash> or
slow-<hash>; the process then ends with status 77 (crash), 78 (hang).  Set
ASAN_OPTIONS=abort_on_error=1 and UBSAN_OPTIONS=abort_on_error=1 so that a
sanitizer report is a signal the handler sees.  An input that runs longer
than -timeout_ms/2 but finishes is saved as slow-<hash> (the run goes on).
Without arguments but files, the driver just runs each file once.
*/

#include <dirent.h>
#include <fcntl.h>
#include <signal.h>
#include <sys/stat.h>
#include <unistd.h>

#include <pthread.h>

#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <thread>
#include <vector>

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);
extern "C" void __sanitizer_print_stack_trace(void) __attribute__((weak));

namespace {

typedef std::vector<uint8_t> a_bytes;

std::string out_dir = ".";
a_bytes current;                       /* The input being run. */
std::atomic<uint64_t> run_start_ns(0);
std::atomic<bool> running(false);
pthread_t main_thread;

uint64_t now_ns()
{
  return static_cast<uint64_t>(
      std::chrono::duration_cast<std::chrono::nanoseconds>(
          std::chrono::steady_clock::now().time_since_epoch()).count());
}

uint64_t hash_bytes(const a_bytes &b)
{
  uint64_t h = 1469598103934665603ull;

  for (uint8_t c : b)
    h = (h ^ c) * 1099511628211ull;
  return h;
}

void save(const char *kind, const a_bytes &b)
/* Write the input as <out>/<kind>-<hash>.  Not async-signal-safe in theory
   (std::string); good enough for a crash handler of a test tool. */
{
  char name[64];
  std::snprintf(name, sizeof name, "/%s-%016llx", kind,
                static_cast<unsigned long long>(hash_bytes(b)));
  std::string path = out_dir + name;
  int fd = open(path.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0644);

  if (fd >= 0) {
    size_t done = 0;

    while (done < b.size()) {
      ssize_t n = write(fd, b.data() + done, b.size() - done);
      if (n <= 0)
        break;
      done += static_cast<size_t>(n);
    }
    close(fd);
  }
  std::fprintf(stderr, "fuzz_driver: saved %s (%zu bytes)\n", path.c_str(),
               b.size());
}

void on_signal(int)
{
  if (running.load())
    save("crash", current);
  _exit(77);
}

void on_hang_signal(int)
/* Runs on the main thread when the watchdog fires: where is it stuck? */
{
  if (__sanitizer_print_stack_trace != nullptr)
    __sanitizer_print_stack_trace();
}

void watchdog(uint64_t timeout_ms)
{
  for (;;) {
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
    /* The start is read first, then the clock, and an input that started
       in between does not count (an unsigned wrap made a false hang). */
    uint64_t started = run_start_ns.load();
    uint64_t now = now_ns();

    if (running.load() && run_start_ns.load() == started && now > started &&
        (now - started) / 1000000u > timeout_ms) {
      pthread_kill(main_thread, SIGUSR1);
      std::this_thread::sleep_for(std::chrono::milliseconds(1500));
      save("hang", current);
      std::fprintf(stderr, "fuzz_driver: hang (more than %llu ms)\n",
                   static_cast<unsigned long long>(timeout_ms));
      _exit(78);
    }
  }
}

bool read_file(const std::string &path, a_bytes &out)
{
  FILE *f = std::fopen(path.c_str(), "rb");
  uint8_t buffer[65536];
  size_t n;

  if (f == nullptr)
    return false;
  out.clear();
  while ((n = std::fread(buffer, 1, sizeof buffer, f)) > 0)
    out.insert(out.end(), buffer, buffer + n);
  std::fclose(f);
  return true;
}

void load_dir(const std::string &dir, std::vector<a_bytes> &seeds)
{
  DIR *d = opendir(dir.c_str());
  struct dirent *entry;

  if (d == nullptr)
    return;
  while ((entry = readdir(d)) != nullptr) {
    std::string path = dir + "/" + entry->d_name;
    struct stat st;
    a_bytes data;

    if (stat(path.c_str(), &st) == 0 && S_ISREG(st.st_mode) &&
        read_file(path, data))
      seeds.push_back(std::move(data));
  }
  closedir(d);
}

class an_rng {
public:
  explicit an_rng(uint64_t seed) : s_(seed * 0x9E3779B97F4A7C15ull + 1) {}
  uint64_t next()
  {
    s_ ^= s_ << 13; s_ ^= s_ >> 7; s_ ^= s_ << 17;
    return s_;
  }
  size_t below(size_t n) { return n == 0 ? 0 : next() % n; }
private:
  uint64_t s_;
};  /* an_rng */

/* The frame boundaries of an ECIL stream (a 16-byte preamble, then frames:
   an 8-byte header with the payload length at offset 4). */
void frame_spans(const a_bytes &b, std::vector<std::pair<size_t, size_t>> &out)
{
  size_t at = 16;

  out.clear();
  while (at + 8 <= b.size()) {
    uint32_t len = b[at + 4] | (b[at + 5] << 8) | (b[at + 6] << 16) |
                   (static_cast<uint32_t>(b[at + 7]) << 24);
    size_t end = at + 8 + len;

    if (end > b.size() || len > (1u << 28))
      break;
    out.push_back({at, end});
    at = end;
  }
}

const uint8_t interesting[] = {0x00, 0x01, 0x02, 0x7e, 0x7f, 0x80, 0x81, 0xbf,
                               0xc0, 0xc1, 0xdf, 0xe0, 0xfe, 0xff, 0x10, 0x20};

void mutate(a_bytes &d, const std::vector<a_bytes> &seeds, an_rng &rng,
            size_t max_len)
{
  int rounds = 1 + static_cast<int>(rng.below(4));

  for (int r = 0; r < rounds; ++r) {
    if (d.empty()) {
      d.push_back(static_cast<uint8_t>(rng.next()));
      continue;
    }
    switch (rng.below(11)) {
    case 0:  /* flip a bit */
      d[rng.below(d.size())] ^= static_cast<uint8_t>(1u << rng.below(8));
      break;
    case 1:  /* set a byte */
      d[rng.below(d.size())] = static_cast<uint8_t>(rng.next());
      break;
    case 2:  /* an interesting byte (operand tags, varint continuation) */
      d[rng.below(d.size())] =
          interesting[rng.below(sizeof interesting)];
      break;
    case 3:  /* +-1 on a byte (a count, an id, a length) */
      d[rng.below(d.size())] += rng.below(2) ? 1 : 0xff;
      break;
    case 4:  /* truncate */
      d.resize(rng.below(d.size()));
      break;
    case 5: {  /* insert a few bytes */
      size_t at = rng.below(d.size() + 1);
      size_t n = 1 + rng.below(8);
      a_bytes ins(n);

      for (uint8_t &c : ins)
        c = static_cast<uint8_t>(rng.next());
      d.insert(d.begin() + at, ins.begin(), ins.end());
      break;
    }
    case 6: {  /* delete a few bytes */
      size_t at = rng.below(d.size());
      size_t n = 1 + rng.below(8);

      if (at + n > d.size())
        n = d.size() - at;
      d.erase(d.begin() + at, d.begin() + at + n);
      break;
    }
    case 7: {  /* duplicate a chunk */
      size_t at = rng.below(d.size());
      size_t n = 1 + rng.below(32);

      if (at + n > d.size())
        n = d.size() - at;
      a_bytes chunk(d.begin() + at, d.begin() + at + n);
      d.insert(d.begin() + rng.below(d.size() + 1), chunk.begin(),
               chunk.end());
      break;
    }
    case 8: {  /* duplicate or delete a whole frame */
      std::vector<std::pair<size_t, size_t>> spans;

      frame_spans(d, spans);
      if (!spans.empty()) {
        auto span = spans[rng.below(spans.size())];

        if (rng.below(2)) {
          a_bytes frame(d.begin() + span.first, d.begin() + span.second);
          d.insert(d.begin() + span.second, frame.begin(), frame.end());
        } else {
          d.erase(d.begin() + span.first, d.begin() + span.second);
        }
      }
      break;
    }
    case 9: {  /* splice a frame of another seed in */
      std::vector<std::pair<size_t, size_t>> mine, theirs;
      const a_bytes &other = seeds[rng.below(seeds.size())];

      frame_spans(d, mine);
      frame_spans(other, theirs);
      if (!theirs.empty()) {
        auto from = theirs[rng.below(theirs.size())];
        size_t at = mine.empty() ? d.size()
                                 : mine[rng.below(mine.size())].first;

        d.insert(d.begin() + at, other.begin() + from.first,
                 other.begin() + from.second);
      }
      break;
    }
    default: {  /* overwrite a run with a run of another seed */
      const a_bytes &other = seeds[rng.below(seeds.size())];

      if (!other.empty()) {
        size_t from = rng.below(other.size());
        size_t at = rng.below(d.size());
        size_t n = 1 + rng.below(16);

        for (size_t k = 0; k < n && at + k < d.size() &&
                           from + k < other.size(); ++k)
          d[at + k] = other[from + k];
      }
      break;
    }
    }
  }
  if (d.size() > max_len)
    d.resize(max_len);
}

}  /* anonymous namespace */

int main(int argc, char **argv)
{
  std::vector<std::string> files;
  std::vector<a_bytes> seeds;
  uint64_t seed = 1, seconds = 10, runs = 0, timeout_ms = 20000;
  size_t max_len = 1u << 20;
  uint64_t print_every = 0;

  for (int i = 1; i < argc; ++i) {
    const char *a = argv[i];

    if (std::strncmp(a, "-seeds=", 7) == 0) load_dir(a + 7, seeds);
    else if (std::strncmp(a, "-out=", 5) == 0) out_dir = a + 5;
    else if (std::strncmp(a, "-seed=", 6) == 0) seed = std::strtoull(a + 6, 0, 10);
    else if (std::strncmp(a, "-seconds=", 9) == 0) seconds = std::strtoull(a + 9, 0, 10);
    else if (std::strncmp(a, "-runs=", 6) == 0) runs = std::strtoull(a + 6, 0, 10);
    else if (std::strncmp(a, "-timeout_ms=", 12) == 0) timeout_ms = std::strtoull(a + 12, 0, 10);
    else if (std::strncmp(a, "-max_len=", 9) == 0) max_len = std::strtoull(a + 9, 0, 10);
    else if (std::strncmp(a, "-print_every=", 13) == 0) print_every = std::strtoull(a + 13, 0, 10);
    else files.push_back(a);
  }
  const int signals[] = {SIGSEGV, SIGABRT, SIGBUS, SIGFPE, SIGILL, SIGTRAP};
  for (int s : signals)
    signal(s, on_signal);
  main_thread = pthread_self();
  signal(SIGUSR1, on_hang_signal);
  std::thread(watchdog, timeout_ms).detach();

  auto run_one = [&](const a_bytes &input) {
    current = input;
    run_start_ns = now_ns();
    running = true;
    LLVMFuzzerTestOneInput(current.data(), current.size());
    running = false;
    uint64_t took_ms = (now_ns() - run_start_ns.load()) / 1000000u;
    if (took_ms > timeout_ms / 2)
      save("slow", current);
  };
  if (!files.empty()) {
    for (const std::string &f : files) {
      a_bytes data;

      if (read_file(f, data))
        run_one(data);
    }
    return 0;
  }
  if (seeds.empty()) {
    std::fprintf(stderr, "fuzz_driver: no seeds (-seeds=DIR)\n");
    return 2;
  }
  an_rng rng(seed);
  uint64_t start = now_ns(), executed = 0;

  for (const a_bytes &s : seeds)
    run_one(s);
  while ((runs == 0 || executed < runs) &&
         (now_ns() - start) / 1000000000u < seconds) {
    a_bytes d = seeds[rng.below(seeds.size())];

    mutate(d, seeds, rng, max_len);
    run_one(d);
    ++executed;
    if (print_every != 0 && executed % print_every == 0)
      std::fprintf(stderr, "fuzz_driver: %llu runs\n",
                   static_cast<unsigned long long>(executed));
  }
  std::fprintf(stderr, "fuzz_driver: seed %llu: %llu runs, %zu seeds, "
               "%llu s, no finding\n", static_cast<unsigned long long>(seed),
               static_cast<unsigned long long>(executed), seeds.size(),
               static_cast<unsigned long long>((now_ns() - start) /
                                               1000000000u));
  return 0;
}  /* main */
