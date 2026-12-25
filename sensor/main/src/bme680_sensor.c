#include "bme680_sensor.h"

#include <stdbool.h>
#include <string.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "esp_timer.h"

#include "bme680.h"
#include "bsec_interface.h"
#include "bsec_iaq.h"

#define HEATER_PROFILE 0
#define NUM_OUTPUTS    4
#define RETRY_DELAY_NS 1000000000LL

static const char *TAG = "BME680";

static bme680_t sensor;
static sensor_reading_t latest;

static int64_t nowNs(void) {
    return esp_timer_get_time() * 1000;
}

static esp_err_t initBsec(void) {
    // Too large for a task stack
    static uint8_t work_buffer[BSEC_MAX_WORKBUFFER_SIZE];

    bsec_library_return_t status = bsec_init();
    if (status != BSEC_OK) {
        ESP_LOGE(TAG, "bsec_init failed: %d", status);
        return ESP_FAIL;
    }

    status = bsec_set_configuration(bsec_config_iaq, sizeof(bsec_config_iaq), work_buffer, sizeof(work_buffer));
    if (status != BSEC_OK) {
        ESP_LOGE(TAG, "bsec_set_configuration failed: %d", status);
        return ESP_FAIL;
    }

    const bsec_sensor_configuration_t outputs[NUM_OUTPUTS] = {
        {.sensor_id = BSEC_OUTPUT_IAQ, .sample_rate = BSEC_SAMPLE_RATE_ULP},
        {.sensor_id = BSEC_OUTPUT_SENSOR_HEAT_COMPENSATED_TEMPERATURE, .sample_rate = BSEC_SAMPLE_RATE_ULP},
        {.sensor_id = BSEC_OUTPUT_SENSOR_HEAT_COMPENSATED_HUMIDITY, .sample_rate = BSEC_SAMPLE_RATE_ULP},
        {.sensor_id = BSEC_OUTPUT_RAW_PRESSURE, .sample_rate = BSEC_SAMPLE_RATE_ULP},
    };
    bsec_sensor_configuration_t required[BSEC_MAX_PHYSICAL_SENSOR];
    uint8_t n_required = BSEC_MAX_PHYSICAL_SENSOR;

    status = bsec_update_subscription(outputs, NUM_OUTPUTS, required, &n_required);
    if (status < BSEC_OK) {
        ESP_LOGE(TAG, "bsec_update_subscription failed: %d", status);
        return ESP_FAIL;
    }
    if (status > BSEC_OK) ESP_LOGW(TAG, "bsec_update_subscription warning: %d", status);

    return ESP_OK;
}

esp_err_t bme680SensorInit(uint8_t address, i2c_port_t port, gpio_num_t sda, gpio_num_t scl, uint32_t clock_hz) {
    memset(&sensor, 0, sizeof(sensor));
    memset(&latest, 0, sizeof(latest));

    esp_err_t err = bme680_init_desc(&sensor, address, port, sda, scl);
    if (err != ESP_OK) return err;

    // The component defaults to 1 MHz with no internal pull-ups
    sensor.i2c_dev.cfg.master.clk_speed = clock_hz;
    sensor.i2c_dev.cfg.sda_pullup_en = true;
    sensor.i2c_dev.cfg.scl_pullup_en = true;

    err = bme680_init_sensor(&sensor);
    if (err == ESP_OK) err = bme680_set_filter_size(&sensor, BME680_IIR_SIZE_7);
    if (err == ESP_OK) err = initBsec();

    if (err != ESP_OK) bme680_free_desc(&sensor);
    return err;
}

// Run one forced measurement using the settings BSEC asked for
static esp_err_t measure(const bsec_bme_settings_t *settings, bme680_values_fixed_t *values) {
    esp_err_t err = bme680_set_oversampling_rates(&sensor,
                                                  (bme680_oversampling_rate_t)settings->temperature_oversampling,
                                                  (bme680_oversampling_rate_t)settings->pressure_oversampling,
                                                  (bme680_oversampling_rate_t)settings->humidity_oversampling);
    if (err != ESP_OK) return err;

    if (settings->run_gas) {
        err = bme680_set_heater_profile(&sensor, HEATER_PROFILE, settings->heater_temperature,
                                        settings->heater_duration);
        if (err != ESP_OK) return err;
    }
    err = bme680_use_heater_profile(&sensor, settings->run_gas ? HEATER_PROFILE : BME680_HEATER_NOT_USED);
    if (err != ESP_OK) return err;

    uint32_t duration_ticks;
    err = bme680_get_measurement_duration(&sensor, &duration_ticks);
    if (err != ESP_OK) return err;

    err = bme680_force_measurement(&sensor);
    if (err != ESP_OK) return err;
    vTaskDelay(duration_ticks);

    err = bme680_get_results_fixed(&sensor, values);
    // The component leaves this set on failure, which would block every later measurement
    if (err != ESP_OK) sensor.meas_started = false;
    return err;
}

static void addInput(bsec_input_t *inputs, uint8_t *count, uint8_t id, float signal, int64_t timestamp) {
    inputs[*count] = (bsec_input_t){
        .time_stamp = timestamp,
        .signal = signal,
        .signal_dimensions = 1,
        .sensor_id = id,
    };
    (*count)++;
}

esp_err_t bme680SensorRead(sensor_reading_t *reading, int64_t *next_call_ns) {
    if (reading == NULL || next_call_ns == NULL) return ESP_ERR_INVALID_ARG;

    int64_t timestamp = nowNs();
    *next_call_ns = timestamp + RETRY_DELAY_NS; // Used only if BSEC can't say when to call next
    bsec_bme_settings_t settings = {0};
    bsec_library_return_t status = bsec_sensor_control(timestamp, &settings);
    if (status < BSEC_OK) {
        ESP_LOGE(TAG, "bsec_sensor_control failed: %d", status);
        return ESP_FAIL;
    }
    if (status > BSEC_OK) ESP_LOGW(TAG, "bsec_sensor_control warning: %d", status);

    *next_call_ns = settings.next_call;
    if (!settings.trigger_measurement) return ESP_ERR_NOT_FINISHED;

    bme680_values_fixed_t values;
    esp_err_t err = measure(&settings, &values);
    if (err != ESP_OK) return err;

    bsec_input_t inputs[4];
    uint8_t n_inputs = 0;
    if (settings.process_data & BSEC_PROCESS_TEMPERATURE) {
        addInput(inputs, &n_inputs, BSEC_INPUT_TEMPERATURE, values.temperature / 100.0f, timestamp);
    }
    if (settings.process_data & BSEC_PROCESS_HUMIDITY) {
        addInput(inputs, &n_inputs, BSEC_INPUT_HUMIDITY, values.humidity / 1000.0f, timestamp);
    }
    if (settings.process_data & BSEC_PROCESS_PRESSURE) {
        addInput(inputs, &n_inputs, BSEC_INPUT_PRESSURE, values.pressure, timestamp);
    }
    // The component reports 0 ohms when the gas reading is invalid or the heater was unstable
    if ((settings.process_data & BSEC_PROCESS_GAS) && values.gas_resistance != 0) {
        addInput(inputs, &n_inputs, BSEC_INPUT_GASRESISTOR, values.gas_resistance, timestamp);
    }
    if (n_inputs == 0) return ESP_ERR_NOT_FINISHED;

    bsec_output_t outputs[NUM_OUTPUTS];
    uint8_t n_outputs = NUM_OUTPUTS;
    status = bsec_do_steps(inputs, n_inputs, outputs, &n_outputs);
    if (status < BSEC_OK) {
        ESP_LOGE(TAG, "bsec_do_steps failed: %d", status);
        return ESP_FAIL;
    }
    if (status > BSEC_OK) ESP_LOGW(TAG, "bsec_do_steps warning: %d", status);
    if (n_outputs == 0) return ESP_ERR_NOT_FINISHED;

    for (uint8_t i = 0; i < n_outputs; i++) {
        switch (outputs[i].sensor_id) {
            case BSEC_OUTPUT_SENSOR_HEAT_COMPENSATED_TEMPERATURE:
                latest.temperature = outputs[i].signal;
                break;
            case BSEC_OUTPUT_SENSOR_HEAT_COMPENSATED_HUMIDITY:
                latest.humidity = outputs[i].signal;
                break;
            case BSEC_OUTPUT_RAW_PRESSURE:
                latest.pressure = outputs[i].signal;
                break;
            case BSEC_OUTPUT_IAQ:
                latest.iaq = outputs[i].signal;
                latest.iaq_accuracy = outputs[i].accuracy;
                break;
            default:
                break;
        }
    }

    *reading = latest;
    return ESP_OK;
}
