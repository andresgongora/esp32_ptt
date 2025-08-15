#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "ble/common.h"
#include "host/ble_hs.h" // for ble_gatt_register_ctxt.

// --------------------------------------------------------------------------------------------------
// Types
//

typedef struct {
    ble_MacAddress   mac_address; ///< { 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 } use the HW MAC.
    ble_DeviceName   device_name; ///< Device name to use, if empty string use "ESP32" as default.
    ble_TxPowerLevel tx_power;    ///< TX power level in dBm. Default is 0 dBm.
} ble_Config;

typedef struct {
    const struct ble_gatt_svc_def* p_gatt_services; ///< GATT services to register.
    void (*handle_gatt_service_register)(struct ble_gatt_register_ctxt* ctxt, void* arg); ///< ???
    void (*handle_gatt_service_subscribe)(
            struct ble_gap_event*); ///< Callback for when a GATT service is subscribed (i.e., the
                                    ///< central wants automatic updates when it changes).
} ble_AdvertisingConfig;

typedef struct {
    ble_MacAddress target_mac_address;  ///< { 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 } = any.
    ble_DeviceName target_device_name;  ///< Device name to use, if empty string  connect to any.
    uint16_t       target_service_uuid; ///< Required service UUID to connect to. If 0, ignore.
} ble_ScanningConfig;

// --------------------------------------------------------------------------------------------------
// API
//

ble_ErrorCode ble_init(const ble_Config);
ble_ErrorCode ble_startAdvertising(const ble_AdvertisingConfig);
ble_ErrorCode ble_startScanning(const ble_ScanningConfig);
bool          ble_isConnected(void);
ble_ErrorCode ble_subscribeToIndication(
        const ble_Uuid*           service_uuid_ptr,
        const ble_Uuid*           characteristic_uuid_ptr,
        ble_gap_IndicationHandler handler);

