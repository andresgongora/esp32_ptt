#include "nvs.h"

#include <assert.h>

#include "log.h"
#include "nvs_flash.h"

// -------------------------------------------------------------------------------------------------
// Private
//

static bool _is_init = false;

// -------------------------------------------------------------------------------------------------
// Public
//

nvs_ErrorCode nvs_init(void) {
    esp_err_t ret = nvs_flash_init();

    // If memory full or new version found, erase and reinitialize
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }

    // Check if NVS flash was initialized successfully
    if (ret != ESP_OK) {
        log_error("ble", "failed to initialize nvs flash, error code: %d ", ret);
        _is_init = false;
        return nvs_ERROR_NOT_INIT;
    }

    // Success
    log_debug("ble", "nvs flash initialized");
    _is_init = true;
    return nvs_OK;
}

bool nvs_isInit(void) { return _is_init; }
