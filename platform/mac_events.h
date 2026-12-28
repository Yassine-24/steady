#pragma once

#include "core/engine.h"
#include <ApplicationServices/ApplicationServices.h>
#include <Carbon/Carbon.h>

namespace steady::mac {
inline constexpr int64_t marker = 0x535445414459;
inline constexpr CGEventMask mouseMask =
    CGEventMaskBit(kCGEventMouseMoved) | CGEventMaskBit(kCGEventLeftMouseDown) |
    CGEventMaskBit(kCGEventLeftMouseUp) | CGEventMaskBit(kCGEventLeftMouseDragged);

// This function edits only the caller's event. The tap owns the input and
// interprets a null return as "discard". It never posts a replacement.
inline CGEventRef filterMouse(Pointer &pointer, const Settings &settings, CGEventType type,
                              CGEventRef event) {
    if (!event || type >= 64 || !(mouseMask & CGEventMaskBit(type)) ||
        CGEventGetIntegerValueField(event, kCGEventSourceUserData) == marker ||
        CGEventGetIntegerValueField(event, kCGMouseEventSubtype) != kCGEventMouseSubtypeDefault)
        return event;

    Kind kind = type == kCGEventLeftMouseDown      ? Kind::down
                : type == kCGEventLeftMouseUp      ? Kind::up
                : type == kCGEventLeftMouseDragged ? Kind::drag
                                                   : Kind::move;
    auto pos = CGEventGetLocation(event);
    auto action = pointer.step(kind, {pos.x, pos.y}, CGEventGetTimestamp(event) * 1e-9, settings);
    if (action.kind == Kind::discard)
        return nullptr;
    if (action.kind != kind) {
        CGEventSetType(event,
                       action.kind == Kind::drag ? kCGEventLeftMouseDragged : kCGEventLeftMouseUp);
        CGEventSetIntegerValueField(event, kCGMouseEventButtonNumber, kCGMouseButtonLeft);
    }
    CGEventSetLocation(event, {action.point.x, action.point.y});
    return event;
}

template <class Send> void cancelDrag(Pointer &pointer, bool canPost, Send send) {
    if (pointer.held && canPost) {
        auto deliver = [&](CGEventRef event) {
            if (!event)
                return;
            // The user may still be holding Control and Option from the pause
            // shortcut. Send plain Escape before balancing the left press.
            CGEventSetFlags(event, 0);
            CGEventSetIntegerValueField(event, kCGEventSourceUserData, marker);
            send(event);
            CFRelease(event);
        };
        deliver(CGEventCreateKeyboardEvent(nullptr, kVK_Escape, true));
        deliver(CGEventCreateKeyboardEvent(nullptr, kVK_Escape, false));
        auto p = pointer.position();
        deliver(
            CGEventCreateMouseEvent(nullptr, kCGEventLeftMouseUp, {p.x, p.y}, kCGMouseButtonLeft));
    }
    pointer.clear();
}
} // namespace steady::mac
