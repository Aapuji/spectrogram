#include <spectrogram/platform.hpp>

#import <Cocoa/Cocoa.h>

#include <functional>
#include <memory>

namespace {
    struct Callbacks {
        std::function<void()> on_resize;
        std::function<void()> on_tick;
    };

    NSMutableArray* g_observers = nil;
    NSTimer* g_timer = nil;

    void stop_timer() {
        [g_timer invalidate];
        g_timer = nil;
    }
}

void platform::maximize_window(sf::WindowHandle handle) {
    NSWindow* window = (__bridge NSWindow*) handle;
    if (![window isZoome]) [window zoom:nil];
}

void platform::install_live_resize_hook(sf::WindowHandle handle, std::function<void()> on_resize, std::function<void()> on_tick) {
    if (g_observers)
        return; // already installed

    NSWindow* window = (__bridge NSWindow*) handle;
    auto cb = std::make_shared<Callbacks>(Callbacks{std::move(on_resize), std::move(on_tick)});

    NSNotificationCenter* center = [NSNotificationCenter defaultCenter];
    g_observers = [NSMutableArray array];

    [g_observers addObject:
        [center addObserverForName:NSWindowDidResizeNotification
                            object:window
                             queue:nil
                        usingBlock:^(NSNotification*) { cb->on_resize(); }]];

    [g_observers addObject:
        [center addObserverForName:NSWindowWillStartLiveResizeNotification
                            object:window
                             queue:nil
                        usingBlock:^(NSNotification*) {
            stop_timer();
            g_timer = [NSTimer timerWithTimeInterval:1.0 / 60.0
                                             repeats:YES
                                               block:^(NSTimer*) { cb->on_tick(); }];
            [[NSRunLoop currentRunLoop] addTimer:g_timer forMode:NSRunLoopCommonModes];
        }]];

    [g_observers addObject:
        [center addObserverForName:NSWindowDidEndLiveResizeNotification
                            object:window
                             queue:nil
                        usingBlock:^(NSNotification*) { stop_timer(); }]];
}

void platform::remove_live_resize_hook(sf::WindowHandle) {
    stop_timer();
    for (id observer in g_observers)
        [[NSNotificationCenter defaultCenter] removeObserver:observer];
    g_observers = nil;
}
