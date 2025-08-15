#pragma once

// Project
#include "ble/common.h"

// IDF
#include "host/ble_gatt.h" // for ble_gatt_register_ctxt.

// --------------------------------------------------------------------------------------------------
// Types
//

typedef struct {
    void (*handle_stack_sync)(void);
    void (*handle_gatt_service_register)(struct ble_gatt_register_ctxt* ctxt, void* arg);
} ble_nimble_Config;

// --------------------------------------------------------------------------------------------------
// API
//

ble_ErrorCode ble_nimble_init(const ble_nimble_Config);
ble_ErrorCode ble_nimble_startHostTask(void);
ble_ErrorCode ble_nimble_stopHostTask(void);

