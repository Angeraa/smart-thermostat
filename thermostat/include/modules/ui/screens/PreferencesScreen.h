#pragma once

#include "modules/ui/screens/Screen.h"

class PreferencesScreen final : public Screen {
public:
    void create(lv_obj_t* root) override;
    void show() override;
    void hide() override;
    void update(const AppState& appState) override;

    int getMinCoolSetpoint() const { return minCoolSetpoint; }
    int getMaxCoolSetpoint() const { return maxCoolSetpoint; }
    int getMinHeatSetpoint() const { return minHeatSetpoint; }
    int getMaxHeatSetpoint() const { return maxHeatSetpoint; }

private:
    lv_obj_t* minCoolSetpointLabel = nullptr;
    lv_obj_t* maxCoolSetpointLabel = nullptr;
    lv_obj_t* minHeatSetpointLabel = nullptr;
    lv_obj_t* maxHeatSetpointLabel = nullptr;
    int minCoolSetpoint = 160;
    int maxCoolSetpoint = 320;
    int minHeatSetpoint = 80;
    int maxHeatSetpoint = 280;
};