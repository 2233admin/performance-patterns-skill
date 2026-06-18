/* Windows port. Derived from intel/intel-performance-skills (MIT). Original (C) 2026 Intel Corporation. */
/*
 * mutex-to-rwlock-bench.c - Verify claims in mutex-to-rwlock.md on Windows.
 *
 * This file intentionally keeps the upstream .c filename, but is C++17 source.
 * Compile it with clang-cl /TP.
 *
 * Demonstrates:
 *   1. std::mutex serializes readers -> throughput plateaus with core count
 *   2. std::shared_mutex allows concurrent readers -> throughput scales
 *   3. Writes cap reader/writer scaling because writers are exclusive
 *
 * Build:
 *   clang-cl /O2 /EHsc /std:c++17 /TP mutex-to-rwlock-bench.c /Fe:mutex-to-rwlock-bench.exe
 *
 * Run:
 *   .\mutex-to-rwlock-bench.exe [max_threads] [duration_sec] [write_pct] [mode]
 *
 *   mode: "mutex" | "rwlock" | "mutex-ops" | "rwlock-ops" | omit for comparative run
 */

#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <shared_mutex>
#include <thread>
#include <vector>

#define CACHE_LINE 64
#define TABLE_SIZE (64 * 1024)
#define READ_ITERS 256

static inline uint32_t xorshift32(uint32_t *state) {
    uint32_t x = *state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *state = x;
    return x;
}

struct alignas(CACHE_LINE) LookupTable {
    int entries[TABLE_SIZE];
};

static LookupTable g_table;
static std::mutex g_mutex;
static std::shared_mutex g_rwlock;
static std::atomic<bool> g_running;
static std::atomic<int> g_sink;

struct StartGate {
    explicit StartGate(int total_threads) : total(total_threads) {}

    void arrive_and_wait() {
        std::unique_lock<std::mutex> lock(m);
        ready++;
        cv.notify_all();
        cv.wait(lock, [&] { return start; });
    }

    void start_all() {
        std::unique_lock<std::mutex> lock(m);
        cv.wait(lock, [&] { return ready == total; });
        start = true;
        cv.notify_all();
    }

    std::mutex m;
    std::condition_variable cv;
    int total;
    int ready = 0;
    bool start = false;
};

struct alignas(CACHE_LINE) ThreadResult {
    uint64_t ops = 0;
    char pad[CACHE_LINE - sizeof(uint64_t)] = {};
};

struct BenchConfig {
    int thread_id;
    int write_pct;
    ThreadResult *result;
    StartGate *gate;
};

static int do_read_work(uint32_t *state) {
    int sum = 0;
    for (int i = 0; i < READ_ITERS; i++) {
        int idx = (int)(xorshift32(state) % TABLE_SIZE);
        sum += g_table.entries[idx];
    }
    return sum;
}

static void do_write_work(int tid) {
    g_table.entries[tid % TABLE_SIZE] = tid;
}

static void worker_mutex(BenchConfig cfg) {
    uint64_t ops = 0;
    uint32_t rng = (uint32_t)cfg.thread_id + 1;
    int sink = 0;

    cfg.gate->arrive_and_wait();

    while (g_running.load(std::memory_order_relaxed)) {
        bool is_write = cfg.write_pct > 0 &&
            ((xorshift32(&rng) % 100) < (uint32_t)cfg.write_pct);

        std::lock_guard<std::mutex> lock(g_mutex);
        if (is_write)
            do_write_work(cfg.thread_id);
        else
            sink += do_read_work(&rng);
        ops++;
    }

    cfg.result->ops = ops;
    g_sink.fetch_add(sink, std::memory_order_relaxed);
}

static void worker_rwlock(BenchConfig cfg) {
    uint64_t ops = 0;
    uint32_t rng = (uint32_t)cfg.thread_id + 1;
    int sink = 0;

    cfg.gate->arrive_and_wait();

    while (g_running.load(std::memory_order_relaxed)) {
        bool is_write = cfg.write_pct > 0 &&
            ((xorshift32(&rng) % 100) < (uint32_t)cfg.write_pct);

        if (is_write) {
            std::unique_lock<std::shared_mutex> lock(g_rwlock);
            do_write_work(cfg.thread_id);
        } else {
            std::shared_lock<std::shared_mutex> lock(g_rwlock);
            sink += do_read_work(&rng);
        }
        ops++;
    }

    cfg.result->ops = ops;
    g_sink.fetch_add(sink, std::memory_order_relaxed);
}

static double run_bench(int num_threads, int duration_sec, int write_pct,
                        bool use_rwlock) {
    std::vector<std::thread> threads;
    std::vector<ThreadResult> results((size_t)num_threads);
    StartGate gate(num_threads);

    threads.reserve((size_t)num_threads);
    g_running.store(true, std::memory_order_relaxed);

    for (int i = 0; i < num_threads; i++) {
        BenchConfig cfg { i, write_pct, &results[(size_t)i], &gate };
        threads.emplace_back(use_rwlock ? worker_rwlock : worker_mutex, cfg);
    }

    gate.start_all();
    auto start = std::chrono::steady_clock::now();
    std::this_thread::sleep_for(std::chrono::seconds(duration_sec));
    g_running.store(false, std::memory_order_relaxed);

    uint64_t total_ops = 0;
    for (auto &t : threads)
        t.join();
    for (const auto &r : results)
        total_ops += r.ops;

    auto end = std::chrono::steady_clock::now();
    std::chrono::duration<double> elapsed = end - start;
    return (double)total_ops / elapsed.count();
}

enum RunMode {
    MODE_BOTH,
    MODE_MUTEX,
    MODE_RWLOCK,
    MODE_MUTEX_OPS,
    MODE_RWLOCK_OPS
};

static RunMode parse_mode(const char *s) {
    if (std::strcmp(s, "mutex") == 0) return MODE_MUTEX;
    if (std::strcmp(s, "rwlock") == 0) return MODE_RWLOCK;
    if (std::strcmp(s, "mutex-ops") == 0) return MODE_MUTEX_OPS;
    if (std::strcmp(s, "rwlock-ops") == 0) return MODE_RWLOCK_OPS;
    return MODE_BOTH;
}

int main(int argc, char **argv) {
    int max_threads = 160;
    int duration_sec = 2;
    int write_pct = 5;
    RunMode mode = MODE_BOTH;

    if (argc > 1) max_threads = std::atoi(argv[1]);
    if (argc > 2) duration_sec = std::atoi(argv[2]);
    if (argc > 3) write_pct = std::atoi(argv[3]);
    if (argc > 4) mode = parse_mode(argv[4]);

    if (max_threads < 1) max_threads = 1;
    if (max_threads > 1024) max_threads = 1024;
    if (duration_sec < 1) duration_sec = 1;
    if (write_pct < 0) write_pct = 0;
    if (write_pct > 100) write_pct = 100;

    unsigned hw = std::thread::hardware_concurrency();
    int cores = hw == 0 ? max_threads : (int)hw;
    if (max_threads > cores)
        max_threads = cores;

    if (mode == MODE_MUTEX) {
        (void)run_bench(max_threads, duration_sec, write_pct, false);
        return 0;
    }
    if (mode == MODE_RWLOCK) {
        (void)run_bench(max_threads, duration_sec, write_pct, true);
        return 0;
    }
    if (mode == MODE_MUTEX_OPS) {
        std::printf("%.0f\n", run_bench(max_threads, duration_sec, write_pct, false));
        return 0;
    }
    if (mode == MODE_RWLOCK_OPS) {
        std::printf("%.0f\n", run_bench(max_threads, duration_sec, write_pct, true));
        return 0;
    }

    std::printf("mutex-to-rwlock benchmark\n");
    std::printf("  max_threads=%d  duration=%ds  write_pct=%d%%  logical_cpus=%d\n\n",
                max_threads, duration_sec, write_pct, cores);
    std::printf("%6s  %15s  %15s  %10s\n",
                "threads", "mutex (Mops/s)", "rwlock (Mops/s)", "speedup");
    std::printf("%6s  %15s  %15s  %10s\n",
                "------", "---------------", "---------------", "----------");

    int thread_counts[] = {1, 2, 4, 8, 16, 32, 64, 96, 128, 160, 192, 256};
    int n_counts = (int)(sizeof(thread_counts) / sizeof(thread_counts[0]));

    for (int i = 0; i < n_counts; i++) {
        int t = thread_counts[i];
        if (t > max_threads) break;

        double mutex_ops = run_bench(t, duration_sec, write_pct, false);
        double rwlock_ops = run_bench(t, duration_sec, write_pct, true);
        double speedup = rwlock_ops / mutex_ops;

        std::printf("%6d  %15.2f  %15.2f  %9.1fx\n",
                    t, mutex_ops / 1e6, rwlock_ops / 1e6, speedup);
    }

    std::printf("\nKey claims to check on the target machine:\n");
    std::printf("  - mutex throughput should plateau or degrade as thread count grows\n");
    std::printf("  - shared_mutex throughput should scale on read-heavy workloads\n");
    std::printf("  - speedup should shrink as write_pct increases\n");

    return 0;
}
