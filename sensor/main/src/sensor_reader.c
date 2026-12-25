#include "sensor_reader.h"

#include <stdio.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "esp_timer.h"

#include "bme680_sensor.h"
#include "network.h"

static const char *TAG = "SensorReader";

i2c_port_t sensor_i2c_port = I2C_NUM_0;
int sda_pin = 21;
int scl_pin = 22;
int i2c_clock_speed = 100000;
uint8_t sensor_i2c_address = 0x76; // 0x77 if SDO is pulled high

// Publish to /sensor/<sensor_id>/<name>
static esp_err_t publishValue(const char *name, int decimals, float value)
{
    char topic[48];
    char payload[24];
    snprintf(topic, sizeof(topic), "sensor/%s/%s", sensor_id, name);
    snprintf(payload, sizeof(payload), "%.*f", decimals, value);
    return networkPublish(topic, payload);
}

// Names and value formats match what the thermostat parses
static esp_err_t publishReading(const sensor_reading_t *reading)
{
    // Temperature is whole tenths of a degree C, humidity whole percent; both truncate
    esp_err_t err = publishValue("temp", 0, (int)(reading->temperature * 10));
    if (err == ESP_OK) err = publishValue("hum", 0, (int)reading->humidity);
    if (err == ESP_OK) err = publishValue("pres", 2, reading->pressure);
    if (err == ESP_OK) err = publishValue("iaq", 2, reading->iaq);
    if (err == ESP_OK) err = publishValue("iaq_acc", 0, reading->iaq_accuracy);
    return err;
}

void sensorReaderTask(void *pvParameters)
{
    while (bme680SensorInit(sensor_i2c_address, sensor_i2c_port, sda_pin, scl_pin, i2c_clock_speed) != ESP_OK) {
        ESP_LOGE(TAG, "Sensor init failed, retrying");
        vTaskDelay(pdMS_TO_TICKS(5000));
    }

    sensor_reading_t reading;
    bool unsent = false;

    while (1) {
        int64_t next_call_ns;
        esp_err_t err = bme680SensorRead(&reading, &next_call_ns);

        if (err == ESP_OK) {
            unsent = true;
            ESP_LOGI(TAG, "%.2f C, %.2f %%RH, %.0f Pa, IAQ %.0f (accuracy %u)",
                     reading.temperature, reading.humidity, reading.pressure, reading.iaq, reading.iaq_accuracy);
        } else if (err != ESP_ERR_NOT_FINISHED) {
            ESP_LOGE(TAG, "Sensor read failed: %s", esp_err_to_name(err));
        }

        // Sleep until BSEC wants the next call. While a reading is unsent, wake
        // every second so it goes out as soon as the broker is reachable.
        while (1) {
            if (unsent && networkMqttIsConnected()) unsent = publishReading(&reading) != ESP_OK;

            int64_t wait_us = next_call_ns / 1000 - esp_timer_get_time();
            if (wait_us <= 0) break;

            uint32_t wait_ms = (wait_us + 999) / 1000; // Round up so the call is never early
            if (unsent && wait_ms > 1000) wait_ms = 1000;
            vTaskDelay((wait_ms + portTICK_PERIOD_MS - 1) / portTICK_PERIOD_MS);
        }
    }
}
