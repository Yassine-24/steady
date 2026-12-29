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
    int algorithm = 0; // adaptive, exponential, moving average, pass through, tuned notch
};
enum class Device { Mouse, Trackpad };
constexpr Settings deviceDefaults(Device device) {
    Settings settings;
    if (device == Device::Trackpad) {
        // Allow short finger drags with less travel and lighter smoothing.
        settings.strength = .42;
        settings.lockRadius = 3;
    }
    return settings;
}
// Track recent movement direction separately from its speed. A straight motion
// that starts from rest should not be treated as a burst of oscillation.
class Adaptive {
    Point velocity{}, trend{};
    double pathSpeed = 0, weight = 0, oscillation = 0, energy = 0, roughness = 0;
    static double squared(Point v) { return v.x * v.x + v.y * v.y; }

  public:
    Point process(Point input, Point motion, Point out, double dt, double k, const Settings &s) {
        const auto previous = velocity;
        const double distance = motion.length();
        pathSpeed += (distance - pathSpeed * dt) / (.045 + dt);
        velocity = velocity + (motion * (1 / dt) - velocity) * (dt / (.045 + dt));
        const double speed2 = squared(velocity);
        const double beta = dt / (.135 + dt);
        trend = trend + (velocity - trend) * beta;
        energy += (speed2 - energy) * beta;
        weight += (1 - weight) * beta;
        roughness += (squared((velocity - previous) * (1 / dt)) - roughness) * beta;

        // The ratio of acceleration to velocity energy approximates squared
        // angular frequency for a sine. Fade in extra smoothing near 3 Hz,
        // only if the path also wanders and its direction keeps changing.
        const double drift2 = squared(trend);
        const double coherence = drift2 / std::max(1e-12, energy * weight);
        const double changes =
            std::clamp((roughness / std::max(1e-9, energy) - 345.) / 180., 0., 1.);
        const double wandering =
            std::clamp((1. - speed2 / std::max(1e-9, pathSpeed * pathSpeed)) * 4., 0., 1.);
        oscillation += (changes - oscillation) * (dt / (.095 + dt));
        const double instability =
            std::clamp((.82 - coherence) * 2., 0., 1.) * oscillation * wandering;
        const double settle = distance < 1e-8 ? 0. : .25 * k * instability;

        // Ease off faster in the direction of travel than across the path.
        // Compensate for slow drift only when a consistent trend is present.
        // The correction fades at high speed and vanishes on stationary input.
        const double knee = s.precision ? 460. : 270.;
        const double r = speed2 / (knee * knee) * (1. - .4 * instability);
        const double tau = .022 * k * (2. - k) + settle;
        const double along = dt / (dt + tau / (1 + r + r * r));
        const double across = dt / (dt + tau / (1 + r * .10));
        const double driftRatio = drift2 / (110. * 110.);
        const Point lead =
            trend * (std::min(1., coherence * 4.5) * settle / (1. + driftRatio * driftRatio));
        const Point delta = input - out + lead;
        const double dot = delta.x * velocity.x + delta.y * velocity.y;
        const Point step =
            delta * across + velocity * ((along - across) * dot / std::max(1e-9, speed2));
        return {input.x + (out.x + step.x - input.x) * s.horizontal,
                input.y + (out.y + step.y - input.y) * s.vertical};
    }
};
class Filter {
    Adaptive adaptive;
    Point last{}, out{}, low{}, band{};
    double notchHz = 0;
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
            notchHz = s.algorithm == 4 && s.strength > 0 ? s.frequency : 0;
            samples.fill(input);
            adaptive = {};
            stamp = t;
            return out = last = input;
        }
        dt = std::max(dt, 0.0001);
        const auto motion = input - last;
        last = input;
        stamp = t;
        auto k = s.strength <= 0 ? 0. : std::min(1., s.strength + (s.precision ? .16 : 0));
        samples[index] = input;
        index = (index + 1) % int(samples.size());
        if (s.algorithm != 4 || k == 0)
            notchHz = 0;
        if (s.algorithm == 0 && k > 0)
            return out = adaptive.process(input, motion, out, dt, k, s);
        adaptive = {};
        if (s.algorithm == 3 || k == 0)
            return out = input;
        // Trapezoidal state-variable notch, prewarped for each actual sample interval.
        if (s.algorithm == 4) {
            const double hz = s.frequency;
            const auto previous = samples[(index + samples.size() - 2) % samples.size()];
            // Re-prime at the current point instead of ringing after a jump, an
            // undersampled interval, a frequency change or returning from another filter.
            if (!(hz >= 1 && hz <= 12) || hz != notchHz || hz * dt >= .4 ||
                (input - previous).length() > std::max(12., 1600 * dt)) {
                low = input;
                band = {};
                notchHz = hz;
                return out = input;
            }
            const double g = std::tan(std::numbers::pi * hz * dt);
            // Broaden the stop band as the frequency increases while bounding
            // the low-frequency group delay to 18 ms at full depth.
            const double damping = .018 * 2 * std::numbers::pi * hz;
            auto v = (band + (input - low) * g) * (1. / (1 + g * (g + damping)));
            low = low + v * (2 * g);
            band = v * 2 - band;
            const double dry = 1. - k;
            const double depth = 1. - dry * dry * dry * dry * dry;
            auto cut = v * (damping * depth);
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
            double tau = .023 * a;
            return a == 0 ? p : old + (p - old) * (dt / (dt + tau));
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
    Point anchor{}, pressOrigin{}, previousUp{}, output{};
    bool pressed = false, slipped = false, skipUp = false, begun = false;
    bool nearPress = false, nearAnchor = false;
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
        // Events can be relative to the physical press or the corrected
        // cursor. The entire gesture must fit inside one of those radii.
        // Once it leaves one, do not let a drag lock to that point again.
        bool locked = false;
        if (pressed && !held && s.protect && !slipped) {
            nearPress = nearPress && (raw - pressOrigin).length() <= s.lockRadius;
            nearAnchor = nearAnchor && (raw - anchor).length() <= s.lockRadius;
            locked = nearPress || nearAnchor;
        }
        if (type == Kind::move || type == Kind::drag) {
            if (locked)
                return {Kind::discard, anchor};
            if (pressed)
                slipped = true;
            lastMotion = time;
            begun = true;
            return pass(held ? Kind::drag : type, filter.process(raw, time, s));
        }
        const bool recent = begun && time >= lastMotion && time - lastMotion < .12;
        Point p = recent && (raw - output).length() < 40 ? output : raw;
        if (type == Kind::down) {
            skipUp = false;
            if (held) {
                held = pressed = false;
                skipUp = true;
                lastUp = -100;
                return pass(Kind::up, p);
            }
            if (!armed && s.repeats && time >= lastUp && (time - lastUp) * 1000 < s.repeatMs &&
                (previousUp - p).length() < 8) {
                skipUp = true;
                return {Kind::discard, p};
            }
            held = armed;
            armed = false;
            pressed = true;
            slipped = false;
            anchor = p;
            pressOrigin = raw;
            nearPress = nearAnchor = true;
        } else if (type == Kind::up) {
            if (held)
                return {Kind::discard, p};
            if (locked)
                p = anchor;
            lastUp = pressed && !slipped ? time : -100;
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
