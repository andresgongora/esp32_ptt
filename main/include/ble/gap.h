#pragma once

#include "ble/common.h"

// IDF
#include "host/ble_gap.h" // for ble_gap_event.

// --------------------------------------------------------------------------------------------------
// API
//

ble_ErrorCode ble_gap_initService(const ble_gap_Config);
ble_ErrorCode ble_gap_advertise(void);
ble_ErrorCode ble_gap_discover(const ble_gap_ConnectionTarget);
bool          ble_gap_isConnected(void);
ble_ErrorCode ble_gap_subscribeToIndication(
        const ble_Uuid*                   service_uuid_ptr,
        const ble_Uuid*                   characteristic_uuid_ptr,
        ble_gap_IndicationHandler handler);

