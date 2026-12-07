#include "modules/ConfigModule.h"
#include "utils/logging.h"
#include <algorithm>

namespace {

enum class SetpointPriority {
    Heat,
    Cool
};

bool hasValidSetpointRanges(
    int minHeatSetpoint,
    int maxHeatSetpoint,
    int minCoolSetpoint,
    int maxCoolSetpoint,
    int tempSetpointDelta) {
    return minHeatSetpoint <= maxHeatSetpoint &&
           minCoolSetpoint <= maxCoolSetpoint &&
           tempSetpointDelta >= 0 &&
           minHeatSetpoint + tempSetpointDelta <= maxCoolSetpoint;
}

bool acceptSetpointRanges(
    int minHeatSetpoint,
    int maxHeatSetpoint,
    int minCoolSetpoint,
    int maxCoolSetpoint,
    int tempSetpointDelta) {
    if (hasValidSetpointRanges(
            minHeatSetpoint,
            maxHeatSetpoint,
            minCoolSetpoint,
            maxCoolSetpoint,
            tempSetpointDelta)) {
        return true;
    }
    logError("Setpoint bounds and delta do not form a valid range", "ConfigModule");
    return false;
}

void normalizeSetpoints(
    int& heatSetpoint,
    int& coolSetpoint,
    int minHeatSetpoint,
    int maxHeatSetpoint,
    int minCoolSetpoint,
    int maxCoolSetpoint,
    int tempSetpointDelta,
    SetpointPriority priority) {
    const int delta = tempSetpointDelta;
    if (priority == SetpointPriority::Heat) {
        const int maxHeat = std::min(maxHeatSetpoint, maxCoolSetpoint - delta);
        heatSetpoint = std::clamp(heatSetpoint, minHeatSetpoint, maxHeat);
        const int minCool = std::max(minCoolSetpoint, heatSetpoint + delta);
        coolSetpoint = std::clamp(coolSetpoint, minCool, maxCoolSetpoint);
        return;
    }

    const int minCool = std::max(minCoolSetpoint, minHeatSetpoint + delta);
    coolSetpoint = std::clamp(coolSetpoint, minCool, maxCoolSetpoint);
    const int maxHeat = std::min(maxHeatSetpoint, coolSetpoint - delta);
    heatSetpoint = std::clamp(heatSetpoint, minHeatSetpoint, maxHeat);
}

}

ConfigModule::ConfigModule() {
    // When non-volatile storage is added, load persisted state here, file handle etc.
}

ConfigModule::~ConfigModule() {
    // Cleanup any stuff that was added in constructor like file handles or maybe save state before closing some debug
    // logging of final state
}

void ConfigModule::update(const Message msg) {
    std::lock_guard<std::mutex> lock(_stateMutex);
    size_t inactive = 1ul - _activeBuffer;
    switch (msg.type) {
    case MessageType::SensorTemp: {
        if (msg.payload != PayloadType::Int) {
            logError("Temp value expects 'int'", "ConfigModule");
            return;
        }
        _appStateBuffers[inactive].currTemp = msg.data.intValue;
        break;
    }
    case MessageType::SensorHum: {
        if (msg.payload != PayloadType::Int) {
            logError("Humidity value expects 'int'", "ConfigModule");
            return;
        }
        _appStateBuffers[inactive].currHum = msg.data.intValue;
        break;
    }
    case MessageType::SensorPres: {
        if (msg.payload != PayloadType::Float) {
            logError("Pressure value expects 'float'", "ConfigModule");
            return;
        }
        _appStateBuffers[inactive].currPressure = msg.data.floatValue;
        break;
    }
    case MessageType::SensorIAQ: {
        if (msg.payload != PayloadType::Float) {
            logError("IAQ value expects 'float'", "ConfigModule");
            return;
        }
        _appStateBuffers[inactive].currIAQ = msg.data.floatValue;
        break;
    }
    case MessageType::SensorIAQAcc: {
        if (msg.payload != PayloadType::Float) {
            logError("IAQ Accuracy value expects 'float'", "ConfigModule");
            return;
        }
        _appStateBuffers[inactive].currIAQAcc = msg.data.floatValue;
        break;
    }
    case MessageType::HVACState: {
        if (msg.payload != PayloadType::SizeT) {
            logError("HVAC State value expects 'size_t'", "ConfigModule");
            return;
        }
        _appStateBuffers[inactive].state = static_cast<HvacState>(msg.data.sizeValue);
        break;
    }
    case MessageType::HeatSetpoint: {
        if (msg.payload != PayloadType::Int) {
            logError("Heat setpoint value expects 'int'", "ConfigModule");
            return;
        }
        AppState& state = _appStateBuffers[inactive];
        int heatSetpoint = msg.data.intValue;
        int coolSetpoint = state.coolSetpoint;
        normalizeSetpoints(
            heatSetpoint,
            coolSetpoint,
            state.minHeatSetpoint,
            state.maxHeatSetpoint,
            state.minCoolSetpoint,
            state.maxCoolSetpoint,
            state.tempSetpointDelta,
            SetpointPriority::Heat);
        state.heatSetpoint = heatSetpoint;
        state.coolSetpoint = coolSetpoint;
        break;
    }
    case MessageType::CoolSetpoint: {
        if (msg.payload != PayloadType::Int) {
            logError("Cool setpoint value expects 'int'", "ConfigModule");
            return;
        }
        AppState& state = _appStateBuffers[inactive];
        int heatSetpoint = state.heatSetpoint;
        int coolSetpoint = msg.data.intValue;
        normalizeSetpoints(
            heatSetpoint,
            coolSetpoint,
            state.minHeatSetpoint,
            state.maxHeatSetpoint,
            state.minCoolSetpoint,
            state.maxCoolSetpoint,
            state.tempSetpointDelta,
            SetpointPriority::Cool);
        state.heatSetpoint = heatSetpoint;
        state.coolSetpoint = coolSetpoint;
        break;
    }
    case MessageType::HVACMode: {
        if (msg.payload != PayloadType::SizeT && msg.payload != PayloadType::Int) {
            logError("HVAC Mode value expects 'size_t' or 'int'", "ConfigModule");
            return;
        }
        if (msg.payload == PayloadType::Int) {
            _appStateBuffers[inactive].mode = static_cast<HvacMode>(msg.data.intValue);
        } else {
            _appStateBuffers[inactive].mode = static_cast<HvacMode>(msg.data.sizeValue);
        }
        break;
    }
    case MessageType::MaxCoolSetpoint: {
        if (msg.payload != PayloadType::Int) {
            logError("Max Cool setpoint value expects 'int'", "ConfigModule");
            return;
        }
        AppState& state = _appStateBuffers[inactive];
        const int maxCoolSetpoint = msg.data.intValue;
        if (!acceptSetpointRanges(
                state.minHeatSetpoint,
                state.maxHeatSetpoint,
                state.minCoolSetpoint,
                maxCoolSetpoint,
                state.tempSetpointDelta)) {
            return;
        }
        int heatSetpoint = state.heatSetpoint;
        int coolSetpoint = state.coolSetpoint;
        normalizeSetpoints(
            heatSetpoint,
            coolSetpoint,
            state.minHeatSetpoint,
            state.maxHeatSetpoint,
            state.minCoolSetpoint,
            maxCoolSetpoint,
            state.tempSetpointDelta,
            SetpointPriority::Cool);
        state.maxCoolSetpoint = maxCoolSetpoint;
        state.heatSetpoint = heatSetpoint;
        state.coolSetpoint = coolSetpoint;
        break;
    }
    case MessageType::MinCoolSetpoint: {
        if (msg.payload != PayloadType::Int) {
            logError("Min Cool setpoint value expects 'int'", "ConfigModule");
            return;
        }
        AppState& state = _appStateBuffers[inactive];
        const int minCoolSetpoint = msg.data.intValue;
        if (!acceptSetpointRanges(
                state.minHeatSetpoint,
                state.maxHeatSetpoint,
                minCoolSetpoint,
                state.maxCoolSetpoint,
                state.tempSetpointDelta)) {
            return;
        }
        int heatSetpoint = state.heatSetpoint;
        int coolSetpoint = state.coolSetpoint;
        normalizeSetpoints(
            heatSetpoint,
            coolSetpoint,
            state.minHeatSetpoint,
            state.maxHeatSetpoint,
            minCoolSetpoint,
            state.maxCoolSetpoint,
            state.tempSetpointDelta,
            SetpointPriority::Cool);
        state.minCoolSetpoint = minCoolSetpoint;
        state.heatSetpoint = heatSetpoint;
        state.coolSetpoint = coolSetpoint;
        break;
    }
    case MessageType::MaxHeatSetpoint: {
        if (msg.payload != PayloadType::Int) {
            logError("Max Heat setpoint value expects 'int'", "ConfigModule");
            return;
        }
        AppState& state = _appStateBuffers[inactive];
        const int maxHeatSetpoint = msg.data.intValue;
        if (!acceptSetpointRanges(
                state.minHeatSetpoint,
                maxHeatSetpoint,
                state.minCoolSetpoint,
                state.maxCoolSetpoint,
                state.tempSetpointDelta)) {
            return;
        }
        int heatSetpoint = state.heatSetpoint;
        int coolSetpoint = state.coolSetpoint;
        normalizeSetpoints(
            heatSetpoint,
            coolSetpoint,
            state.minHeatSetpoint,
            maxHeatSetpoint,
            state.minCoolSetpoint,
            state.maxCoolSetpoint,
            state.tempSetpointDelta,
            SetpointPriority::Heat);
        state.maxHeatSetpoint = maxHeatSetpoint;
        state.heatSetpoint = heatSetpoint;
        state.coolSetpoint = coolSetpoint;
        break;
    }
    case MessageType::MinHeatSetpoint: {
        if (msg.payload != PayloadType::Int) {
            logError("Min Heat setpoint value expects 'int'", "ConfigModule");
            return;
        }
        AppState& state = _appStateBuffers[inactive];
        const int minHeatSetpoint = msg.data.intValue;
        if (!acceptSetpointRanges(
                minHeatSetpoint,
                state.maxHeatSetpoint,
                state.minCoolSetpoint,
                state.maxCoolSetpoint,
                state.tempSetpointDelta)) {
            return;
        }
        int heatSetpoint = state.heatSetpoint;
        int coolSetpoint = state.coolSetpoint;
        normalizeSetpoints(
            heatSetpoint,
            coolSetpoint,
            minHeatSetpoint,
            state.maxHeatSetpoint,
            state.minCoolSetpoint,
            state.maxCoolSetpoint,
            state.tempSetpointDelta,
            SetpointPriority::Heat);
        state.minHeatSetpoint = minHeatSetpoint;
        state.heatSetpoint = heatSetpoint;
        state.coolSetpoint = coolSetpoint;
        break;
    }
    case MessageType::MinCompOnTimeSeconds: {
        if (msg.payload != PayloadType::Int) {
            logError("Min Comp On Time value expects 'int'", "ConfigModule");
            return;
        }
        _appStateBuffers[inactive].minCompOnTimeSeconds = msg.data.intValue;
        break;
    }
    case MessageType::MinHeatOnTimeSeconds: {
        if (msg.payload != PayloadType::Int) {
            logError("Min Heat On Time value expects 'int'", "ConfigModule");
            return;
        }
        _appStateBuffers[inactive].minHeatOnTimeSeconds = msg.data.intValue;
        break;
    }
    case MessageType::MinCompOffTimeSeconds: {
        if (msg.payload != PayloadType::Int) {
            logError("Min Comp Off Time value expects 'int'", "ConfigModule");
            return;
        }
        _appStateBuffers[inactive].minCompOffTimeSeconds = msg.data.intValue;
        break;
    }
    case MessageType::MinHeatOffTimeSeconds: {
        if (msg.payload != PayloadType::Int) {
            logError("Min Heat Off Time value expects 'int'", "ConfigModule");
            return;
        }
        _appStateBuffers[inactive].minHeatOffTimeSeconds = msg.data.intValue;
        break;
    }
    case MessageType::TempHysteresisDelta: {
        if (msg.payload != PayloadType::Int) {
            logError("Temp Hysteresis Delta value expects 'int'", "ConfigModule");
            return;
        }
        _appStateBuffers[inactive].tempHysteresisDelta = msg.data.intValue;
        break;
    }
    case MessageType::TempSetpointDelta: {
        if (msg.payload != PayloadType::Int) {
            logError("Temp Setpoint Delta value expects 'int'", "ConfigModule");
            return;
        }
        AppState& state = _appStateBuffers[inactive];
        const int tempSetpointDelta = msg.data.intValue;
        if (!acceptSetpointRanges(
                state.minHeatSetpoint,
                state.maxHeatSetpoint,
                state.minCoolSetpoint,
                state.maxCoolSetpoint,
                tempSetpointDelta)) {
            return;
        }
        int heatSetpoint = state.heatSetpoint;
        int coolSetpoint = state.coolSetpoint;
        normalizeSetpoints(
            heatSetpoint,
            coolSetpoint,
            state.minHeatSetpoint,
            state.maxHeatSetpoint,
            state.minCoolSetpoint,
            state.maxCoolSetpoint,
            tempSetpointDelta,
            SetpointPriority::Heat);
        state.tempSetpointDelta = tempSetpointDelta;
        state.heatSetpoint = heatSetpoint;
        state.coolSetpoint = coolSetpoint;
        break;
    }
    default:
        logError("Unknown update type", "ConfigModule");
        break;
    }
}

AppState ConfigModule::snapshot() {
    std::lock_guard<std::mutex> lock(_stateMutex);
    return _appStateBuffers[_activeBuffer];
}

ConfigSnapshot ConfigModule::snapshotWithVersion() {
    std::lock_guard<std::mutex> lock(_stateMutex);
    return {_appStateBuffers[_activeBuffer], _stateVersion};
}

uint64_t ConfigModule::version() {
    std::lock_guard<std::mutex> lock(_stateMutex);
    return _stateVersion;
}

void ConfigModule::syncState() {
    std::lock_guard<std::mutex> lock(_stateMutex);
    _activeBuffer = 1ul - _activeBuffer;
    _appStateBuffers[1ul - _activeBuffer] = _appStateBuffers[_activeBuffer];
    ++_stateVersion;
}