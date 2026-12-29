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
// Estimate only reproducible oscillations from the optional resting exercise.
// This runs once per hold, never in the system input callback.
inline double restingFrequency(const std::vector<Sample> &trace, double rawRms) {
    if (trace.size() < 80 || rawRms < .35)
        return 0;
    const double start = trace.front().seconds;
    const double duration = trace.back().seconds - start;
    if (duration < 4 || duration > 15)
        return 0;
    // Weight by time rather than event count. Fit and remove a straight line
    // so a hand slowly drifting during the hold doesn't produce a false tune.
    struct Observation {
        Point residual;
        double time, weight;
    };
    std::vector<Observation> window;
    window.reserve(trace.size());
    Point center{}, slope{};
    double moment = 0;
    for (size_t i = 0; i < trace.size(); ++i) {
        double left = i ? trace[i].seconds - trace[i - 1].seconds : 0;
        if (i && (left <= 0 || left > .15))
            return 0;
        double right = i + 1 < trace.size() ? trace[i + 1].seconds - trace[i].seconds : 0;
        const double weight = (left + right) * .5;
        const double time = trace[i].seconds - start - duration / 2;
        center = center + trace[i].point * weight;
        slope = slope + trace[i].point * (weight * time);
        moment += weight * time * time;
        window.push_back({trace[i].point, time, weight});
    }
    center = center * (1. / duration);
    slope = slope * (1. / moment);
    double energy[2]{}, span[2]{};
    for (auto &sample : window) {
        int half = sample.time >= 0;
        sample.residual = sample.residual - center - slope * sample.time;
        const auto magnitude = sample.residual.length();
        energy[half] += sample.weight * magnitude * magnitude;
        span[half] += sample.weight;
        sample.residual = sample.residual * sample.weight;
    }
    if (std::min(energy[0], energy[1]) < duration * .04 ||
        std::min(energy[0], energy[1]) < .12 * std::max(energy[0], energy[1]))
        return 0;

    // Project both axes onto sine and cosine using the real timestamps.
    // Require most energy at one frequency and a strong peak in BOTH halves.
    const auto power = [](Point re, Point im) {
        return 2. * (re.x * re.x + re.y * re.y + im.x * im.x + im.y * im.y);
    };
    const double high = std::min(12., (trace.size() - 1) / (3. * duration));
    double peak = 0, hz = 0;
    auto probe = [&](double f) {
        Point re[2]{}, im[2]{};
        for (const auto &s : window) {
            int i = s.time >= 0;
            const auto phase = 2 * std::numbers::pi * f * s.time;
            re[i] = re[i] + s.residual * std::cos(phase);
            im[i] = im[i] + s.residual * std::sin(phase);
        }
        const double p = power(re[0] + re[1], im[0] + im[1]);
        if (p > peak && power(re[0], im[0]) > .45 * energy[0] * span[0] &&
            power(re[1], im[1]) > .45 * energy[1] * span[1]) {
            peak = p;
            hz = f;
        }
    };
    const double spacing = .25 / duration;
    for (double f = 2; f < high; f += spacing)
        probe(f);
    if (high >= 2)
        probe(high);
    if (!hz)
        return 0;
    const auto coarse = hz;
    for (int i = -8; i <= 8; ++i) {
        double f = coarse + i * spacing / 8;
        if (i && f >= 2 && f <= high)
            probe(f);
    }
    return peak > .60 * duration * (energy[0] + energy[1]) ? hz : 0;
}

inline Fit evaluate(const std::vector<Sample> &trace, double missRate, double lineDeviation,
                    double clickSlip) {
    const auto radius = std::clamp(3 + clickSlip, 3., 12.);
    // The click exercise is independent of the optional resting hold.
    if (trace.size() < 6)
        return {.60, .32, radius, 0, 0};
    Point center{};
    for (auto s : trace) {
        if (!std::isfinite(s.point.x) || !std::isfinite(s.point.y) || !std::isfinite(s.seconds))
            return {.60, .32, radius, 0, 0};
        center = center + s.point;
    }
    center = center * (1. / trace.size());
    double sum = 0;
    for (auto s : trace) {
        double d = (s.point - center).length();
        sum += d * d;
    }
    const double rms = std::sqrt(sum / trace.size());
    const double hz = restingFrequency(trace, rms);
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
    return {base + .16, base - .16, radius, hz, rms};
}
} // namespace steady
