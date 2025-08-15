#include "ble.h"
#include "bleio.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "gpio.h"
#include "log.h"
#include "nvs.h"
#include "power.h"
#include "sdkconfig.h"

#define CONFIG_BLINK_PERIOD 1000 // Blink period in milliseconds

void _handleGpioCallback(bool gpio_input_state) {
    log_debug("main", "callback = %s", gpio_input_state == true ? "1" : "0");
    assert(bleio_isInit());
    bleio_handleInputChangeEvent(); // !
}
static void _handleIndication(void* indication) {
    if (indication == NULL) {
        log_error("central", "Received NULL indication");
        return;
    }
    const uint8_t data = *(const uint8_t*)indication;
    log_info("central", "Received indication with data: %d", data);
}

static const enum {
    BLE_CENTRAL,
    BLE_PERIPHERAL,
} _role = BLE_CENTRAL;

void app_main(void) {
    // Initialization
    log_init((log_Config){ .enable = true }); // ? DISABLE TO CONSERVE POWER
    gpio_init((gpio_Config){ .input_pin = 9, .output_pin = 8 });
    power_init((power_Config){ .max_freq_mhz                 = POWER_ESP32C3_80MHZ,
                               .min_freq_mhz                 = POWER_ESP32C3_40MHZ,
                               .enable_auto_light_sleep_mode = true });
    nvs_init(); // Non volatile storage, needed by BLE/NimBLE stack.
    ble_init((ble_Config){ .device_name = "ESP32-2",
                           .mac_address = { 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 },
                           .tx_power    = ble_TX_POWER_MIN });

    bleio_init((bleio_Config){ .callback_get_intput = gpio_getInput,
                               .callback_set_output = gpio_setOutput,
                               .callback_get_output = gpio_getOutput });

    // Register Callbacks
    gpio_registerCallback(_handleGpioCallback);

    // Run
    switch (_role) {
        case BLE_PERIPHERAL:
            ble_startAdvertising((ble_AdvertisingConfig){
                    .p_gatt_services               = bleio_getGattServices(),
                    .handle_gatt_service_register  = NULL,
                    .handle_gatt_service_subscribe = bleio_handleGattServiceSubscribe,
            });
            break;
        case BLE_CENTRAL:
            ble_startScanning((ble_ScanningConfig){ .target_mac_address
                                                    = { 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 },
                                                    .target_device_name  = "ESP32-2",
                                                    .target_service_uuid = 0 });
            break;
        default:
            assert(false);
            break;
    }

    // Main thread loop.
    while (true) {
        // Wait for connection.
        if (!ble_isConnected()) {
            log_debug("main", "Waiting for connection...");
            vTaskDelay(1000 / portTICK_PERIOD_MS);
            continue;
        }
        log_info("main", "Connected, running main loop...");

        ble_subscribeToIndication(
                BLE_UUID16_DECLARE(0x1812), // HID service UUID
                BLE_UUID16_DECLARE(0x2BC3), // Mute characteristic UUID
                _handleIndication);         // Indication handler

        while (1) {
            vTaskDelay(CONFIG_BLINK_PERIOD / portTICK_PERIOD_MS);
        }
    }
}

//!me falta sacar la logica a bleio_central y bleio_peripheral aqui en main. Y que en uno intente conectarse (y recuperar conexión) CONFIG_SPI_FLASH_YIELD_DURING_ERASEcruzar los GPIO. Listo, he terminado
//!Luego poner modo ahorro energia