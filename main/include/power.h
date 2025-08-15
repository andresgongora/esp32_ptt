#pragma once

#include <stdbool.h>

typedef enum {
    POWER_ESP32C3_160MHZ = 160,
    POWER_ESP32C3_80MHZ  = 80,
    POWER_ESP32C3_40MHZ  = 40,
} power_Freqyency;

typedef struct {
    power_Freqyency max_freq_mhz; ///< 160 MHz is the maximum frequency for ESP32-C3.
    power_Freqyency min_freq_mhz; ///< Lower than 40 MHz does not work for BLE.
    bool            enable_auto_light_sleep_mode;
} power_Config;

void power_init(power_Config);
void power_enterLightSleepMode(void);
void power_enterDeepSleepMode(void);
