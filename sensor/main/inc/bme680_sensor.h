#pragma once

#include <stdint.h>

#include "driver/gpio.h"
#include "driver/i2c_types.h"
#include "esp_err.h"

typedef struct {
    float temperature;    // degrees C, heat compensated by BSEC
    float humidity;       // %RH, heat compensated by BSEC
    float pressure;       // Pa
    float iaq;            // 0 (clean) to 500 (heavily polluted)
    uint8_t iaq_accuracy; // 0 (still stabilizing) to 3 (calibrated)
} sensor_reading_t;

/**
 * Initialize the BME680 and BSEC. i2cdev_init() must have been called first.
 * Safe to call again if it fails.
 */
esp_err_t bme680SensorInit(uint8_t address, i2c_port_t port, gpio_num_t sda, gpio_num_t scl, uint32_t clock_hz);

/**
 * Take one measurement in ultra low power mode (one sample every 300 s).
 * Does not wait for the sample to be due: the caller must call again at
 * *next_call_ns, on the esp_timer_get_time() clock in nanoseconds.
 * next_call_ns is written on success and on failure.
 * reading is only written when ESP_OK is returned.
 * Must be called from a single task.
 */
esp_err_t bme680SensorRead(sensor_reading_t *reading, int64_t *next_call_ns);
