// Synthetic input only. Exercise the production pointer state machine without
// installing a system hook, posting events, or assuming a particular filter lag.
#include "core/engine.h"
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <numbers>

using namespace steady;

namespace {
Point offset(int index, int steps, double radius) {
    const double angle = 2 * std::numbers::pi * index / steps;
    return {radius * std::cos(angle), radius * std::sin(angle)};
}

void exercise(const Settings &settings, double hold, int rate, int direction, double distance,
              bool rebased) {
    auto check = [&](bool passed, const char *stage) {
        if (passed)
            return;
        std::cerr << "Failed " << stage << " with strength=" << settings.strength
                  << " radius=" << settings.lockRadius << " algorithm=" << settings.algorithm
                  << " precision=" << settings.precision << " hold=" << hold << " rate=" << rate
                  << " direction=" << direction << " distance=" << distance
                  << " rebased=" << rebased << '\n';
        std::exit(1);
    };

    Pointer pointer;
    const Point start{-1920, 420};
    const Point raw = start + offset(direction, 10, distance);
    const double t = 1. / rate + .001;
    pointer.step(Kind::move, start, 0, settings);
    pointer.step(Kind::move, raw, 1. / rate, settings);
    const auto press = pointer.step(Kind::down, raw, t, settings);
    check(press.kind == Kind::down, "press");

    // The OS may report subsequent movement around either the original
    // coordinates or the position delivered to the destination application.
    const Point origin = rebased ? press.point : raw;
    for (int i = 1; i <= 8; ++i) {
        const auto slip = origin + offset(i, 8, .95 * settings.lockRadius);
        const auto event = pointer.step(Kind::drag, slip, t + i * .004, settings);
        check(event.kind == Kind::discard && !pointer.dragging(), "small slip");
    }
    const auto release = pointer.step(Kind::up, origin, t + hold, settings);
    check(release.kind == Kind::up && (release.point - press.point).length() == 0 &&
              !pointer.dragging(),
          "stationary release");

    // Use the same instance for an intentional drag to catch a stuck lock.
    const double next = t + hold + .25;
    const Point destination = raw + Point{50, 50};
    check(pointer.step(Kind::down, raw, next, settings).kind == Kind::down, "second press");
    check(pointer.step(Kind::drag, destination, next + .01, settings).kind == Kind::drag &&
              pointer.dragging(),
          "deliberate drag");
    check(pointer.step(Kind::up, destination, next + .02, settings).kind == Kind::up &&
              !pointer.dragging(),
          "drag release");
}

int sweep(const Settings &settings, double hold, int rate) {
    int count = 0;
    for (int direction = 0; direction < 10; ++direction)
        for (int distance : {0, 1, 3, 6, 8, 12, 20, 28, 38, 50, 150, 219})
            for (bool rebased : {false, true}) {
                exercise(settings, hold, rate, direction, distance, rebased);
                ++count;
            }
    return count;
}
} // namespace

int main() {
    int count = 0;
    for (auto device : {Device::Mouse, Device::Trackpad}) {
        auto settings = deviceDefaults(device);
        settings.protect = true;
        for (int algorithm : {0, 1, 2}) {
            settings.algorithm = algorithm;
            for (bool precision : {false, true}) {
                settings.precision = precision;
                // Include both sides of the 120 ms motion-alignment timeout.
                for (double hold : {.04, .119, .121, .75})
                    for (int rate : {60, 90, 125, 250, 1000})
                        count += sweep(settings, hold, rate);
            }
        }
    }
    std::cout << count << " simulated protected clicks and " << count
              << " deliberate drags passed\n";
}
