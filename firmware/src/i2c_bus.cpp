#include "i2c_bus.h"

#include <Wire.h>

SemaphoreHandle_t i2c_bus_mutex = nullptr;

void initializeI2CBus(int sda_pin, int scl_pin, uint32_t clock_hz)
{
    const bool initialized = Wire.begin(sda_pin, scl_pin);
    assert(initialized);
    Wire.setClock(clock_hz);

    i2c_bus_mutex = xSemaphoreCreateMutex();
    assert(i2c_bus_mutex != nullptr);
}
