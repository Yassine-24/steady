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
    CHECK(evaluate({}, 0, 0, 4).radius == 7);
    CHECK(evaluate({}, 0, 0, 15).radius == 12);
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
        s.precision = true;
        CHECK(f.process({6, 0}, 12.003, s).x == 6);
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
    const auto mouse = deviceDefaults(Device::Mouse);
    const auto trackpad = deviceDefaults(Device::Trackpad);
    CHECK(trackpad.strength < mouse.strength && trackpad.lockRadius < mouse.lockRadius);
    Filter finger, cursor;
    finger.process({}, 0, trackpad);
    cursor.process({}, 0, mouse);
    CHECK(finger.process({8, 0}, .008, trackpad).x > cursor.process({8, 0}, .008, mouse).x);
    for (const auto &device : {mouse, trackpad}) {
        Pointer click;
        CHECK(click.step(down, {}, 0, device).kind == down);
        CHECK(click.step(drag, {0, device.lockRadius}, .01, device).kind == discard);
        CHECK(click.step(drag, {0, device.lockRadius + 1}, .02, device).kind == drag);
        CHECK(click.step(up, {0, device.lockRadius + 1}, .03, device).kind == up);
    }
    CHECK(run(down, 0, 1) == down);
    CHECK(run(drag, .01, 3) == discard);
    CHECK(run(up, .02, 2) == up);
    CHECK(run(down, .04, 2) == discard);
    CHECK(run(up, .06, 2) == discard);
    CHECK(run(down, .2, 3) == down);
    CHECK(run(drag, .22, 16) == drag);
    CHECK(run(up, .23, 16) == up);
    // The OS may report either the original press location or the corrected
    // cursor position. A one-point slip must not turn into an unwanted drag.
    // Use the exponential filter to control the press offset independently
    // of the adaptive filter's speed curve.
    s.algorithm = 1;
    s.strength = .5;
    for (bool rebased : {false, true}) {
        p.clear();
        CHECK(run(move, 1, 0) == move);
        CHECK(run(move, 1.004, 32) == move);
        const double hover = p.position().x;
        CHECK(32 - hover > s.lockRadius && 32 - hover < 40);
        CHECK(run(down, 1.005, 32) == down && p.position().x == hover);
        const auto origin = rebased ? hover : 32.;
        CHECK(run(drag, 1.006, origin + 1) == discard && !p.dragging());
        CHECK(run(up, 1.30, origin) == up && p.position().x == hover);
    }
    p.clear();
    CHECK(run(move, 1, 0) == move);
    CHECK(run(move, 1.004, 32) == move);
    CHECK(run(down, 1.005, 32) == down);
    CHECK(run(drag, 1.006, 38) == drag && p.dragging());
    CHECK(run(up, 1.007, 38) == up && !p.dragging());
    // Moving deliberately toward the other possible origin must not expand
    // the lock radius. Set up a predictable eight-point filtering offset.
    p.clear();
    CHECK(run(move, 0, 0) == move);
    CHECK(run(move, .0115, 16) == move && std::abs(p.position().x - 8.) < .01);
    CHECK(run(down, .012, 16) == down);
    CHECK(run(drag, .013, 15) == discard);
    CHECK(run(drag, .014, 10) == drag && p.dragging());
    CHECK(run(up, .015, 10) == up);
    // A four-point slip can be inside both candidate radii, closer to the
    // visible one, then return to the physical press. This is still a click.
    p.clear();
    CHECK(run(move, 0, 0) == move);
    CHECK(run(move, .0115, 12) == move && std::abs(p.position().x - 6.) < .01);
    CHECK(run(down, .012, 12) == down);
    CHECK(run(drag, .013, 8) == discard);
    CHECK(run(drag, .014, 12) == discard);
    CHECK(run(up, .3, 12) == up && std::abs(p.position().x - 6.) < .01);
    s = mouse;
    s.repeats = true;
    // Enabling mid-press must not swallow the next real click. Replayed or
    // non-monotonic input must not inherit future click or hover positions.
    p.clear();
    CHECK(run(up, 2, 100) == up);
    CHECK(run(down, 2.02, 100) == down);
    CHECK(run(up, 2.04, 100) == up);
    CHECK(run(down, 1, 100) == down);
    CHECK(run(up, 1.05, 100) == up);
    CHECK(run(move, 2, 100) == move);
    CHECK(run(down, 1.5, 110) == down && p.position().x == 110);
    CHECK(run(up, 1.55, 110) == up);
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
