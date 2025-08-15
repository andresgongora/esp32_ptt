#include "power.h"

#include "driver/gpio.h"
#include "driver/spi_master.h"
#include "driver/timer.h"
#include "driver/uart.h"
#include "esp_adc/adc_cali.h"
#include "esp_adc/adc_oneshot.h"
#include "esp_log.h"
#include "esp_pm.h"
#include "esp_sleep.h"
#include "esp_wifi.h"
#include "log.h"

// -------------------------------------------------------------------------------------------------
// Private
//

static power_Config _config = { .max_freq_mhz                 = POWER_ESP32C3_160MHZ,
                                .min_freq_mhz                 = POWER_ESP32C3_40MHZ,
                                .enable_auto_light_sleep_mode = true };

// -------------------------------------------------------------------------------------------------
// Private
//

void _disableUnusedPeripherals(void) {
    esp_wifi_stop();
    esp_wifi_deinit();

    // Timers: Disable general-purpose hardware timers if not used
    for (int timer_group = 0; timer_group < TIMER_GROUP_MAX; ++timer_group) {
        for (int timer_idx = 0; timer_idx < TIMER_MAX; ++timer_idx) {
            timer_pause(timer_group, timer_idx);
            timer_disable_intr(timer_group, timer_idx);
        }
    }
}

// -------------------------------------------------------------------------------------------------
// Public
//

void power_init(const power_Config config) {
    _config = config;

    esp_pm_config_t pm_config = {
        .max_freq_mhz       = _config.max_freq_mhz, // MHz.
        .min_freq_mhz       = _config.min_freq_mhz, // MHz.
        .light_sleep_enable = _config.enable_auto_light_sleep_mode,
    };

    const int error_code = esp_pm_configure(&pm_config);
    log_info(
            "power",
            "init(.enable_auto_light_sleep_mode=%d) = %d",
            _config.enable_auto_light_sleep_mode,
            error_code);

    void _disableUnusedPeripherals();
}

void power_enterLightSleepMode(void) {
    log_info("power", "entering light sleep mode");
    esp_err_t error_code = esp_light_sleep_start();
    log_info("power", "light sleep mode returned with error code: %d", error_code);
}

// CONFIG_IDF_TARGET="esp32c3"

