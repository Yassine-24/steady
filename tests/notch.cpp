// Compile the same workload against e2227c5 with -DSTEADY_BASELINE to measure
// the original filter. Live input and system permissions are never used.
#include "core/profile.h"
#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <random>

namespace {
using namespace steady;
constexpr double tau = 2 * std::numbers::pi;
constexpr unsigned seed = 20261229;

void check(bool condition, const char *message) {
    if (!condition) {
        std::cerr << message << '\n';
        std::exit(1);
    }
}

struct Generator {
    std::mt19937 random{seed};
    double noise() { return 2. * random() / 4294967296. - 1.; }
    double step(int rate) { return (1. + .20 * noise()) / rate; }
};

struct Summary {
    int count = 0;
    double raw = 0, output = 0;
    double reduction() const { return 100 * (1 - std::sqrt(output / raw)); }
    void add(double input, double result) {
        ++count;
        raw += input;
        output += result;
    }
};

enum class Tone { Exact, Offset, Drifting, Mixed };

Summary measure(Tone scenario, double strength) {
    Generator gen;
    Summary scores;
    for (int rate : {60, 100, 250, 1000})
        for (double center : {2.5, 3.7, 4.9, 6., 7.1, 8.3, 9.5, 11.2})
            for (int direction = 0; direction < 3; ++direction)
                for (double phase : {.1, 1.4, 3.5, 5.1}) {
                    Filter filter;
                    Settings cfg;
                    cfg.algorithm = 4;
                    cfg.strength = strength;
                    cfg.frequency = center;
                    double raw = 0, output = 0;
                    int count = 0;
                    for (double t = 0; t < 6; t += gen.step(rate)) {
                        // Offset alternates sign by starting phase. Drift sweeps
                        // continuously from center - 0.7 to center + 0.7 Hz.
                        double cycles = center * t;
                        if (scenario == Tone::Offset)
                            cycles += (phase < 3 ? -.35 : .35) * t;
                        if (scenario == Tone::Drifting)
                            cycles += .7 * t * (t / 6 - 1.);
                        double a = 5 * std::sin(tau * cycles + phase);
                        double b = 3 * std::cos(tau * cycles + phase);
                        Point p = direction == 0   ? Point{a, 0}
                                  : direction == 1 ? Point{0, a}
                                                   : Point{a, b};
                        if (scenario == Tone::Mixed) {
                            p.x += std::sin(tau * 1.45 * center * t) + gen.noise();
                            p.y += gen.noise();
                        }
                        auto v = filter.process(p, t, cfg);
                        check(std::isfinite(v.x + v.y), "Nonfinite notch output");
                        raw += p.x * p.x + p.y * p.y;
                        output += v.x * v.x + v.y * v.y;
                        ++count;
                    }
                    // Give each six-second trajectory the same weight. Include startup.
                    scores.add(raw / count, output / count);
                }
    return scores;
}

struct Estimation {
    int holds = 0, detected = 0, controls = 0, falsePositives = 0;
    double totalError = 0, worstError = 0;
    Summary replay;
};

Estimation calibrate() {
    Estimation scores;
    Generator gen;
    for (int rate : {60, 100, 125})
        for (double hz : {2.073, 3.448, 4.891, 5.936, 6.474, 7.792, 9.367, 11.915})
            for (double amplitude : {2., 5.})
                for (double phase : {.2, 2.4, 4.6}) {
                    std::vector<Sample> samples;
                    for (double t = 0; t < 10.; t += gen.step(rate)) {
                        auto angle = tau * hz * t + phase;
                        // Add a slow drift and independent noise to both axes.
                        Point p{500 + .25 * t + amplitude * std::sin(angle) + gen.noise(),
                                200 - .40 * t + .6 * amplitude * std::cos(angle) + gen.noise()};
                        samples.push_back({p, t});
                    }
                    auto fit = evaluate(samples, 0, 0, 0);
                    ++scores.holds;
                    if (!fit.hz)
                        continue;
                    ++scores.detected;
                    Settings cfg;
                    cfg.algorithm = 4;
                    cfg.frequency = std::round(100 * fit.hz) / 100;
                    double error = std::abs(hz - cfg.frequency);
                    scores.totalError += error;
                    scores.worstError = std::max(scores.worstError, error);
                    // Independent noisy movement at the estimated frequency,
                    // using a fresh clock, new phase and the original true tone.
                    Filter filter;
                    double raw = 0, output = 0;
                    int count = 0;
                    for (double t = 0; t < 6.; t += gen.step(rate)) {
                        auto angle = tau * hz * t + phase + 1.5;
                        Point p{amplitude * std::sin(angle) + gen.noise(),
                                .6 * amplitude * std::cos(angle) + gen.noise()};
                        auto v = filter.process(p, t, cfg);
                        raw += p.x * p.x + p.y * p.y;
                        output += v.x * v.x + v.y * v.y;
                        ++count;
                    }
                    scores.replay.add(raw / count, output / count);
                }

    Generator controls;
    for (int rate : {60, 100, 125})
        for (int kind = 0; kind < 8; ++kind)
            for (int i = 0; i < 6; ++i) {
                std::vector<Sample> samples;
                double phase = tau * controls.noise();
                for (double t = 0; t < 10.; t += controls.step(rate)) {
                    const double a = std::sin(phase + tau * (4.1 + .2 * i) * t);
                    const double b = std::cos(phase + tau * 9.3 * t);
                    double x = 0;
                    switch (kind) {
                    case 0:
                        x = 4 * controls.noise();
                        break;
                    case 1:
                        x = 2 * t;
                        break;
                    case 2:
                        x = .2 * a;
                        break;
                    case 3:
                        x = 4 * (a + b);
                        break;
                    case 4:
                        x = 5 * (t < 5 ? a : b);
                        break;
                    case 5:
                        x = t < 3 ? 6 * a : 0;
                        break;
                    case 6:
                        x = 4 * std::sin(tau * (3 + t * .25) * t);
                        break;
                    case 7:
                        x = t > 4 && t < 6 ? 30 : 0;
                        break;
                    }
                    samples.push_back({{x, 0}, t});
                }
                ++scores.controls;
                scores.falsePositives += evaluate(samples, 0, 0, 0).hz > 0;
            }
    return scores;
}

void safety() {
    Filter filter;
    Settings cfg;
    cfg.algorithm = 4;
    filter.process({}, 0., cfg);
    filter.process({3, 0}, .01, cfg);
    check(filter.process({50, 0}, .02, cfg).x == 50, "Jump should reset notch");
    cfg.frequency = 12;
    check(filter.process({47, 0}, .03, cfg).x == 47, "Retune should reset notch");
    check(filter.process({44, 0}, .07, cfg).x == 44, "Undersampled notch should reset");
    cfg.algorithm = 0;
    filter.process({50, 0}, .08, cfg);
    cfg.algorithm = 4;
    check(filter.process({49, 0}, .09, cfg).x == 49, "Re-entry should reset notch");
    cfg.strength = 0;
    filter.process({50, 0}, .10, cfg);
    cfg.strength = .55;
    check(filter.process({53, 0}, .11, cfg).x == 53, "Bypass should clear stale state");
    cfg.frequency = 0;
    check(filter.process({51, 0}, .12, cfg).x == 51, "No estimate must not use a guessed tune");

    std::vector<Sample> samples;
    for (int i = 0; i < 1000; ++i)
        samples.push_back({{0., std::sin(tau * 4.56 * i / 100.)}, i / 100.});
    check(std::abs(evaluate(samples, 0, 0, 0).hz - 4.56) < .01, "Vertical-only hold");
    samples[300].seconds = samples[299].seconds;
    check(evaluate(samples, 0, 0, 0).hz == 0, "Duplicate time should not produce a tune");
    samples.erase(samples.begin() + 250, samples.begin() + 350);
    check(evaluate(samples, 0, 0, 0).hz == 0, "Long pause should not produce a tune");
    samples.resize(240);
    check(evaluate(samples, 0, 0, 0).hz == 0, "Short hold should not produce a tune");
}
} // namespace

int main() {
    auto matched = measure(Tone::Exact, .55);
    auto offset = measure(Tone::Offset, .55);
    auto drift = measure(Tone::Drifting, .55);
    auto mixed = measure(Tone::Mixed, .55);
    auto trackpad = measure(Tone::Exact, .42);
    auto fit = calibrate();
    check(fit.detected > 0, "No frequency detected");
    std::cout << std::fixed << std::setprecision(6)
              << "{\n  \"synthetic\": true, \"seed\": " << seed
              << ",\n  \"traces_per_condition\": " << matched.count
              << ",\n  \"matched_mouse_reduction_pct\": " << matched.reduction()
              << ",\n  \"matched_trackpad_reduction_pct\": " << trackpad.reduction()
              << ",\n  \"offset_reduction_pct\": " << offset.reduction()
              << ",\n  \"drift_reduction_pct\": " << drift.reduction()
              << ",\n  \"mixed_reduction_pct\": " << mixed.reduction()
              << ",\n  \"holds\": " << fit.holds << ", \"estimates\": " << fit.detected
              << ",\n  \"mean_abs_error_hz\": " << fit.totalError / fit.detected
              << ", \"max_abs_error_hz\": " << fit.worstError
              << ",\n  \"replay_reduction_pct\": " << fit.replay.reduction()
              << ",\n  \"negative_controls\": " << fit.controls
              << ", \"false_positives\": " << fit.falsePositives << "\n}\n";
#ifndef STEADY_BASELINE
    check(matched.reduction() > 75 && trackpad.reduction() > 70, "Matched tone regression");
    check(offset.reduction() > 45 && drift.reduction() > 40, "Off-center regression");
    check(mixed.reduction() > 60, "Mixed signal regression");
    check(fit.detected == fit.holds && fit.worstError < .02, "Calibration estimate regression");
    check(!fit.falsePositives, "Unreliable trace accepted");
    safety();
#endif
}
