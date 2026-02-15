#include <algorithm>
#include <atomic>
#include <cerrno>
#include <cinttypes>
#include <csignal>
#include <cstring>
#include <iostream>
#include <numeric>
#include <pthread.h>
#include <sched.h>
#include <time.h>
#include <unistd.h>
#include <vector>

static std::atomic<bool> g_stop{false};
static void on_sigint(int){ g_stop.store(true); }

static inline int64_t now_ns() {
  timespec ts{};
  clock_gettime(CLOCK_MONOTONIC, &ts); // 用 MONOTONIC 更稳
  return int64_t(ts.tv_sec)*1000000000LL + ts.tv_nsec;
}

static bool set_realtime_fifo(int prio) {
  sched_param sp{}; sp.sched_priority = prio;
  if (pthread_setschedparam(pthread_self(), SCHED_FIFO, &sp) != 0) {
    std::cerr << "WARN: SCHED_FIFO failed: " << std::strerror(errno) << "\n";
    return false;
  }
  return true;
}

static bool pin_to_cpu(int cpu_id) {
  cpu_set_t set; CPU_ZERO(&set); CPU_SET(cpu_id, &set);
  if (pthread_setaffinity_np(pthread_self(), sizeof(set), &set) != 0) {
    std::cerr << "WARN: affinity failed: " << std::strerror(errno) << "\n";
    return false;
  }
  return true;
}

static void sleep_ns(int64_t ns) {
  if (ns <= 0) return;
  timespec req{};
  req.tv_sec  = ns / 1000000000LL;
  req.tv_nsec = ns % 1000000000LL;
  while (nanosleep(&req, &req) == -1 && errno == EINTR && !g_stop.load()) {}
}

int main(int argc, char** argv){
  int rate_hz = 1000;
  double seconds = 10.0;
  int prio = 80;
  int cpu = 2;

  if (argc > 1) rate_hz = std::max(1, std::atoi(argv[1]));
  if (argc > 2) seconds = std::max(0.1, std::atof(argv[2]));
  if (argc > 3) prio = std::min(99, std::max(1, std::atoi(argv[3])));
  if (argc > 4) cpu = std::max(0, std::atoi(argv[4]));

  std::signal(SIGINT, on_sigint);

  std::cout << "jitter_test2: rate=" << rate_hz << " Hz, duration=" << seconds
            << " s, prio=" << prio << " cpu=" << cpu << "\n";

  pin_to_cpu(cpu);
  set_realtime_fifo(prio);

  const int64_t period_ns = 1000000000LL / rate_hz;
  const int64_t iters = (int64_t)(seconds * rate_hz);

  std::vector<int64_t> jitter_us;
  jitter_us.reserve((size_t)iters);

  int64_t t0 = now_ns();
  int64_t next = t0 + period_ns;

  for (int64_t i=0; i<iters && !g_stop.load(); i++){
    int64_t t = now_ns();
    int64_t remaining = next - t;
    sleep_ns(remaining);

    int64_t woke = now_ns();
    int64_t jit = woke - next; // late positive
    jitter_us.push_back(jit/1000);

    if (i < 20 || (i % rate_hz == 0)) {
      std::cout << "i=" << i << " jitter=" << (jit/1000.0) << " us\n";
    }

    next += period_ns;

    // 如果落后太多（比如 >1周期），重置到当前时间附近，避免累计漂移
    if (woke - next > 5*period_ns) {
      next = woke + period_ns;
    }
  }

  std::vector<int64_t> absj = jitter_us;
  for (auto& v: absj) v = std::llabs(v);
  std::sort(absj.begin(), absj.end());

  auto pct = [&](double q){
    size_t idx = (size_t)(q * (absj.size()-1));
    return absj[idx];
  };

  double mean = std::accumulate(absj.begin(), absj.end(), 0.0) / absj.size();

  std::cout << "\n=== ABS JITTER SUMMARY (us) ===\n";
  std::cout << "samples: " << absj.size() << "\n";
  std::cout << "mean:    " << mean << " us\n";
  std::cout << "p95:     " << pct(0.95) << " us\n";
  std::cout << "p99:     " << pct(0.99) << " us\n";
  std::cout << "max:     " << absj.back() << " us\n";
}
