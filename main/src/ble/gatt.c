#include "ble/gatt.h"

// STD
#include <string.h>

// IDF
#include "host/ble_gap.h"

// Project
#include "log.h"

// -------------------------------------------------------------------------------------------------
// Private: Variables
//

static ble_gatt_Config _config = { 0 };

// -------------------------------------------------------------------------------------------------
// Public
//

ble_ErrorCode ble_gatt_init(const ble_gatt_Config config) {
    memcpy(&_config, &config, sizeof(ble_gatt_Config));

    if (_config.p_gatt_services != NULL) {
        int error;
        if ((error = ble_gatts_count_cfg(config.p_gatt_services)) != 0) {
            log_error("ble", "failed to count GATT services, error code: %d", error);
            return ble_gatt_ERROR_INIT_UPDATE_COUNTER;
        }

        if ((error = ble_gatts_add_svcs(config.p_gatt_services)) != 0) {
            log_error("ble", "failed to add GATT services, error code: %d", error);
            return ble_gatt_ERROR_INIT_ADD_SERVICES;
        }
    }

    return ble_OK;
}

