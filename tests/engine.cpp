#include "core/timing.h"
#include "core/session.h"
#include "core/profile.h"
#include <iostream>
#include <cstdlib>
using namespace steady;
#define CHECK(x)                                                                                   \
    do {                                                                                           \
        if (!(x)) {                                                                                \
            std::cerr << "Failed: " << #x << " at " << __LINE__ << "\n";                           \
            std::exit(1);                                                                          \
        }                                                                                          \
    } while (false)
int main() {
    using namespace std::chrono_literals;
    auto start = std::chrono::steady_clock::time_point{};
    Session trial(true, start), regular(false, start);
    CHECK(!trial.expired(start + 29999ms) && trial.expired(start + 30s));
    CHECK(!regular.expired(start + 24h));
    Settings enabled;
    enabled.repeats = true;
    CHECK(!trial.canArm() && !trial.apply(enabled).repeats && !trial.apply(enabled).protect);
    CHECK(regular.canArm() && regular.apply(enabled).repeats && regular.apply(enabled).protect);
    CHECK(trial.apply(enabled).strength == enabled.strength);
    Timing times;
    for (int i = 0; i < 100; ++i)
        times.record(i * 1000);
    times.record(1000000);
    auto report = times.snapshot(1);
    CHECK(report.events == 101 && report.breaches == 1 && report.worstNs == 1000000);
    CHECK(report.medianUs == 51 && report.p95Us == 96);
    times.clear();
    CHECK(!times.snapshot(0).events);
    std::vector<Sample> samples;
    for (int i = 0; i < 1000; i++)
        samples.push_back({{5 * std::sin(2 * std::numbers::pi * 6 * i / 100.), 0}, i / 100.});
    auto fit = evaluate(samples, .1, 0, 1);
    CHECK(std::abs(fit.hz - 6) < .2);
    CHECK(fit.steady > fit.responsive);
    for (int a = 0; a < 5; ++a) {
        Filter f;
        Settings s;
        s.algorithm = a;
        double energy = 0, source = 0;
        for (auto v : samples) {
            auto p = f.process(v.point, v.seconds, s);
            CHECK(std::isfinite(p.x) && p.y == 0);
            source += v.point.x * v.point.x;
            energy += p.x * p.x;
        }
        CHECK(a == 3 ? energy == source : energy < source);
        if (a == 4) {
            double reduction = 100 * (1 - std::sqrt(energy / source));
            std::cout << "Matched 6 Hz reduction: " << reduction << "%\n";
            CHECK(reduction > 70);
        }
        CHECK(f.process({42, 0}, 12, s).x == 42);
        s.strength = 0;
        CHECK(f.process({4, 0}, 12.002, s).x == 4);
        s.strength = .8;
        s.vertical = 0;
        CHECK(f.process({0, 11}, 12.006, s).y == 11);
    }
    // A flat input with a deliberate reversal must track both directions.
    // Replay exactly, including a duplicate timestamp, a gap and a display jump.
    for (int mode = 0; mode < 5; ++mode) {
        Settings cfg;
        cfg.algorithm = mode;
        Filter first, replay;
        double turning = 0, end = 0;
        for (int i = 0; i <= 400; ++i) {
            const double t = i * .005;
            const Point raw{100 * (1 - std::abs(1 - t)), 0};
            auto a = first.process(raw, t, cfg);
            auto b = replay.process(raw, t, cfg);
            CHECK(a.x == b.x && a.y == 0 && b.y == 0);
            if (i == 200)
                turning = a.x;
            end = a.x;
        }
        CHECK(turning > 95 && std::abs(end) < 5);
        CHECK(first.process({18, 0}, 2, cfg).x == 18);
        CHECK(first.process({28, 0}, 2.25, cfg).x == 28);
        CHECK(first.process({-900, 0}, 2.26, cfg).x == -900);
    }
    Pointer p;
    Settings s;
    s.repeats = true;
    auto run = [&](Kind k, double t, double x) { return p.step(k, {x, 0}, t, s).kind; };
    using enum Kind;
    CHECK(run(down, 0, 1) == down);
    CHECK(run(drag, .01, 3) == discard);
    CHECK(run(up, .02, 2) == up);
    CHECK(run(down, .04, 2) == discard);
    CHECK(run(up, .06, 2) == discard);
    CHECK(run(down, .2, 3) == down);
    CHECK(run(drag, .22, 16) == drag);
    CHECK(run(up, .23, 16) == up);
    p.clear();
    p.armed = true;
    CHECK(run(down, 1, 3) == down);
    CHECK(run(up, 1.01, 3) == discard);
    CHECK(run(move, 1.02, 15) == drag);
    CHECK(run(down, 1.03, 15) == up);
    CHECK(run(up, 1.04, 15) == discard);
    CHECK(!p.held && !p.armed);
    CHECK(run(move, 1.05, 15) == move);
    Recovery r;
    CHECK(!r.attempt(false, false, true, true));
    CHECK(!r.attempt(true, true, true, true));
    CHECK(!r.attempt(true, false, false, true));
    CHECK(!r.attempt(true, false, true, false));
    CHECK(r.attempt(true, false, true, true));
    CHECK(!r.attempt(true, false, true, true));
    std::cout << "Engine checks passed\n";
}
