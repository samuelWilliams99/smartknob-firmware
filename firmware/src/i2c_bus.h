#pragma once

#include <Arduino.h>

extern SemaphoreHandle_t i2c_bus_mutex;

void initializeI2CBus(int sda_pin, int scl_pin, uint32_t clock_hz);
