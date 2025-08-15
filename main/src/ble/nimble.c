#include "ble/nimble.h"

// STD
#include <assert.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

// IDF
#include "host/ble_gap.h"
#include "host/ble_hs.h"
#include "host/ble_uuid.h"
#include "host/util/util.h"
#include "nimble/ble.h"
#include "nimble/nimble_port.h"
#include "nimble/nimble_port_freertos.h"
#include "services/gap/ble_svc_gap.h"

// Project
#include "log.h"
#include "nvs.h"

// Forward declare, not sure where this lives. Needed for `nimble_host_config_init()`.
void ble_store_config_init(void);

// -------------------------------------------------------------------------------------------------
// Private: Variables
//

static ble_nimble_Config _config = { 0 };

// -------------------------------------------------------------------------------------------------
// Private: Forward declarations
//

static ble_ErrorCode _init_nimble_stack(void);
static ble_ErrorCode _init_nimble_host_config(void);

static void _nimble_host_task(void* param);
static void _handleStackReset(const int);

// -------------------------------------------------------------------------------------------------
// Private: Init
//

static ble_ErrorCode _init_nimble_stack(void) {
    if (nimble_port_init() != ESP_OK) {
        log_error("ble", "failed to initialize nimble stack");
        return ble_nimble_ERROR_STACK_INIT;
    }

    log_debug("ble", "nimble stack initialized");
    return ble_OK;
}

static ble_ErrorCode _init_nimble_host_config(void) {
    // Check callbacks are valid
    if (_config.handle_stack_sync == NULL) {
        log_error("ble", "stack sync callback is not set");
        return ble_nimble_ERROR_CALLBACK_MISSING_HANDLE_STACK_SYNC;
    }
    if (_config.handle_gatt_service_register == NULL) {
        log_error("ble", "gatt service register callback is not set");
        return ble_nimble_ERROR_CALLBACK_MISSING_REGISTER_GATT_SERVICE;
    }

    // Callbacks
    ble_hs_cfg.reset_cb          = _handleStackReset;
    ble_hs_cfg.sync_cb           = _config.handle_stack_sync;
    ble_hs_cfg.gatts_register_cb = _config.handle_gatt_service_register;
    ble_hs_cfg.store_status_cb   = ble_store_util_status_rr; // From example. Links into nimble.

    // Initialize data structures to track connected peers (when acting as a central device).
    // Other than memory consumption, this should not hurt a peripheral device (you want to
    // addvertise instead of scanning).
    // Taken from IDF example.
    //! const int rc = _peer_init(MYNEWT_VAL(BLE_MAX_CONNECTIONS), 64, 64, 64);
    //! assert(rc == 0);

    // Store BLE credentials.
    // Not sure how this is implemented. I need to forward declare this function so that it
    // links correctly - this is directly from the IDF examples, but I still feel like this is
    // a bit of a hack. Googling reveals that this function is in no public header in Nimble.
    // Also, it needs to be called after the stack is initialized to store it (for some reason?).
    assert(nvs_isInit());
    ble_store_config_init();

    return ble_OK;
}

// -------------------------------------------------------------------------------------------------
// Private: Host stack and events
//

static void _nimble_host_task(void* param) {
    log_debug("ble", "nimble host task has been started!");
    nimble_port_run(); // This function won't return until nimble_port_stop() is executed.
    vTaskDelete(NULL); // Clean up at exit.
}

static void _handleStackReset(const int reason) {
    log_info("ble", "nimble stack reset, reset reason: %d", reason);
}

// -------------------------------------------------------------------------------------------------
// Public
//

ble_ErrorCode ble_nimble_init(const ble_nimble_Config config) {
    // NVS must be initialized before nimble stack. I'm unsure what exactly is stored or must be
    // retrieved, but according to the IDF examples it even holds PHY calibration data.
    assert(nvs_isInit());

    _config = config;

    // clang-format off
    ble_ErrorCode error;
    if ((error = _init_nimble_stack())       != ble_OK) return error;
    if ((error = _init_nimble_host_config()) != ble_OK) return error;
    // clang-format on

    return ble_OK;
}

ble_ErrorCode ble_nimble_startHostTask(void) {
    xTaskCreate(_nimble_host_task, "NimBLE Host", 4 * 1024, NULL, 5, NULL);
    return ble_OK;
}

ble_ErrorCode ble_nimble_stopHostTask(void) {
    nimble_port_stop();
    return ble_OK;
}
