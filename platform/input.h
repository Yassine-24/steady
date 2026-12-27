#pragma once
#include "core/engine.h"
#include <functional>
#include <memory>
#include <string>

struct Input {
    struct Metrics {
        int state=0; // 0 off, 1 on, 2 armed, 3 held, 4 interrupted
        unsigned long long events=0, worstNs=0, breaches=0;
    };
    static bool allowed();
    static void request();
    static bool reducedMotion();
    static void appearance(void *window);
    virtual bool start(steady::Settings)=0;
    virtual void configure(steady::Settings)=0;
    virtual void stop()=0;
    virtual void arm()=0;
    virtual Metrics metrics()=0;
    virtual bool shortcuts(char pause,char drag,std::function<void(bool)> handler)=0;
    virtual ~Input()=default;
    static std::unique_ptr<Input> create();
};
