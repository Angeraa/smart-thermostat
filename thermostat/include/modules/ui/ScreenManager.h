#pragma once

#include "modules/ui/screens/Screen.h"
#include "modules/ui/UIEvent.h"

constexpr uint8_t MAX_SCREEN_STACK_DEPTH = 8;

class ScreenManager {
public:
    void init();
    void set(ScreenId id, const AppState& appState);
    void back(const AppState& appState);
    void update(const AppState& appState);

protected:
    friend class UIThread;
    void openSetpointDialog(const UIEvent& e, const AppState& appState);
    void setpointSelected(int temperature, const AppState& appState);
    void openItemSelectorDialog(const UIEvent& e, const AppState& appState);
    void itemSelectorSelected(int value, const AppState& appState);

    UIEventCallback eventCallback = nullptr;
    void* eventContext = nullptr;

private:
    lv_obj_t* root = nullptr;
    uint8_t stackPointer = 0;
    ScreenId screenStack[MAX_SCREEN_STACK_DEPTH] = {ScreenId::Home};

    // Global Topbar for certain screens
    lv_obj_t* topbar = nullptr;
};