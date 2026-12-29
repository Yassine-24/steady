// Deterministic paired replays. See docs/BENCHMARK.md for the protocol and limits.
#include "core/engine.h"
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <iomanip>
#include <iostream>
#include <numbers>
#include <random>
#include <stdexcept>
#include <vector>

namespace {
using namespace steady;
constexpr int rates[]{60, 125, 250, 1000};
constexpr int frequencies[]{3, 5, 7, 9, 11};
constexpr int amplitudes[]{2, 5, 10};
constexpr double tau = 2 * std::numbers::pi;
constexpr unsigned seed = 20261229;

// Use the generator's specified integer sequence across C++ standard libraries.
struct Generator {
    std::mt19937 rng{seed};
    double symmetric() { return 2. * rng() / 4294967296. - 1.; }
    Point noise() { return {symmetric(), symmetric()}; }
    Point direction() {
        double angle = std::numbers::pi * symmetric();
        return {std::cos(angle), std::sin(angle)};
    }
    Point jitter(double phase, int amplitude) {
        return Point{std::sin(phase), .6 * std::cos(phase)} * amplitude + noise();
    }
};

Point step(Pointer &pointer, Kind kind, Point raw, double seconds, const Settings &settings) {
    auto [action, point] = pointer.step(kind, raw, seconds, settings);
    if (action != kind || !std::isfinite(point.x) || !std::isfinite(point.y))
        throw std::runtime_error("Unexpected pointer action or non-finite coordinate");
    return point;
}

double squared(Point p) { return p.x * p.x + p.y * p.y; }

void holds(const Settings &s) {
    Generator gen;
    int traces = 0, samples = 0;
    double raw = 0, filtered = 0;
    for (int rate : rates)
        for (int hz : frequencies)
            for (int amplitude : amplitudes)
                for (int i = 0; i < 8; ++i) {
                    Pointer pointer;
                    double phase = std::numbers::pi * gen.symmetric();
                    int n = 2 * rate;
                    for (int j = 0; j < n; ++j) {
                        double time = double(j) / rate;
                        Point p = gen.jitter(phase + tau * hz * time, amplitude);
                        // Equal weight per trace, independent of sampling rate.
                        raw += squared(p) / n;
                        filtered += squared(step(pointer, Kind::move, p, time, s)) / n;
                    }
                    ++traces;
                    samples += n;
                }
    std::cout << "    \"hold\": {\"traces\": " << traces << ", \"samples\": " << samples
              << ", \"raw_rms\": " << std::sqrt(raw / traces)
              << ", \"assisted_rms\": " << std::sqrt(filtered / traces)
              << ", \"rms_reduction_pct\": " << 100 * (1 - std::sqrt(filtered / raw)) << "},\n";
}

struct Click {
    Point raw, press, release;
};

struct Score {
    int n = 0, raw = 0, assisted = 0, gained = 0, lost = 0, shifted = 0;

    void record(int radius, Click click) {
        bool before = click.raw.length() <= radius, after = click.press.length() <= radius;
        ++n;
        raw += before;
        assisted += after;
        gained += !before && after;
        lost += before && !after;
        shifted += (click.press - click.release).length() > 1e-6;
    }

    void print() const {
        std::cout << "{\"trials\": " << n << ", \"raw_hits\": " << raw
                  << ", \"assisted_hits\": " << assisted << ", \"gained\": " << gained
                  << ", \"lost\": " << lost << ", \"raw_hit_pct\": " << 100. * raw / n
                  << ", \"assisted_hit_pct\": " << 100. * assisted / n
                  << ", \"gain_pp\": " << 100. * (assisted - raw) / n
                  << ", \"stationary_release_shifts\": " << shifted << "}";
    }
};

enum class Approach { Smooth, Linear };

Click aimAndClick(Generator &gen, const Settings &s, int rate, int hz, int amplitude, double dwell,
                  Approach approach) {
    Pointer pointer;
    Point start = gen.direction() * 240;
    Point aim = gen.noise() * 3;
    double phase = std::numbers::pi * gen.symmetric();
    int count = int(std::round((.4 + dwell) * rate));
    Point p;
    for (int j = 0; j <= count; ++j) {
        double time = double(j) / rate;
        double u = std::min(1., time / .4);
        double progress = approach == Approach::Linear ? u : u * u * (3 - 2 * u);
        p = start * (1 - progress) + aim * progress +
            gen.jitter(phase + tau * hz * time, amplitude);
        step(pointer, Kind::move, p, time, s);
    }
    double down = double(count) / rate + .0001;
    Point press = step(pointer, Kind::down, p, down, s);
    // Same raw position, no intervening motion during a 200 ms press.
    Point release = step(pointer, Kind::up, p, down + .2, s);
    return {p, press, release};
}

void targets(const Settings &s) {
    Generator gen;
    Score all, abrupt;
    std::cout << "    \"targets_by_radius\": {\n";
    for (int radius : {4, 8, 16}) {
        Score group;
        for (int rate : rates)
            for (int hz : frequencies)
                for (int amplitude : amplitudes)
                    for (double dwell : {0., .08, .20})
                        for (int i = 0; i < 32; ++i) {
                            if (dwell == 0) {
                                // Match the smooth trial's noise, aim and press exactly.
                                Generator paired = gen;
                                abrupt.record(radius, aimAndClick(paired, s, rate, hz, amplitude,
                                                                  dwell, Approach::Linear));
                            }
                            auto click =
                                aimAndClick(gen, s, rate, hz, amplitude, dwell, Approach::Smooth);
                            group.record(radius, click);
                            all.record(radius, click);
                        }
        std::cout << "      \"" << radius << "\": ";
        group.print();
        std::cout << ",\n";
    }
    std::cout << "      \"all\": ";
    all.print();
    std::cout << "\n    },\n    \"abrupt_clicks\": ";
    abrupt.print();
    std::cout << ",\n";
}

void sweeps(const Settings &s) {
    std::cout << "    \"sweep_lag_ms_by_speed\": {";
    for (int speed : {120, 480, 960}) {
        double lag = 0;
        int traces = 0;
        for (int rate : rates)
            for (int sign : {-1, 1}) {
                Pointer pointer;
                double sum = 0;
                int count = 0;
                for (int j = 0; j < rate; ++j) {
                    double time = double(j) / rate;
                    Point p{sign * speed * time, 0};
                    Point output = step(pointer, Kind::move, p, time, s);
                    if (time >= .5) {
                        sum += sign * (p.x - output.x) * 1000 / speed;
                        ++count;
                    }
                }
                lag += sum / count;
                ++traces;
            }
        std::cout << (speed == 120 ? "" : ", ") << "\"" << speed << "\": " << lag / traces;
    }
    std::cout << "},\n";
}

void timing(const Settings &s) {
    using Clock = std::chrono::steady_clock;
    constexpr int n = 32768, warmup = 2, batches = 31;
    Generator gen;
    std::vector<Point> points;
    points.reserve((warmup + batches) * n);
    for (int i = 0; i < (warmup + batches) * n; ++i) {
        double t = i / 250.;
        points.push_back(Point{150 * std::sin(2 * t), 80 * std::cos(3 * t)} +
                         gen.jitter(tau * 7 * t, 5));
    }

    double checksum = 0;
    std::array<double, batches> ns{};
    for (int batch = 0; batch < warmup + batches; ++batch) {
        Pointer pointer;
        auto begin = Clock::now();
        for (int i = 0; i < n; ++i) {
            auto p = pointer.step(Kind::move, points[batch * n + i], i / 250., s).point;
            checksum += p.x + p.y;
        }
        auto elapsed = Clock::now() - begin;
        if (batch >= warmup)
            ns[batch - warmup] = std::chrono::duration<double, std::nano>(elapsed).count() / n;
    }
    std::sort(ns.begin(), ns.end());
    if (ns.front() <= 0 || !std::isfinite(checksum))
        throw std::runtime_error("Invalid benchmark timing");
    double median = ns[batches / 2];
    std::cout << "    \"engine_timing\": {\"batches\": " << batches
              << ", \"events_per_batch\": " << n << ", \"measured_events\": " << n * batches
              << ", \"median_batch_ns_per_event\": " << median
              << ", \"p95_batch_ns_per_event\": " << ns[int(std::ceil(.95 * batches)) - 1]
              << ", \"median_events_per_second\": " << 1e9 / median
              << ", \"checksum\": " << checksum << "}\n";
}

void report(const char *name, const Settings &s) {
    std::cout << "  \"" << name << "\": {\n    \"algorithm\": " << s.algorithm
              << ", \"strength\": " << s.strength << ", \"lock_radius\": " << s.lockRadius << ",\n";
    holds(s);
    targets(s);
    sweeps(s);
    timing(s);
    std::cout << "  }";
}
} // namespace

int main() {
    std::cout << std::fixed << std::setprecision(6)
              << "{\n  \"protocol\": 1, \"synthetic\": true, \"seed\": " << seed << ",\n";
#ifdef STEADY_BASELINE
    report("original", steady::Settings{});
#else
    report("mouse", steady::deviceDefaults(steady::Device::Mouse));
    std::cout << ",\n";
    report("trackpad", steady::deviceDefaults(steady::Device::Trackpad));
#endif
    std::cout << "\n}\n";
}
