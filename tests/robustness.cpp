// Independent synthetic evaluation. Freeze this grid before measuring a new build.
// Definitions and interpretation are in docs/ROBUSTNESS.md.
#include "core/engine.h"
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <iomanip>
#include <iostream>
#include <numbers>
#include <random>
#include <stdexcept>

namespace {
using namespace steady;
using std::cout;
constexpr unsigned seed = 318271;
constexpr double pi = std::numbers::pi;
constexpr int rates[] = {75, 120, 240, 500};
constexpr double tones[] = {2.75, 4.75, 7.25, 10.25};
constexpr double amplitudes[] = {1.5, 4., 8., 12.};
constexpr int speeds[] = {10, 40, 120, 400, 800};
constexpr Point sizes[] = {{12, 12}, {20, 16}, {32, 24}};
constexpr double arrival[] = {.9, 1., 1.2};

double dot(Point a, Point b) { return a.x * b.x + a.y * b.y; }
double sq(Point p) { return dot(p, p); }
Point direction(double angle) { return {std::cos(angle), std::sin(angle)}; }

struct Generator {
    std::mt19937 rng;
    double uniform() { return rng() / 2147483648. - 1.; }
    Point noise() { return {uniform(), uniform()}; }
};

struct Clock {
    Generator &gen;
    int rate, interval = 0;
    double next(double now, double end) {
        double dt = (1. + .32 * gen.uniform() + (++interval % 31 == 0)) / rate;
        return std::min(end, now + dt);
    }
};

enum class Wave { Axis, Chirp, Mixed, Broadband, Reach };
struct Signal {
    double hz, amplitude, phase;
    Point axis;

    Point at(Wave wave, double t, double duration, Generator &gen) const {
        bool drift = wave == Wave::Chirp || wave == Wave::Reach;
        double a = phase + 2 * pi * hz * t * (drift ? .7 + .3 * t / duration : 1.);
        Point p{std::sin(a), 0};
        if (wave == Wave::Chirp)
            p.y = .55 * std::cos(a);
        if (wave == Wave::Mixed || wave == Wave::Reach) {
            p.x += .35 * std::sin(1.6 * a);
            p.y = .55 * std::cos(.73 * a);
            p = p + gen.noise() * .2;
        }
        if (wave == Wave::Broadband)
            p = gen.noise();
        return (axis * p.x + Point{-axis.y, axis.x} * p.y) * amplitude;
    }
};

Point step(Pointer &pointer, Kind kind, Point raw, double t, const Settings &s) {
    auto [action, output] = pointer.step(kind, raw, t, s);
    if (action != kind || !std::isfinite(output.x) || !std::isfinite(output.y))
        throw std::runtime_error("Unexpected pointer action or non-finite coordinate");
    return output;
}

template <typename Key, typename Score, std::size_t N>
void group(const char *name, const Key (&labels)[N], const Score (&rows)[N]) {
    cout << ",\n    \"" << name << "\": {";
    for (std::size_t i = 0; i < N; ++i) {
        cout << (i ? ",\n      " : "\n      ") << "\"" << labels[i] << "\": ";
        rows[i].print();
    }
    cout << "\n    }";
}

struct Hold {
    int traces = 0, samples = 0, better = 0, worse = 0;
    double raw = 0, assisted = 0;

    void record(int n, double before, double after) {
        ++traces;
        samples += n;
        raw += before;
        assisted += after;
        better += after < before - 1e-9;
        worse += after > before + 1e-9;
    }
    void print() const {
        cout << "{\"traces\":" << traces << ",\"samples\":" << samples << ",\"better\":" << better
             << ",\"worse\":" << worse << ",\"raw_rms\":" << std::sqrt(raw / traces)
             << ",\"assisted_rms\":" << std::sqrt(assisted / traces)
             << ",\"reduction_pct\":" << 100 * (1 - std::sqrt(assisted / raw)) << "}";
    }
};

void holds(const Settings &s) {
    Generator gen{std::mt19937(seed)};
    constexpr double duration = 2.5;
    constexpr const char *names[] = {"axis", "chirp", "mixed", "broadband"};
    Hold all, byWave[4], byRate[4];
    for (int w = 0; w < 4; ++w)
        for (int r = 0; r < 4; ++r)
            for (double amplitude : amplitudes)
                for (double hz : tones)
                    for (int i = 0; i < 8; ++i) {
                        Signal signal{hz, amplitude, pi * gen.uniform(), direction(i * pi / 4)};
                        Clock clock{gen, rates[r]};
                        Pointer pointer;
                        double t = 0, raw = 0, assisted = 0;
                        Point p = signal.at(Wave(w), 0, duration, gen);
                        Point q = step(pointer, Kind::move, p, 0, s);
                        int samples = 1;
                        while (t < duration) {
                            double next = clock.next(t, duration);
                            auto a = signal.at(Wave(w), next, duration, gen);
                            auto b = step(pointer, Kind::move, a, next, s);
                            raw += (sq(p) + sq(a)) * .5 * (next - t);
                            assisted += (sq(q) + sq(b)) * .5 * (next - t);
                            p = a;
                            q = b;
                            t = next;
                            ++samples;
                        }
                        for (Hold *h : {&all, &byWave[w], &byRate[r]})
                            h->record(samples, raw / duration, assisted / duration);
                    }
    cout << ",\n    \"holds\": ";
    all.print();
    group("holds_by_signal", names, byWave);
    group("holds_by_rate", rates, byRate);
}

struct Sweep {
    int paths = 0, missed = 0;
    double energy = 0, lag = 0, turnError = 0, extraTime = 0, maxExtra = 0;

    void run(const Settings &s, Clock clock, Point axis, int speed) {
        ++paths;
        Pointer pointer;
        double t = 0;
        Point raw{}, out = step(pointer, Kind::move, raw, t, s);
        for (int leg = 0; leg < 3; ++leg) {
            Point dir = axis * (leg == 1 ? -1 : 1);
            double first = 0;
            bool reversed = leg == 0;
            // Sample the midpoint and turn exactly, with irregular events between them.
            for (double end : {leg + .5, leg + 1.}) {
                while (t < end) {
                    double next = clock.next(t, end);
                    double u = next - leg;
                    Point a = axis * (speed * (leg == 1 ? 1 - u : u));
                    Point b = step(pointer, Kind::move, a, next, s);
                    energy += .5 * (sq(raw - out) + sq(a - b)) * (next - t);
                    if (t >= leg + .5)
                        lag += .5 * dot((raw - out) + (a - b), dir) * (next - t) / speed;
                    if (!first)
                        first = next;
                    if (!reversed && dot(b - out, dir) > 1e-9) {
                        reversed = true;
                        extraTime += next - first;
                        maxExtra = std::max(maxExtra, next - first);
                    }
                    raw = a;
                    out = b;
                    t = next;
                }
            }
            if (!reversed) {
                ++missed;
                extraTime += t - first;
                maxExtra = std::max(maxExtra, t - first);
            }
            if (leg < 2)
                turnError += (raw - out).length();
        }
    }

    void print() const {
        cout << "{\"paths\":" << paths << ",\"turns\":" << 2 * paths
             << ",\"path_error_rms\":" << std::sqrt(energy / (3 * paths))
             << ",\"steady_lag_ms\":" << 1000 * lag / (1.5 * paths)
             << ",\"mean_turn_error\":" << turnError / (2 * paths)
             << ",\"mean_extra_turn_ms\":" << 1000 * extraTime / (2 * paths)
             << ",\"max_extra_turn_ms\":" << 1000 * maxExtra << ",\"unreversed\":" << missed << "}";
    }
};

void sweeps(const Settings &s) {
    Generator gen{std::mt19937(seed + 1)};
    Sweep lines[5];
    for (int i = 0; i < 5; ++i)
        for (int rate : rates)
            for (int j = 0; j < 32; ++j)
                lines[i].run(s, Clock{gen, rate}, direction(j % 8 * pi / 4), speeds[i]);
    group("lines_by_speed", speeds, lines);
}

struct Hits {
    int total = 0, raw = 0, assisted = 0, gained = 0, lost = 0;
    double before = 0, after = 0;

    void record(Point size, Point a, Point b) {
        auto inside = [size](Point p) {
            return 2 * std::abs(p.x) <= size.x && 2 * std::abs(p.y) <= size.y;
        };
        bool x = inside(a), y = inside(b);
        ++total;
        raw += x;
        assisted += y;
        gained += !x && y;
        lost += x && !y;
        before += sq(a);
        after += sq(b);
    }
    void print() const {
        cout << "{\"sequences\":" << total / 12 << ",\"presses\":" << total
             << ",\"raw_hits\":" << raw << ",\"assisted_hits\":" << assisted
             << ",\"raw_misses\":" << total - raw << ",\"assisted_misses\":" << total - assisted
             << ",\"gained\":" << gained << ",\"lost\":" << lost
             << ",\"raw_hit_pct\":" << 100. * raw / total
             << ",\"assisted_hit_pct\":" << 100. * assisted / total
             << ",\"gain_pp\":" << 100. * (assisted - raw) / total
             << ",\"raw_rms\":" << std::sqrt(before / total)
             << ",\"assisted_rms\":" << std::sqrt(after / total) << "}";
    }
};

void ring(const Settings &s, Generator &gen, Clock clock, double hz, double amplitude, double reach,
          int timing, Point size, Hits &all, Hits &timeGroup, Hits &sizeGroup) {
    constexpr double press = .0451;
    double travel = reach * arrival[timing], duration = 12 * (travel + press);
    Signal signal{hz, amplitude, pi * gen.uniform(), direction(pi * gen.uniform())};
    double angle = pi * gen.uniform(), rotation = (gen.uniform() > 0 ? 1 : -1) * 5 * pi / 6;
    Point aim = direction(angle) * 110;
    double t = 0;
    Pointer pointer;
    step(pointer, Kind::move, aim + signal.at(Wave::Reach, t, duration, gen), t, s);
    for (int i = 1; i <= 12; ++i) {
        Point center = direction(angle + i * rotation) * 110;
        Point destination = center + gen.noise() * 4;
        Point start = aim, raw;
        double begin = t, end = begin + travel;
        while (t < end) {
            t = clock.next(t, end);
            double progress = .5 - .5 * std::cos(pi * std::min(1., (t - begin) / reach));
            aim = start + (destination - start) * progress;
            raw = aim + signal.at(Wave::Reach, t, duration, gen);
            step(pointer, Kind::move, raw, t, s);
        }
        Point down = step(pointer, Kind::down, raw, t + .0001, s);
        for (Hits *h : {&all, &timeGroup, &sizeGroup})
            h->record(size, raw - center, down - center);
        t += press;
        step(pointer, Kind::up, raw, t, s);
    }
}

void targets(const Settings &s) {
    Generator gen{std::mt19937(seed + 2)};
    constexpr const char *timeNames[] = {"early", "on_time", "late"};
    constexpr const char *sizeNames[] = {"12x12", "20x16", "32x24"};
    Hits all, byTime[3], bySize[3];
    for (int rate : rates)
        for (double hz : tones)
            for (double amplitude : amplitudes)
                for (double reach : {.30, .47, .73})
                    for (int timing = 0; timing < 3; ++timing)
                        for (int size = 0; size < 3; ++size)
                            ring(s, gen, Clock{gen, rate}, hz, amplitude, reach, timing,
                                 sizes[size], all, byTime[timing], bySize[size]);
    cout << ",\n    \"targets\": ";
    all.print();
    group("targets_by_timing", timeNames, byTime);
    group("targets_by_size", sizeNames, bySize);
}

void report(const char *name, const Settings &s) {
    cout << "  \"" << name << "\": {\n    \"algorithm\":" << s.algorithm
         << ",\"strength\":" << s.strength << ",\"lock_radius\":" << s.lockRadius;
    holds(s);
    sweeps(s);
    targets(s);
    cout << "\n  }";
}
} // namespace

int main() {
    cout << std::fixed << std::setprecision(6)
         << "{\n  \"protocol\": \"robustness-1\", \"synthetic\": true, \"seed\": " << seed << ",\n";
#ifdef STEADY_BASELINE
    report("original", steady::Settings{});
#else
    report("mouse", steady::deviceDefaults(steady::Device::Mouse));
    cout << ",\n";
    report("trackpad", steady::deviceDefaults(steady::Device::Trackpad));
#endif
    cout << "\n}\n";
}
