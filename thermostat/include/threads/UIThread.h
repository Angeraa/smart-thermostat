#pragma once

#include "boost/lockfree/spsc_queue.hpp"
#include "modules/ui/UIEvent.h"
#include "modules/ui/ScreenManager.h"
#include "modules/ConfigModule.h"
#include "utils/IntentQueue.h"
#include <atomic>
#include <chrono>
#include <future>
#include <thread>
#include "lvgl/lvgl.h"

class UIThread {
public:

    UIThread(ConfigModule& config, ScreenManager& screenManager, IntentQueue* intentQueue);
    ~UIThread();

    void postEvent(const UIEvent& e);
    std::future<void> ready() { return startup.get_future(); }
    void run();
    void stop();

private:
    void initLvgl();
    void cleanupLvgl();

    boost::lockfree::spsc_queue<UIEvent, boost::lockfree::capacity<16>> queue;

    ConfigModule& config;
    ScreenManager& screenManager;
    IntentQueue* intentQueue;

    lv_display_t* display = nullptr;
    lv_indev_t* inputDevice = nullptr;
    bool lvglInitialized = false;

    uint64_t lastUiStateVersion = 0;
    bool uiStateInitialized = false;

    std::promise<void> startup;
    std::atomic<bool> _running{true};
};