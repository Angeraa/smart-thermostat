#include "modules/ui/ScreenManager.h"
#include "modules/ui/screenRegistry.h"
#include "modules/ui/screens/ItemSelectorScreen.h"
#include "modules/ui/screens/SetpointScreen.h"
#include "utils/logging.h"
#include "utils/uiPrefabs.h"
#include "modules/ui/ui_events.h"
#include <algorithm>

lv_obj_t* createTopbar(lv_obj_t* parent) {
    lv_obj_t* topbar = lv_obj_create(parent);
    lv_obj_set_size(topbar, LV_PCT(100), MENU_TOPBAR_HEIGHT);
    lv_obj_set_pos(topbar, 0, 0);
    lv_obj_move_foreground(topbar);
    lv_obj_set_style_layout(topbar, LV_LAYOUT_FLEX, 0);
    lv_obj_set_style_flex_flow(topbar, LV_FLEX_FLOW_ROW, 0);
    lv_obj_set_style_flex_main_place(topbar, LV_FLEX_ALIGN_SPACE_BETWEEN, 0);
    lv_obj_set_style_flex_cross_place(topbar, LV_FLEX_ALIGN_CENTER, 0);
    lv_obj_set_style_flex_track_place(topbar, LV_FLEX_ALIGN_CENTER, 0);
    lv_obj_set_style_pad_all(topbar, 15, 0);
    lv_obj_set_style_bg_opa(topbar, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(topbar, 0, 0);
    lv_obj_set_style_radius(topbar, 0, 0);
    lv_obj_remove_flag(topbar, LV_OBJ_FLAG_SCROLLABLE);

    // Menu Buttons
    lv_obj_t* backButton = createButton(topbar, LV_SYMBOL_LEFT, 75, 75, &lv_font_montserrat_32, [](lv_event_t* e) {
        postUIEvent({UIEventId::Back});
    }, nullptr);

    lv_obj_t* settingsButton = createButton(topbar, LV_SYMBOL_SETTINGS, 75, 75, &lv_font_montserrat_32, [](lv_event_t* e) {
        postUIEvent({UIEventId::SwitchScreen, static_cast<int>(ScreenId::Settings)});
    }, nullptr);

    return topbar;
}

void updateTopbar(lv_obj_t* topbar, ScreenId id) {
    auto needs_topbar = std::find_if(screens_that_need_global_topbar.begin(), screens_that_need_global_topbar.end(), [id](ScreenId screenId) {
        return screenId == id;
    });
    if (needs_topbar != screens_that_need_global_topbar.end()) {
        lv_obj_remove_flag(topbar, LV_OBJ_FLAG_HIDDEN);
        lv_obj_move_foreground(topbar);
    } else {
        lv_obj_add_flag(topbar, LV_OBJ_FLAG_HIDDEN);
    }
};

void ScreenManager::init() {

    root = lv_obj_create(NULL);
    lv_obj_set_size(root, SCREEN_WIDTH, SCREEN_HEIGHT);
    lv_obj_set_style_bg_color(root, lv_color_hex(COLOR_BACKGROUND), 0);
    lv_obj_set_style_border_width(root, 0, 0);
    lv_obj_set_style_radius(root, 0, 0);
    lv_obj_set_style_pad_all(root, 0, 0);
    lv_obj_remove_flag(root, LV_OBJ_FLAG_SCROLLABLE);

    logDebug("Creating screens...", "UI");
    for (auto i = 0; i < screenCount; i++) {
        lv_obj_t* screenRoot = lv_obj_create(root);
        lv_obj_set_pos(screenRoot, 0, 0);
        lv_obj_set_size(screenRoot, LV_PCT(100), LV_PCT(100));
        lv_obj_set_style_border_width(screenRoot, 0, 0);
        lv_obj_set_style_radius(screenRoot, 0, 0);
        lv_obj_set_style_pad_all(screenRoot, 0, 0);
        lv_obj_set_style_bg_opa(screenRoot, LV_OPA_TRANSP, 0);
        lv_obj_remove_flag(screenRoot, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
        screenTable[i]->create(screenRoot);
        screenTable[i]->hide();
    }

    // Topbar
    topbar = createTopbar(root);
    lv_obj_add_flag(topbar, LV_OBJ_FLAG_HIDDEN);

    screenTable[toIndex(screenStack[stackPointer])]->show();
    lv_screen_load(root);
    logInfo("ScreenManager initialized", "UI");
}

void ScreenManager::set(ScreenId id, const AppState& appState) {
    if (toIndex(id) >= screenCount) return;
    if (id == screenStack[stackPointer]) {
        screenTable[toIndex(id)]->update(appState);
        return;
    }

    updateTopbar(topbar, id);

    for (int i = stackPointer; i >= 0; i--) {
        if (screenStack[i] == id) {
            screenTable[toIndex(screenStack[i])]->update(appState);
            screenTable[toIndex(screenStack[stackPointer])]->hide();
            stackPointer = i;
            screenTable[toIndex(screenStack[stackPointer])]->show();
            return;
        }
    }
    screenTable[toIndex(id)]->update(appState);
    screenTable[toIndex(screenStack[stackPointer])]->hide();
    if (stackPointer < MAX_SCREEN_STACK_DEPTH - 1) {
        stackPointer++;
    }
    screenStack[stackPointer] = id;
    screenTable[toIndex(screenStack[stackPointer])]->show();
}

void ScreenManager::back(const AppState& appState) {
    if (stackPointer == 0) return;
    screenTable[toIndex(screenStack[stackPointer])]->hide();
    stackPointer--;
    updateTopbar(topbar, screenStack[stackPointer]);
    screenTable[toIndex(screenStack[stackPointer])]->update(appState);
    screenTable[toIndex(screenStack[stackPointer])]->show();
}

void ScreenManager::update(const AppState& appState) {
    screenTable[toIndex(screenStack[stackPointer])]->update(appState);
}

void ScreenManager::openSetpointDialog(const UIEvent& e, const AppState& appState) {
    if (e.id != UIEventId::OpenSetpointDialog) return;
    if (!e.callback) {
        logError("No callback provided for OpenSetpointDialog event", "UI");
        return;
    }
    if (!e.context) {
        logError("No context provided for OpenSetpointDialog event", "UI");
        return;
    }
    if (eventCallback && eventContext) {
        logWarning("Existing dialogue window already open, disregarding", "UI");
        return;
    }
    eventCallback = e.callback;
    eventContext = e.context;
    int minSetpoint = e.minSetpoint;
    int maxSetpoint = e.maxSetpoint;
    switch (e.setpointRangeSource) {
        case SetpointRangeSource::AppStateCool:
            minSetpoint = std::max(
                appState.minCoolSetpoint,
                appState.minHeatSetpoint + appState.tempSetpointDelta);
            maxSetpoint = appState.maxCoolSetpoint;
            break;
        case SetpointRangeSource::AppStateHeat:
            minSetpoint = appState.minHeatSetpoint;
            maxSetpoint = std::min(
                appState.maxHeatSetpoint,
                appState.maxCoolSetpoint - appState.tempSetpointDelta);
            break;
        case SetpointRangeSource::Global:
            minSetpoint = 40;
            maxSetpoint = 320;
            break;
        case SetpointRangeSource::Custom:
            break;
    }
    static_cast<SetpointScreen*>(screenTable[toIndex(ScreenId::Setpoint)])
        ->configure(e.value, minSetpoint, maxSetpoint);
    set(ScreenId::Setpoint, appState);
}

void ScreenManager::setpointSelected(int temperature, const AppState& appState) {
    auto callback = eventCallback;
    auto context = eventContext;

    eventCallback = nullptr;
    eventContext = nullptr;
    if (callback && context) {
        callback(context, temperature);
    }
    back(appState);
}

void ScreenManager::openItemSelectorDialog(const UIEvent& e, const AppState& appState) {
    if (e.id != UIEventId::OpenItemSelectorDialog) return;
    if (!e.callback) {
        logError("No callback provided for OpenItemSelectorDialog event", "UI");
        return;
    }
    if (!e.context) {
        logError("No context provided for OpenItemSelectorDialog event", "UI");
        return;
    }
    if (!e.options || e.optionCount == 0) {
        logError("No options provided for OpenItemSelectorDialog event", "UI");
        return;
    }
    if (eventCallback && eventContext) {
        logWarning("Existing dialogue window already open, disregarding", "UI");
        return;
    }
    eventCallback = e.callback;
    eventContext = e.context;
    static_cast<ItemSelectorScreen*>(screenTable[toIndex(ScreenId::ItemSelector)])
        ->configure(e.title, e.options, e.optionCount, e.value);
    set(ScreenId::ItemSelector, appState);
}

void ScreenManager::itemSelectorSelected(int value, const AppState& appState) {
    auto callback = eventCallback;
    auto context = eventContext;

    eventCallback = nullptr;
    eventContext = nullptr;
    if (callback && context) {
        callback(context, value);
    }
    back(appState);
}
