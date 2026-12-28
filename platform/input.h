#pragma once
#include "core/session.h"
#include "core/timing.h"
#include <functional>
#include <memory>
#include <string>

struct Input {
    // 0 off, 1 on, 2 armed, 3 held, 4 interrupted, 5 trial expired
    using Metrics = steady::Timing::Snapshot;
    enum class Access { needsAccessibility, needsPosting, ready };
    static Access access();
    static bool allowed() { return access() == Access::ready; }
    static void revealApplication();
    static void request();
    static bool reducedMotion();
    static void appearance(void *window);
    virtual bool start(steady::Settings, bool trial) = 0;
    virtual void configure(steady::Settings) = 0;
    virtual void stop() = 0;
    virtual void arm() = 0;
    virtual Metrics metrics() = 0;
    virtual bool shortcuts(char pause, char drag, std::function<void(bool)> handler) = 0;
    virtual ~Input() = default;
    static std::unique_ptr<Input> create();
};
