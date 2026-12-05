#include "modules/ui/screens/ThresholdsScreen.h"
#include "modules/ui/UIEvent.h"
#include "modules/ui/ui_events.h"
#include "utils/uiPrefabs.h"
#include "utils/formatting.h"

static const ItemSelectorOption timeOptions[] = {
    {"60s", 60},
    {"120s", 120},
    {"180s", 180},
    {"240s", 240},
    {"300s", 300},
    {"360s", 360},
    {"420s", 420},
    {"480s", 480},
    {"540s", 540},
    {"600s", 600},
};

static const ItemSelectorOption hysteresisOptions[] = {
    {"2.0", 20},
    {"3.0", 30},
    {"4.0", 40},
    {"5.0", 50},
};

static const ItemSelectorOption setpointDeltaOptions[] = {
    {"2.0", 20},
    {"3.0", 30},
    {"4.0", 40},
    {"5.0", 50},
    {"6.0", 60},
    {"7.0", 70},
    {"8.0", 80},
};

static void minCompOnTimeCallback(void*, int value) {
    UIEvent event;
    event.id = UIEventId::AppStateChange;
    event.value = value;
    event.type = MessageType::MinCompOnTimeSeconds;
    postUIEvent(event);
}

static void minCompOffTimeCallback(void*, int value) {
    UIEvent event;
    event.id = UIEventId::AppStateChange;
    event.value = value;
    event.type = MessageType::MinCompOffTimeSeconds;
    postUIEvent(event);
}

static void minHeatOnTimeCallback(void*, int value) {
    UIEvent event;
    event.id = UIEventId::AppStateChange;
    event.value = value;
    event.type = MessageType::MinHeatOnTimeSeconds;
    postUIEvent(event);
}

static void minHeatOffTimeCallback(void*, int value) {
    UIEvent event;
    event.id = UIEventId::AppStateChange;
    event.value = value;
    event.type = MessageType::MinHeatOffTimeSeconds;
    postUIEvent(event);
}

static void tempHysteresisDeltaCallback(void*, int value) {
    UIEvent event;
    event.id = UIEventId::AppStateChange;
    event.value = value;
    event.type = MessageType::TempHysteresisDelta;
    postUIEvent(event);
}

static void tempSetpointDeltaCallback(void*, int value) {
    UIEvent event;
    event.id = UIEventId::AppStateChange;
    event.value = value;
    event.type = MessageType::TempSetpointDelta;
    postUIEvent(event);
}

static void onMinCompOffTimeOptionClicked(lv_event_t* e) {
    ThresholdsScreen* screen = static_cast<ThresholdsScreen*>(lv_event_get_user_data(e));
    postUIEvent({
        UIEventId::OpenItemSelectorDialog,
        screen->getMinCompOffTime(),
        minCompOffTimeCallback,
        screen,
        "Min Comp Off Time",
        timeOptions,
        sizeof(timeOptions) / sizeof(timeOptions[0]),
    });
}

static void onMinCompOnTimeOptionClicked(lv_event_t* e) {
    ThresholdsScreen* screen = static_cast<ThresholdsScreen*>(lv_event_get_user_data(e));
    postUIEvent({
        UIEventId::OpenItemSelectorDialog,
        screen->getMinCompOnTime(),
        minCompOnTimeCallback,
        screen,
        "Min Comp On Time",
        timeOptions,
        sizeof(timeOptions) / sizeof(timeOptions[0]),
    });
}

static void onMinHeatOffTimeOptionClicked(lv_event_t* e) {
    ThresholdsScreen* screen = static_cast<ThresholdsScreen*>(lv_event_get_user_data(e));
    postUIEvent({
        UIEventId::OpenItemSelectorDialog,
        screen->getMinHeatOffTime(),
        minHeatOffTimeCallback,
        screen,
        "Min Heat Off Time",
        timeOptions,
        sizeof(timeOptions) / sizeof(timeOptions[0]),
    });
}

static void onMinHeatOnTimeOptionClicked(lv_event_t* e) {
    ThresholdsScreen* screen = static_cast<ThresholdsScreen*>(lv_event_get_user_data(e));
    postUIEvent({
        UIEventId::OpenItemSelectorDialog,
        screen->getMinHeatOnTime(),
        minHeatOnTimeCallback,
        screen,
        "Min Heat On Time",
        timeOptions,
        sizeof(timeOptions) / sizeof(timeOptions[0]),
    });
}

static void onTempHysteresisDeltaOptionClicked(lv_event_t* e) {
    ThresholdsScreen* screen = static_cast<ThresholdsScreen*>(lv_event_get_user_data(e));
    postUIEvent({
        UIEventId::OpenItemSelectorDialog,
        screen->getTempHysteresisDelta(),
        tempHysteresisDeltaCallback,
        screen,
        "Temp Hysteresis Delta",
        hysteresisOptions,
        sizeof(hysteresisOptions) / sizeof(hysteresisOptions[0]),
    });
}

static void onTempSetpointDeltaOptionClicked(lv_event_t* e) {
    ThresholdsScreen* screen = static_cast<ThresholdsScreen*>(lv_event_get_user_data(e));
    postUIEvent({
        UIEventId::OpenItemSelectorDialog,
        screen->getTempSetpointDelta(),
        tempSetpointDeltaCallback,
        screen,
        "Temp Setpoint Delta",
        setpointDeltaOptions,
        sizeof(setpointDeltaOptions) / sizeof(setpointDeltaOptions[0]),
    });
}

void ThresholdsScreen::create(lv_obj_t* root) {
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

    lv_obj_t* minCompOffTimeOption = createOption(content, "Min Comp Off Time", "60s", &minCompOffTimeLabel);
    lv_obj_t* minCompOnTimeOption = createOption(content, "Min Comp On Time", "300s", &minCompOnTimeLabel);
    lv_obj_t* minHeatOffTimeOption = createOption(content, "Min Heat Off Time", "60s", &minHeatOffTimeLabel);
    lv_obj_t* minHeatOnTimeOption = createOption(content, "Min Heat On Time", "300s", &minHeatOnTimeLabel);
    lv_obj_t* tempHysteresisDeltaOption = createOption(content, "Temp Hysteresis Delta", "4°C", &tempHysteresisDeltaLabel);
    lv_obj_t* tempSetpointDeltaOption = createOption(content, "Temp Setpoint Delta", "4°C", &tempSetpointDeltaLabel);
    lv_obj_add_event_cb(minCompOffTimeOption, onMinCompOffTimeOptionClicked, LV_EVENT_CLICKED, this);
    lv_obj_add_event_cb(minCompOnTimeOption, onMinCompOnTimeOptionClicked, LV_EVENT_CLICKED, this);
    lv_obj_add_event_cb(minHeatOffTimeOption, onMinHeatOffTimeOptionClicked, LV_EVENT_CLICKED, this);
    lv_obj_add_event_cb(minHeatOnTimeOption, onMinHeatOnTimeOptionClicked, LV_EVENT_CLICKED, this);
    lv_obj_add_event_cb(tempHysteresisDeltaOption, onTempHysteresisDeltaOptionClicked, LV_EVENT_CLICKED, this);
    lv_obj_add_event_cb(tempSetpointDeltaOption, onTempSetpointDeltaOptionClicked, LV_EVENT_CLICKED, this);

    lv_obj_t* backButton = createButton(container, LV_SYMBOL_LEFT, 75, 75, &lv_font_montserrat_32, [](lv_event_t* e) {
        postUIEvent({UIEventId::Back});
    }, nullptr);
    createTopbar(container, "Thresholds", backButton, nullptr);

    created = true;
}

void ThresholdsScreen::show() {
    lv_obj_remove_flag(container, LV_OBJ_FLAG_HIDDEN);
}

void ThresholdsScreen::hide() {
    lv_obj_add_flag(container, LV_OBJ_FLAG_HIDDEN);
}

void ThresholdsScreen::update(const AppState& appState) {
    minCompOffTime = appState.minCompOffTimeSeconds;
    minCompOnTime = appState.minCompOnTimeSeconds;
    minHeatOffTime = appState.minHeatOffTimeSeconds;
    minHeatOnTime = appState.minHeatOnTimeSeconds;
    tempHysteresisDelta = appState.tempHysteresisDelta;
    tempSetpointDelta = appState.tempSetpointDelta;
    lv_label_set_text(minCompOffTimeLabel, formatDuration(minCompOffTime).c_str());
    lv_label_set_text(minCompOnTimeLabel, formatDuration(minCompOnTime).c_str());
    lv_label_set_text(minHeatOffTimeLabel, formatDuration(minHeatOffTime).c_str());
    lv_label_set_text(minHeatOnTimeLabel, formatDuration(minHeatOnTime).c_str());
    lv_label_set_text(tempHysteresisDeltaLabel, formatTemperature(tempHysteresisDelta).c_str());
    lv_label_set_text(tempSetpointDeltaLabel, formatTemperature(tempSetpointDelta).c_str());
}