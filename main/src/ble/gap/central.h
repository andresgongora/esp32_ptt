#pragma once

#include "./common.h"

// --------------------------------------------------------------------------------------------------
// API
//



// --------------------------------------------------------------------------------------------------
// API
//

ble_ErrorCode ble_gap_central_discover(const ble_gap_ConnectionTarget);
bool          ble_gap_central_isConnected(void);
ble_ErrorCode ble_gap_central_Write(
        const ble_Uuid* service_uuid_ptr,
        const ble_Uuid* characteristic_uuid_ptr,
        const uint8_t*  data,
        size_t          data_length);
ble_ErrorCode ble_gap_central_subscribeToIndication(
        const ble_Uuid*                   service_uuid_ptr,
        const ble_Uuid*                   characteristic_uuid_ptr,
        ble_gap_IndicationHandler handler);

