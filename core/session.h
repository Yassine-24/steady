#pragma once

#include "engine.h"
#include <chrono>

namespace steady {

// The trial policy lives on the input thread. Its deadline and limits survive
// profile edits, a busy UI thread and an event tap recovery.
class Session {
    using Clock = std::chrono::steady_clock;
    bool limited;
    Clock::time_point deadline;

public:
    static constexpr int trialSeconds = 30;

    explicit Session(bool trial = false, Clock::time_point now = Clock::now())
        : limited(trial), deadline(now + std::chrono::seconds(trialSeconds)) {}

    bool expired(Clock::time_point now = Clock::now()) const {
        return limited && now >= deadline;
    }

    bool canArm() const { return !limited; }

    Settings apply(Settings settings) const {
        if (limited) {
            settings.protect = false;
            settings.repeats = false;
        }
        return settings;
    }
};

} // namespace steady
