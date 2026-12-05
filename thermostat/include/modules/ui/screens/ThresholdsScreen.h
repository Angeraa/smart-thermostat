#pragma once

#include "Screen.h"
#include "utils/AppState.h"


class ThresholdsScreen final : public Screen {
public:
    void create(lv_obj_t* root) override;
    void show() override;
    void hide() override;
    void update(const AppState& appState) override;

    int getMinCompOnTime() const { return minCompOnTime; }
    int getMinHeatOnTime() const { return minHeatOnTime; }
    int getMinCompOffTime() const { return minCompOffTime; }
    int getMinHeatOffTime() const { return minHeatOffTime; }
    int getTempHysteresisDelta() const { return tempHysteresisDelta; }
    int getTempSetpointDelta() const { return tempSetpointDelta; }
private:
    lv_obj_t* minCompOnTimeLabel;
    lv_obj_t* minHeatOnTimeLabel;
    lv_obj_t* minCompOffTimeLabel;
    lv_obj_t* minHeatOffTimeLabel;
    lv_obj_t* tempHysteresisDeltaLabel;
    lv_obj_t* tempSetpointDeltaLabel;

    int minCompOnTime;
    int minHeatOnTime;
    int minCompOffTime;
    int minHeatOffTime;
    int tempHysteresisDelta;
    int tempSetpointDelta;
};