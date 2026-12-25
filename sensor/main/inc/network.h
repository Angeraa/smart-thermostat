#pragma once

#include <stdbool.h>

#include "esp_err.h"

extern char sensor_id[13];

void networkTask(void *pvParameters);

// Both are safe to call from any task
bool networkMqttIsConnected(void);

/**
 * Queue a message for the broker. Returns ESP_ERR_INVALID_STATE if it is not
 * connected. ESP_OK means queued, not yet acknowledged by the broker.
 */
esp_err_t networkPublish(const char *topic, const char *payload);
