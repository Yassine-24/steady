#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>
#include <cstddef>

namespace steady {
struct Point {
    double x = 0, y = 0;
    Point operator+(Point p) const { return {x + p.x, y + p.y}; }
    Point operator-(Point p) const { return {x - p.x, y - p.y}; }
    Point operator*(double s) const { return {x * s, y * s}; }
    double length() const { return std::hypot(x, y); }
};
struct Settings {
    double strength = .55, horizontal = 1, vertical = 1, lockRadius = 5, repeatMs = 85;
    bool precision = false, protect = true, repeats = false;
    double frequency = 6;
    int algorithm = 0; // adaptive, exponential, moving average, pass through
};
class Filter {
    Point last{}, out{}, velocity{}, low{}, band{};
    double stamp = -1;
    std::array<Point, 12> samples{};
    int index = 0;

  public:
    void reset() { *this = Filter{}; }
    Point process(Point input, double t, const Settings &s) {
        double dt = t - stamp;
        if (stamp < 0 || dt <= 0 || dt > .12 || (input - last).length() > 220) {
            low = input;
            band = {};
            samples.fill(input);
            velocity = {};
            stamp = t;
            return out = last = input;
        }
        dt = std::max(dt, 0.0001);
        velocity = velocity + ((input - last) * (1 / dt) - velocity) * (dt / (.045 + dt));
        last = input;
        stamp = t;
        auto k = std::clamp(s.strength + (s.precision ? .16 : 0), 0., 1.);
        samples[index] = input;
        index = (index + 1) % int(samples.size());
        if (s.algorithm == 3 || k == 0)
            return out = input;
        // Lab only. A trapezoidal state-variable notch uses the actual sample interval.
        // Damping scales with the center frequency to limit lag on slow sweeps.
        if (s.algorithm == 4) {
            auto hz = std::clamp(s.frequency, 1., 12.);
            double g = std::tan(std::numbers::pi * std::min(.4, hz * dt));
            double damping = .012 * 2 * std::numbers::pi * hz;
            auto v = (band + (input - low) * g) * (1. / (1 + g * (g + damping)));
            low = low + v * (2 * g);
            band = v * 2 - band;
            auto cut = v * (damping * std::min(1., k * 1.65));
            return out = {input.x - cut.x * s.horizontal, input.y - cut.y * s.vertical};
        }
        Point mean{};
        int n = std::clamp(int(std::round(.036 / dt)), 2, 12);
        if (s.algorithm == 2)
            for (int i = 1; i <= n; ++i)
                mean = mean + samples[(index + 12 - i) % 12] * (1. / n);
        auto blend = [&](double p, double old, double m, double axis) {
            double a = k * axis;
            if (s.algorithm == 2)
                return p + (m - p) * a;
            double hz = 1 / (2 * std::numbers::pi * std::max(.00001, .023 * a));
            if (s.algorithm == 0)
                hz += velocity.length() * (s.precision ? .006 : .020);
            double alpha = 1 / (1 + 1 / (2 * std::numbers::pi * hz * dt));
            return a == 0 ? p : old + (p - old) * alpha;
        };
        return out = {blend(input.x, out.x, mean.x, s.horizontal),
                      blend(input.y, out.y, mean.y, s.vertical)};
    }
};

enum class Kind { move, down, up, drag, discard };
struct Action {
    Kind kind;
    Point point;
};
class Pointer {
    Filter filter;
    Point anchor{}, previousUp{}, output{};
    bool pressed = false, slipped = false, skipUp = false, begun = false;
    double lastUp = -100, lastMotion = -100;

  public:
    bool armed = false, held = false;
    bool dragging() const { return held || (pressed && slipped); }
    Point position() const { return output; }
    void clear() { *this = Pointer{}; }
    Action step(Kind type, Point raw, double time, const Settings &s) {
        auto pass = [&](Kind k, Point p) {
            output = p;
            return Action{k, p};
        };
        if (skipUp && (type == Kind::up || type == Kind::drag)) {
            if (type == Kind::up)
                skipUp = false;
            return {Kind::discard, output};
        }
        if (type == Kind::move || type == Kind::drag) {
            if (pressed && !held && s.protect && !slipped &&
                (raw - anchor).length() <= s.lockRadius)
                return {Kind::discard, anchor};
            if (pressed)
                slipped = true;
            lastMotion = time;
            begun = true;
            return pass(held ? Kind::drag : type, filter.process(raw, time, s));
        }
        Point p = begun && time - lastMotion < .12 && (raw - output).length() < 40 ? output : raw;
        if (type == Kind::down) {
            skipUp = false;
            if (held) {
                held = pressed = false;
                skipUp = true;
                lastUp = -100;
                return pass(Kind::up, p);
            }
            if (!armed && s.repeats && (time - lastUp) * 1000 < s.repeatMs &&
                (previousUp - p).length() < 8) {
                skipUp = true;
                return {Kind::discard, p};
            }
            held = armed;
            armed = false;
            pressed = true;
            slipped = false;
            anchor = p;
        } else if (type == Kind::up) {
            if (held)
                return {Kind::discard, p};
            if (pressed && !slipped && s.protect && (raw - anchor).length() <= s.lockRadius)
                p = anchor;
            lastUp = slipped ? -100 : time;
            previousUp = p;
            pressed = false;
        }
        return pass(type, p);
    }
};

struct Recovery {
    bool retried = false;
    bool attempt(bool timeout, bool drag, bool enabled, bool allowed) {
        if (!timeout || drag || !enabled || !allowed || retried)
            return false;
        retried = true;
        return true;
    }
};
} // namespace steady
