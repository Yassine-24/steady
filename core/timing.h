#pragma once
#include <algorithm>
#include <array>
#include <atomic>
#include <cstdint>

namespace steady {
// Single input writer. Readers only need a live estimate. No allocation, clock reads,
// locks or file access in record(). Each bucket represents an upper bound in µs.
class Timing {
    std::array<std::atomic_uint64_t, 1001> bins{};
    std::atomic_uint64_t count{}, worst{}, breaches{};

  public:
    struct Snapshot {
        int state;
        uint64_t events, worstNs, breaches, medianUs, p95Us;
    };
    void clear() {
        count = 0;
        worst = 0;
        breaches = 0;
        for (auto &v : bins)
            v = 0;
    }
    void record(uint64_t ns) {
        if (ns > worst.load(std::memory_order_relaxed))
            worst.store(ns, std::memory_order_relaxed);
        if (ns >= 1000000)
            breaches.fetch_add(1, std::memory_order_relaxed);
        bins[std::min<uint64_t>(1000, ns / 1000)].fetch_add(1, std::memory_order_relaxed);
        count.fetch_add(1, std::memory_order_release);
    }
    Snapshot snapshot(int state) const {
        uint64_t total = count.load(std::memory_order_acquire);
        Snapshot s{state, total, worst.load(), breaches.load(), 0, 0};
        if (!total)
            return s;
        uint64_t n = 0;
        for (size_t i = 0; i < bins.size(); ++i) {
            n += bins[i].load(std::memory_order_relaxed);
            if (!s.medianUs && 2 * n >= total)
                s.medianUs = i + 1;
            if (100 * n >= 95 * total) {
                s.p95Us = i + 1;
                break;
            }
        }
        return s;
    }
};
} // namespace steady
