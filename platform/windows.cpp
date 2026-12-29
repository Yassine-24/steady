#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include "input.h"
#include <QCoreApplication>
#include <QAbstractNativeEventFilter>
#include <QMetaObject>
#include <atomic>
#include <chrono>
#include <future>
#include <mutex>
#include <thread>
using namespace steady;
using Clock = std::chrono::steady_clock;
Input::Access Input::access() { return Access::ready; }
void Input::revealApplication() {}
void Input::request() {}
void Input::appearance(void *) {}
bool Input::reducedMotion() {
    BOOL animations = TRUE;
    SystemParametersInfo(SPI_GETCLIENTAREAANIMATION, 0, &animations, 0);
    return !animations;
}
namespace {
class Windows final : public Input, public QAbstractNativeEventFilter {
    static inline thread_local Windows *owner = nullptr;
    static constexpr UINT pauseKey = 0x5351, dragKey = 0x5352;
    std::function<void(bool)> hotkey;
    std::atomic<int> state{0};
    std::atomic<bool> running{false}, toggle{false};
    Timing times;
    Pointer pointer;
    Session policy;
    Settings config, active;
    std::mutex mutex;
    std::thread thread;
    bool left = false;
    static INPUT mouse(DWORD flags, Point p = {}) {
        INPUT e{};
        e.type = INPUT_MOUSE;
        e.mi.dwFlags = flags;
        if (flags & MOUSEEVENTF_MOVE) {
            int x = GetSystemMetrics(SM_XVIRTUALSCREEN), y = GetSystemMetrics(SM_YVIRTUALSCREEN);
            int w = GetSystemMetrics(SM_CXVIRTUALSCREEN), h = GetSystemMetrics(SM_CYVIRTUALSCREEN);
            e.mi.dwFlags |= MOUSEEVENTF_ABSOLUTE | MOUSEEVENTF_VIRTUALDESK;
            e.mi.dx = LONG(std::clamp(65536 * (p.x - x + .5) / w, 0., 65535.));
            e.mi.dy = LONG(std::clamp(65536 * (p.y - y + .5) / h, 0., 65535.));
        }
        return e;
    }
    void cancel() {
        if (pointer.held) {
            INPUT esc{};
            esc.type = INPUT_KEYBOARD;
            esc.ki.wVk = VK_ESCAPE;
            INPUT events[] = {esc, esc, mouse(MOUSEEVENTF_LEFTUP)};
            events[1].ki.dwFlags = KEYEVENTF_KEYUP;
            SendInput(3, events, sizeof(INPUT));
        }
        pointer.clear();
        left = false;
    }
    static LRESULT CALLBACK callback(int code, WPARAM message, LPARAM param) {
        auto *self = owner;
        if (code == HC_ACTION && self && self->running) {
            auto &event = *reinterpret_cast<const MSLLHOOKSTRUCT *>(param);
            if (!(event.flags & LLMHF_INJECTED) &&
                (message == WM_MOUSEMOVE || message == WM_LBUTTONDOWN || message == WM_LBUTTONUP)) {
                auto before = Clock::now();
                // Do not filter events arriving after the trial deadline while
                // the message pump is still processing a batch.
                if (self->policy.expired(before))
                    return CallNextHookEx(nullptr, code, message, param);
                auto suppress = self->handle(message, event, before);
                auto elapsed =
                    std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now() - before)
                        .count();
                self->times.record(elapsed);
                if (suppress)
                    return 1;
            }
        }
        return CallNextHookEx(nullptr, code, message, param);
    }
    bool handle(WPARAM msg, const MSLLHOOKSTRUCT &e, Clock::time_point now) {
        Point pt{double(e.pt.x), double(e.pt.y)};
        auto kind = msg == WM_LBUTTONDOWN ? Kind::down
                    : msg == WM_LBUTTONUP ? Kind::up
                    : left                ? Kind::drag
                                          : Kind::move;
        if (kind == Kind::down)
            left = true;
        if (kind == Kind::up)
            left = false;
        bool wasHeld = pointer.held;
        auto a = pointer.step(
            kind, pt, std::chrono::duration<double>(now.time_since_epoch()).count(), active);
        state = pointer.held ? 3 : pointer.armed ? 2 : 1;
        if (a.kind == Kind::discard)
            return true;
        bool drop = wasHeld && a.kind == Kind::up;
        if (!drop && (a.point - pt).length() < .5)
            return false;
        DWORD flags = MOUSEEVENTF_MOVE;
        if (a.kind == Kind::down)
            flags |= MOUSEEVENTF_LEFTDOWN;
        if (a.kind == Kind::up)
            flags |= MOUSEEVENTF_LEFTUP;
        auto emitEvent = mouse(flags, a.point);
        if (SendInput(1, &emitEvent, sizeof(INPUT)) == 1)
            return true;
        // If Windows denies injection, pass the original event to the system.
        pointer.held = wasHeld;
        running = false;
        state = 4;
        return false;
    }
    bool nativeEventFilter(const QByteArray &, void *raw, qintptr *) override {
        auto *msg = static_cast<MSG *>(raw);
        if (msg->message != WM_HOTKEY || (msg->wParam != pauseKey && msg->wParam != dragKey))
            return false;
        hotkey(msg->wParam == dragKey);
        return true;
    }
    void unregisterKeys() {
        UnregisterHotKey(nullptr, pauseKey);
        UnregisterHotKey(nullptr, dragKey);
    }

  public:
    Windows() { QCoreApplication::instance()->installNativeEventFilter(this); }
    ~Windows() {
        stop();
        unregisterKeys();
        QCoreApplication::instance()->removeNativeEventFilter(this);
    }
    bool shortcuts(char pause, char drag, std::function<void(bool)> callback) override {
        if (pause < 'A' || pause > 'Z' || drag < 'A' || drag > 'Z' || pause == drag)
            return false;
        unregisterKeys();
        hotkey = std::move(callback);
        constexpr UINT mods = MOD_CONTROL | MOD_ALT | MOD_NOREPEAT;
        if (!RegisterHotKey(nullptr, pauseKey, mods, pause) ||
            !RegisterHotKey(nullptr, dragKey, mods, drag)) {
            unregisterKeys();
            return false;
        }
        return true;
    }
    bool start(Settings s, bool trial) override {
        stop();
        running = true;
        toggle = false;
        policy = Session(trial);
        config = s;
        active = policy.apply(config);
        times.clear();
        std::promise<bool> ready;
        auto result = ready.get_future();
        thread = std::thread([this, signal = std::move(ready)]() mutable {
            owner = this;
            MSG msg{};
            PeekMessage(&msg, nullptr, 0, 0, PM_NOREMOVE);
            auto hook = SetWindowsHookExW(WH_MOUSE_LL, callback, GetModuleHandle(nullptr), 0);
            if (!hook) {
                running = false;
                signal.set_value(false);
                return;
            }
            state = 1;
            signal.set_value(true);
            while (running) {
                if (policy.expired()) {
                    running = false;
                    state = 5;
                    break;
                }
                {
                    std::lock_guard guard(mutex);
                    active = policy.apply(config);
                }
                if (toggle.exchange(false) && policy.canArm()) {
                    if (pointer.held)
                        cancel();
                    else
                        pointer.armed = !pointer.armed;
                    state = pointer.armed ? 2 : 1;
                }
                MsgWaitForMultipleObjects(0, nullptr, FALSE, 20, QS_ALLINPUT);
                while (running && !policy.expired() &&
                       PeekMessage(&msg, nullptr, 0, 0, PM_REMOVE)) {
                    TranslateMessage(&msg);
                    DispatchMessage(&msg);
                }
            }
            UnhookWindowsHookEx(hook);
            cancel();
            owner = nullptr;
        });
        return result.get();
    }
    void arm() override {
        if (running)
            toggle = true;
    }
    void configure(Settings s) override {
        std::lock_guard guard(mutex);
        config = s;
    }
    Metrics metrics() override { return times.snapshot(state); }
    void stop() override {
        running = false;
        if (thread.joinable())
            thread.join();
        state = 0;
    }
};
} // namespace
std::unique_ptr<Input> Input::create() { return std::make_unique<Windows>(); }
