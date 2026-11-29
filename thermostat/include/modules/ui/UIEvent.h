#pragma once

#include "utils/messages.h"
#include <cstddef>

enum class UIEventId {
    SwitchScreen,
    Back,
    OpenSetpointDialog,
    SetpointSelected,
    OpenItemSelectorDialog,
    ItemSelectorSelected,

    AppStateChange
};

typedef void (*UIEventCallback)(void*, int);

enum class SetpointRangeSource {
    Custom,
    AppStateCool,
    AppStateHeat,
    Global
};

struct ItemSelectorOption {
    const char* label = nullptr;
    int value = 0;
};

struct UIEvent {
    UIEventId id = UIEventId::SwitchScreen;
    int value = 0;
    UIEventCallback callback = nullptr;
    void* context = nullptr;
    const char* title = nullptr;
    const ItemSelectorOption* options = nullptr;
    size_t optionCount = 0;
    MessageType type = MessageType::Count;
    SetpointRangeSource setpointRangeSource = SetpointRangeSource::Custom;
    int minSetpoint = 150;
    int maxSetpoint = 300;
};