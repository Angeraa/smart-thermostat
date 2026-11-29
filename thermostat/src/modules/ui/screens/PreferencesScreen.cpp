#include "modules/ui/screens/PreferencesScreen.h"
#include "modules/ui/ui_events.h"
#include "utils/formatting.h"
#include "utils/uiPrefabs.h"

static void minCoolSetpointCallback(void*, int value) {
    UIEvent event;
    event.id = UIEventId::AppStateChange;
    event.value = value;
    event.type = MessageType::MinCoolSetpoint;
    postUIEvent(event);
}

static void maxCoolSetpointCallback(void*, int value) {
    UIEvent event;
    event.id = UIEventId::AppStateChange;
    event.value = value;
    event.type = MessageType::MaxCoolSetpoint;
    postUIEvent(event);
}

static void minHeatSetpointCallback(void*, int value) {
    UIEvent event;
    event.id = UIEventId::AppStateChange;
    event.value = value;
    event.type = MessageType::MinHeatSetpoint;
    postUIEvent(event);
}

static void maxHeatSetpointCallback(void*, int value) {
    UIEvent event;
    event.id = UIEventId::AppStateChange;
    event.value = value;
    event.type = MessageType::MaxHeatSetpoint;
    postUIEvent(event);
}

static void onMinCoolSetpointClicked(lv_event_t* e) {
    PreferencesScreen* screen = static_cast<PreferencesScreen*>(lv_event_get_user_data(e));
    postUIEvent({
        UIEventId::OpenSetpointDialog,
        screen->getMinCoolSetpoint(),
        minCoolSetpointCallback,
        screen,
        nullptr,
        nullptr,
        0,
        MessageType::Count,
        SetpointRangeSource::Global
    });
}

static void onMaxCoolSetpointClicked(lv_event_t* e) {
    PreferencesScreen* screen = static_cast<PreferencesScreen*>(lv_event_get_user_data(e));
    postUIEvent({
        UIEventId::OpenSetpointDialog,
        screen->getMaxCoolSetpoint(),
        maxCoolSetpointCallback,
        screen,
        nullptr,
        nullptr,
        0,
        MessageType::Count,
        SetpointRangeSource::Global
    });
}

static void onMinHeatSetpointClicked(lv_event_t* e) {
    PreferencesScreen* screen = static_cast<PreferencesScreen*>(lv_event_get_user_data(e));
    postUIEvent({
        UIEventId::OpenSetpointDialog,
        screen->getMinHeatSetpoint(),
        minHeatSetpointCallback,
        screen,
        nullptr,
        nullptr,
        0,
        MessageType::Count,
        SetpointRangeSource::Global
    });
}

static void onMaxHeatSetpointClicked(lv_event_t* e) {
    PreferencesScreen* screen = static_cast<PreferencesScreen*>(lv_event_get_user_data(e));
    postUIEvent({
        UIEventId::OpenSetpointDialog,
        screen->getMaxHeatSetpoint(),
        maxHeatSetpointCallback,
        screen,
        nullptr,
        nullptr,
        0,
        MessageType::Count,
        SetpointRangeSource::Global
    });
}

void PreferencesScreen::create(lv_obj_t* root) {
    container = root;

    lv_obj_t* content = lv_obj_create(container);
    lv_obj_set_size(content, LV_PCT(100), LV_PCT(100));
    lv_obj_set_style_pad_all(content, 0, 0);
    lv_obj_set_style_pad_top(content, MENU_TOPBAR_HEIGHT, 0);
    lv_obj_set_style_bg_opa(content, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(content, 0, 0);
    lv_obj_set_style_layout(content, LV_LAYOUT_FLEX, 0);
    lv_obj_set_flex_flow(content, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(content, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_bg_opa(content, LV_OPA_TRANSP, 0);
    lv_obj_set_style_pad_row(content, 0, 0);
    lv_obj_set_scrollbar_mode(content, LV_SCROLLBAR_MODE_OFF);

    lv_obj_t* minCoolSetpointOption = createOption(content, "Min Cool Setpoint", "16.0°C", &minCoolSetpointLabel);
    lv_obj_t* maxCoolSetpointOption = createOption(content, "Max Cool Setpoint", "32.0°C", &maxCoolSetpointLabel);
    lv_obj_t* minHeatSetpointOption = createOption(content, "Min Heat Setpoint", "8.0°C", &minHeatSetpointLabel);
    lv_obj_t* maxHeatSetpointOption = createOption(content, "Max Heat Setpoint", "28.0°C", &maxHeatSetpointLabel);
    lv_obj_add_flag(minCoolSetpointOption, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_flag(maxCoolSetpointOption, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_flag(minHeatSetpointOption, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_flag(maxHeatSetpointOption, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(minCoolSetpointOption, onMinCoolSetpointClicked, LV_EVENT_CLICKED, this);
    lv_obj_add_event_cb(maxCoolSetpointOption, onMaxCoolSetpointClicked, LV_EVENT_CLICKED, this);
    lv_obj_add_event_cb(minHeatSetpointOption, onMinHeatSetpointClicked, LV_EVENT_CLICKED, this);
    lv_obj_add_event_cb(maxHeatSetpointOption, onMaxHeatSetpointClicked, LV_EVENT_CLICKED, this);

    lv_obj_t* backButton = createButton(container, LV_SYMBOL_LEFT, 75, 75, &lv_font_montserrat_32, [](lv_event_t* e) {
        postUIEvent({UIEventId::Back});
    }, nullptr);
    createTopbar(container, "Preferences", backButton, nullptr);

    created = true;
}

void PreferencesScreen::show() {
    lv_obj_remove_flag(container, LV_OBJ_FLAG_HIDDEN);
}

void PreferencesScreen::hide() {
    lv_obj_add_flag(container, LV_OBJ_FLAG_HIDDEN);
}

void PreferencesScreen::update(const AppState& appState) {
    minCoolSetpoint = appState.minCoolSetpoint;
    maxCoolSetpoint = appState.maxCoolSetpoint;
    minHeatSetpoint = appState.minHeatSetpoint;
    maxHeatSetpoint = appState.maxHeatSetpoint;
    lv_label_set_text(minCoolSetpointLabel, formatTemperature(minCoolSetpoint).c_str());
    lv_label_set_text(maxCoolSetpointLabel, formatTemperature(maxCoolSetpoint).c_str());
    lv_label_set_text(minHeatSetpointLabel, formatTemperature(minHeatSetpoint).c_str());
    lv_label_set_text(maxHeatSetpointLabel, formatTemperature(maxHeatSetpoint).c_str());
}