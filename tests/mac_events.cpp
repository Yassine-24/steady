// In-memory Core Graphics events only. There is no event tap, global input
// registration or CGEventPost in this test executable.
#include "platform/mac_events.h"
#include "core/session.h"
#include "core/timing.h"
#include <iostream>
#include <cstdlib>
#include <vector>

using namespace steady;
#define CHECK(x)                                                                                   \
    do {                                                                                           \
        if (!(x)) {                                                                                \
            std::cerr << "Failed " << #x << " at " << __LINE__ << "\n";                            \
            std::exit(1);                                                                          \
        }                                                                                          \
    } while (false)

struct Mouse {
    Pointer pointer;
    Settings settings;
    CGEventTimestamp time = 1000000000;
    CGEventType returned{};
    CGPoint point{};
    bool send(CGEventType type, double x, double y = 20, bool tagged = false, bool tablet = false) {
        CGEventRef event = CGEventCreateMouseEvent(nullptr, type, {x, y}, kCGMouseButtonLeft);
        CHECK(event);
        CGEventSetTimestamp(event, time);
        time += 8000000;
        if (tagged)
            CGEventSetIntegerValueField(event, kCGEventSourceUserData, mac::marker);
        if (tablet)
            CGEventSetIntegerValueField(event, kCGMouseEventSubtype,
                                        kCGEventMouseSubtypeTabletPoint);
        auto output = mac::filterMouse(pointer, settings, type, event);
        if (output) {
            CHECK(output == event);
            returned = CGEventGetType(output);
            point = CGEventGetLocation(output);
            if (returned == kCGEventLeftMouseDragged || returned == kCGEventLeftMouseUp)
                CHECK(CGEventGetIntegerValueField(output, kCGMouseEventButtonNumber) ==
                      kCGMouseButtonLeft);
        }
        bool delivered = output != nullptr;
        CFRelease(event);
        return delivered;
    }
};

int main() {
    Mouse m;
    CHECK(m.send(kCGEventMouseMoved, 10));
    CHECK(m.send(kCGEventMouseMoved, 23));
    auto hover = m.point.x;
    CHECK(hover > 10 && hover < 23);
    CHECK(m.send(kCGEventLeftMouseDown, 23) && m.point.x == hover);
    CHECK(!m.send(kCGEventLeftMouseDragged, hover + 2));
    CHECK(m.send(kCGEventLeftMouseUp, hover + 1) && m.point.x == hover);
    m.settings.repeats = true;
    CHECK(!m.send(kCGEventLeftMouseDown, hover));
    CHECK(!m.send(kCGEventLeftMouseUp, hover));
    m.time += 160000000;
    CHECK(m.send(kCGEventLeftMouseDown, hover));
    CHECK(m.send(kCGEventLeftMouseDragged, hover + 12));
    CHECK(m.send(kCGEventLeftMouseUp, hover + 12));

    // A filtered hover can lag more than the lock radius behind a fast move.
    // The physical drag and release still report the original location.
    m.pointer.clear();
    const auto original = m.settings;
    m.settings.algorithm = 1;
    m.settings.strength = .5;
    CHECK(m.send(kCGEventMouseMoved, 0));
    CHECK(m.send(kCGEventMouseMoved, 50));
    auto aligned = m.point.x;
    CHECK(50 - aligned > m.settings.lockRadius && 50 - aligned < 40);
    CHECK(m.send(kCGEventLeftMouseDown, 50) && m.point.x == aligned);
    CHECK(!m.send(kCGEventLeftMouseDragged, 51));
    m.time += 300000000;
    CHECK(m.send(kCGEventLeftMouseUp, 50) && m.point.x == aligned);
    m.settings = original;

    // A user who enables assistance while holding a button can release it,
    // then click immediately without the new press being treated as a repeat.
    m.pointer.clear();
    CHECK(m.send(kCGEventLeftMouseUp, 35));
    CHECK(m.send(kCGEventLeftMouseDown, 35));
    CHECK(m.send(kCGEventLeftMouseUp, 35));
    CHECK(!m.send(kCGEventLeftMouseDown, 35));
    CHECK(!m.send(kCGEventLeftMouseUp, 35));

    // A timeout, a scroll or another device must not mutate a pending pickup.
    m.pointer.clear();
    m.pointer.armed = true;
    CHECK(m.send(kCGEventLeftMouseDown, 20, 20, true));
    CHECK(m.send(kCGEventLeftMouseDown, 20, 20, false, true));
    auto scroll = CGEventCreateScrollWheelEvent(nullptr, kCGScrollEventUnitLine, 1, 1);
    CHECK(scroll && mac::filterMouse(m.pointer, m.settings, kCGEventScrollWheel, scroll) == scroll);
    CHECK(mac::filterMouse(m.pointer, m.settings, kCGEventTapDisabledByUserInput, scroll) ==
          scroll);
    CFRelease(scroll);
    CHECK(m.pointer.armed && !m.pointer.held);
    CHECK(m.send(kCGEventLeftMouseDown, 20));
    CHECK(!m.send(kCGEventLeftMouseUp, 20));
    CHECK(m.send(kCGEventMouseMoved, -40) && m.returned == kCGEventLeftMouseDragged);
    CHECK(m.send(kCGEventLeftMouseDown, -40) && m.returned == kCGEventLeftMouseUp);
    CHECK(!m.send(kCGEventLeftMouseUp, -40));
    CHECK(m.send(kCGEventLeftMouseDown, -40) && m.returned == kCGEventLeftMouseDown);
    CHECK(m.send(kCGEventLeftMouseUp, -40));

    for (bool allowed : {false, true}) {
        m.pointer.clear();
        m.pointer.armed = true;
        CHECK(m.send(kCGEventLeftMouseDown, 40));
        CHECK(!m.send(kCGEventLeftMouseUp, 40));
        CHECK(m.send(kCGEventMouseMoved, 80, 45));
        const steady::Point last = m.pointer.position();
        std::vector<CGEventType> sent;
        auto capture = [&](CGEventRef e) {
            CHECK(CGEventGetIntegerValueField(e, kCGEventSourceUserData) == mac::marker);
            const auto type = CGEventGetType(e);
            sent.push_back(type);
            if (type == kCGEventLeftMouseUp) {
                CHECK(CGEventGetLocation(e).x == last.x && CGEventGetLocation(e).y == last.y);
                CHECK(mac::filterMouse(m.pointer, m.settings, type, e) == e);
            } else {
                CHECK(CGEventGetIntegerValueField(e, kCGKeyboardEventKeycode) == kVK_Escape);
                CHECK(CGEventGetFlags(e) == 0);
            }
        };
        mac::cancelDrag(m.pointer, allowed, capture);
        CHECK(!m.pointer.dragging() && !m.pointer.armed);
        mac::cancelDrag(m.pointer, true, capture);
        if (allowed) {
            CHECK(sent.size() == 3);
            CHECK(sent[0] == kCGEventKeyDown && sent[1] == kCGEventKeyUp &&
                  sent[2] == kCGEventLeftMouseUp);
        } else
            CHECK(sent.empty());
        CHECK(m.send(kCGEventMouseMoved, -900) && m.point.x == -900);
    }

    // A system trial may correct motion, never suppress a physical button pair.
    m.pointer.clear();
    m.settings = Session(true).apply(m.settings);
    for (int n = 0; n < 2; ++n) {
        CHECK(m.send(kCGEventLeftMouseDown, 10));
        CHECK(m.send(kCGEventLeftMouseDragged, 11));
        CHECK(m.send(kCGEventLeftMouseUp, 11));
    }
    // Measure the isolated native event path, excluding event creation and
    // excluding delivery to another app. This cannot establish visible delay.
    using Clock = std::chrono::steady_clock;
    Timing timing;
    auto event = CGEventCreateMouseEvent(nullptr, kCGEventMouseMoved, {0, 0}, kCGMouseButtonLeft);
    CHECK(event);
    for (int i = 0; i < 50000; i++) {
        CGEventSetTimestamp(event, m.time += 1000000);
        CGEventSetLocation(event, {200.0 + 150 * std::sin(i * .003), 20 + 5 * std::sin(i * .038)});
        auto start = Clock::now();
        auto out = mac::filterMouse(m.pointer, m.settings, kCGEventMouseMoved, event);
        timing.record(
            std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now() - start).count());
        CHECK(out == event && std::isfinite(CGEventGetLocation(out).x));
    }
    CFRelease(event);
    auto stats = timing.snapshot(0);
    std::cout << "In-memory native events: " << stats.events << " median bucket " << stats.medianUs
              << " us p95 bucket " << stats.p95Us << " us peak " << stats.worstNs
              << " ns over limit " << stats.breaches << "\n";
}
