#pragma once

// IDF
#include "host/ble_gap.h"             // for ble_gap_event.
#include "host/util/util.h"           // For ble_hs_util_... stuff.
#include "services/gap/ble_svc_gap.h" // For ble_svc_gap_... stuff.

// Project
#include "ble/common.h"

// --------------------------------------------------------------------------------------------------
// API
//

/// @brief Init GAP, can not run until AFTER the whole stack has been initialized.
ble_ErrorCode gap_common_initRuntime(const ble_gap_Config config);

uint8_t               gap_common_getMacAddressType(void);
const ble_MacAddress* gap_common_getMacAddressPtr(void);
const ble_DeviceName* gap_common_getDeviceNamePtr(void);
void                  gap_common_handleGattServiceSubsribeEvent(struct ble_gap_event* event);
