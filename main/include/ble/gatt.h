#pragma once

#include "ble/common.h"

// --------------------------------------------------------------------------------------------------
// Types
//

typedef struct {
    const struct ble_gatt_svc_def* p_gatt_services;
} ble_gatt_Config;

// --------------------------------------------------------------------------------------------------
// API
//

/// @brief Initialize GATT
///
/// 1. Initialize GATT service
/// 2. Update NimBLE host GATT services counter
/// 3. Add GATT services to server
///
ble_ErrorCode ble_gatt_init(const ble_gatt_Config);

