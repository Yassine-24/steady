#import <AppKit/AppKit.h>
#import <Carbon/Carbon.h>
#include "input.h"
#include "mac_events.h"
#include <thread>
#include <atomic>
#include <future>
#include <mutex>
#include <chrono>

using namespace steady;
using Clock = std::chrono::steady_clock;
Input::Access Input::access() {
    if (!AXIsProcessTrusted())
        return Access::needsAccessibility;
    return CGPreflightPostEventAccess() ? Access::ready : Access::needsPosting;
}
void Input::revealApplication() {
    [[NSWorkspace sharedWorkspace]
        activateFileViewerSelectingURLs:@[ [NSBundle mainBundle].bundleURL ]];
}
void Input::request() {
    if (!AXIsProcessTrusted()) {
        NSDictionary *options = @{(__bridge NSString *)kAXTrustedCheckOptionPrompt : @YES};
        AXIsProcessTrustedWithOptions((__bridge CFDictionaryRef)options);
    } else if (!CGPreflightPostEventAccess()) {
        CGRequestPostEventAccess();
    }
    auto url = [NSURL
        URLWithString:
            @"x-apple.systempreferences:com.apple.preference.security?Privacy_Accessibility"];
    [[NSWorkspace sharedWorkspace] openURL:url];
}
bool Input::reducedMotion() {
    return [[NSWorkspace sharedWorkspace] accessibilityDisplayShouldReduceMotion];
}
void Input::appearance(void *handle) {
    NSWindow *w = [(__bridge NSView *)handle window];
    w.titlebarAppearsTransparent = YES;
    w.titleVisibility = NSWindowTitleHidden;
    w.styleMask |= NSWindowStyleMaskFullSizeContentView;
    w.titlebarSeparatorStyle = NSTitlebarSeparatorStyleNone;
}
namespace {
class Mac final : public Input {
    std::thread thread;
    std::mutex lock;
    Settings config, active;
    Pointer pointer;
    Session policy;
    Recovery recovery;
    std::atomic_bool running = false, toggle = false;
    std::atomic_int state = 0;
    Timing times;
    EventHotKeyRef keys[2]{};
    EventHandlerRef handler = nullptr;
    std::function<void(bool)> shortcut;
    CFMachPortRef tap = nullptr;
    static OSStatus pressed(EventHandlerCallRef, EventRef e, void *ctx) {
        EventHotKeyID key{};
        if (GetEventParameter(e, kEventParamDirectObject, typeEventHotKeyID, nullptr, sizeof key,
                              nullptr, &key) != noErr ||
            key.signature != 0x53544459)
            return eventNotHandledErr;
        static_cast<Mac *>(ctx)->shortcut(key.id == 2);
        return noErr;
    }
    void unregister() {
        for (auto &key : keys)
            if (key) {
                UnregisterEventHotKey(key);
                key = nullptr;
            }
    }
    void cancel() {
        steady::mac::cancelDrag(pointer, pointer.held && CGPreflightPostEventAccess(),
                                [](CGEventRef event) { CGEventPost(kCGSessionEventTap, event); });
    }
    static CGEventRef intercept(CGEventTapProxy, CGEventType type, CGEventRef event, void *data) {
        return static_cast<Mac *>(data)->handle(type, event);
    }
    CGEventRef handle(CGEventType type, CGEventRef event) {
        auto begin = Clock::now();
        // A tap can deliver events between the worker loop's 20 ms polls.
        // After expiry even the timeout recovery path must remain inactive.
        if (!running || policy.expired(begin))
            return event;
        if (type == kCGEventTapDisabledByTimeout || type == kCGEventTapDisabledByUserInput) {
            bool drag = pointer.dragging();
            cancel();
            if (recovery.attempt(type == kCGEventTapDisabledByTimeout, drag, running, allowed())) {
                CGEventTapEnable(tap, true);
                if (CGEventTapIsEnabled(tap)) {
                    state = 1;
                    return event;
                }
            }
            running = false;
            state = 4;
            return event;
        }
        event = steady::mac::filterMouse(pointer, active, type, event);
        state = pointer.held ? 3 : pointer.armed ? 2 : 1;
        auto ns =
            std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now() - begin).count();
        times.record(ns);
        return event;
    }

  public:
    ~Mac() {
        stop();
        unregister();
        if (handler)
            RemoveEventHandler(handler);
    }
    bool shortcuts(char pause, char drag, std::function<void(bool)> callback) override {
        unregister();
        shortcut = std::move(callback);
        if (!handler) {
            EventTypeSpec t{kEventClassKeyboard, kEventHotKeyPressed};
            if (InstallApplicationEventHandler(pressed, 1, &t, this, &handler) != noErr)
                return false;
        }
        const UInt32 letters[] = {0,  11, 8,  2,  14, 3, 5,  4,  34, 38, 40, 37, 46,
                                  45, 31, 35, 12, 15, 1, 17, 32, 9,  13, 7,  16, 6};
        for (unsigned i = 0; i < 2; ++i) {
            int k = (i ? drag : pause) - 'A';
            if (k < 0 || k >= 26 ||
                RegisterEventHotKey(letters[k], controlKey | optionKey, {0x53544459, i + 1},
                                    GetApplicationEventTarget(), 0, &keys[i]) != noErr) {
                unregister();
                return false;
            }
        }
        return true;
    }
    bool start(Settings settings, bool trial) override {
        stop();
        if (!allowed())
            return false;
        running = true;
        toggle = false;
        recovery = {};
        policy = Session(trial);
        config = settings;
        active = policy.apply(config);
        times.clear();
        std::promise<bool> ready;
        auto result = ready.get_future();
        thread = std::thread([this, signal = std::move(ready)]() mutable {
            @autoreleasepool {
                auto mask = steady::mac::mouseMask;
                tap = CGEventTapCreate(kCGSessionEventTap, kCGHeadInsertEventTap,
                                       kCGEventTapOptionDefault, mask, intercept, this);
                if (!tap) {
                    running = false;
                    signal.set_value(false);
                    return;
                }
                auto loop = CFRunLoopGetCurrent();
                auto source = CFMachPortCreateRunLoopSource(nullptr, tap, 0);
                if (source) {
                    CFRunLoopAddSource(loop, source, kCFRunLoopDefaultMode);
                    CGEventTapEnable(tap, true);
                }
                // Only advertise an active session once the tap can run.
                if (!source || !CGEventTapIsEnabled(tap))
                    running = false;
                state = running ? 1 : 0;
                signal.set_value(running);
                while (running) {
                    if (policy.expired()) {
                        running = false;
                        state = 5;
                        break;
                    }
                    @autoreleasepool {
                        if (toggle.exchange(false) && policy.canArm()) {
                            if (pointer.held)
                                cancel();
                            else
                                pointer.armed = !pointer.armed;
                            state = pointer.armed ? 2 : 1;
                        }
                        {
                            std::lock_guard guard(lock);
                            active = policy.apply(config);
                        }
                        CFRunLoopRunInMode(kCFRunLoopDefaultMode, .02, false);
                    }
                }
                CGEventTapEnable(tap, false);
                cancel();
                if (source) {
                    CFRunLoopRemoveSource(loop, source, kCFRunLoopDefaultMode);
                    CFRelease(source);
                }
                CFMachPortInvalidate(tap);
                CFRelease(tap);
                tap = nullptr;
            }
        });
        return result.get();
    }
    void configure(Settings s) override {
        std::lock_guard guard(lock);
        config = s;
    }
    void stop() override {
        running = false;
        if (thread.joinable())
            thread.join();
        state = 0;
    }
    void arm() override {
        if (running)
            toggle = true;
    }
    Metrics metrics() override { return times.snapshot(state); }
};
} // namespace
std::unique_ptr<Input> Input::create() { return std::make_unique<Mac>(); }
