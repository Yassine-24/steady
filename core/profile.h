#pragma once
#include "engine.h"
#include <vector>
#include <limits>

namespace steady {
struct Sample {
    Point point;
    double seconds;
};
struct Fit {
    double steady, responsive, radius, hz, rms;
};
// A short hold is sufficient to estimate jitter, not diagnose its cause.
// Ignore DC and suppress a spurious frequency report on very quiet input.
inline Fit evaluate(const std::vector<Sample> &trace, double missRate, double lineDeviation,
                    double clickSlip) {
    if (trace.size() < 6)
        return {.60, .32, 5, 0, 0};
    Point center{};
    for (auto s : trace)
        center = center + s.point;
    center = center * (1. / trace.size());
    double sum = 0;
    for (auto s : trace) {
        double d = (s.point - center).length();
        sum += d * d;
    }
    double rms = std::sqrt(sum / trace.size()), hz = 0, peak = 0;
    const auto duration = trace.back().seconds - trace.front().seconds;
    if (rms > .2 && duration > 1.5) {
        for (double f = 2; f < std::min(13., trace.size() / (2. * duration)); f += .125) {
            Point re{}, im{};
            for (auto s : trace) {
                double phase = 2 * std::numbers::pi * f * (s.seconds - trace.front().seconds);
                re = re + (s.point - center) * std::cos(phase);
                im = im + (s.point - center) * std::sin(phase);
            }
            double power = std::hypot(re.length(), im.length()) / trace.size();
            if (power > peak && power > rms * .18) {
                hz = f;
                peak = power;
            }
        }
    }
    double best = .5, cost = std::numeric_limits<double>::infinity();
    for (int i = 1; i <= 9; i++) {
        Filter filter;
        Settings s;
        s.strength = i * .1;
        double residual = 0;
        for (auto sample : trace)
            residual += (filter.process(sample.point, sample.seconds, s) - center).length();
        double score = residual / trace.size() + s.strength * s.strength * .50;
        if (score < cost) {
            best = s.strength;
            cost = score;
        }
    }
    auto base = std::clamp(best * .65 + .12 + missRate * .28 + std::min(.1, lineDeviation * .004),
                           .26, .81);
    return {base + .16, base - .16, std::clamp(3 + clickSlip, 3., 12.), hz, rms};
}
} // namespace steady
