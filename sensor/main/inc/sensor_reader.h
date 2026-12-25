#pragma once

#include <stdint.h>

#include "driver/i2c_types.h"

extern i2c_port_t sensor_i2c_port;
extern int sda_pin;
extern int scl_pin;
extern int i2c_clock_speed;
extern uint8_t sensor_i2c_address;

void sensorReaderTask(void *pvParameters);