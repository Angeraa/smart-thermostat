#pragma once

#include <cstdint>
#include <mutex>
#include "utils/AppState.h"
#include "utils/messages.h"

struct ConfigSnapshot {
    AppState state;
    uint64_t version = 0;
};

class ConfigModule {
public:
    ConfigModule();
    ~ConfigModule();

    void update(const Message msg);
    AppState snapshot();
    ConfigSnapshot snapshotWithVersion();
    uint64_t version();
    void syncState();
private:
    std::mutex _stateMutex;
    AppState _appStateBuffers[2]{{}, {}};
    size_t _activeBuffer{0};
    uint64_t _stateVersion{0};
};