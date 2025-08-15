#pragma once

// STD
#include <stdbool.h>
#include <stdint.h>

// IDF
#include "host/ble_gap.h" // for ble_gap_event.

typedef enum {
    ble_OK = 0,

    ble_nimble_ERROR_CALLBACK_MISSING_HANDLE_STACK_SYNC,
    ble_nimble_ERROR_CALLBACK_MISSING_REGISTER_GATT_SERVICE,
    ble_nimble_ERROR_STACK_INIT,

    ble_gap_ERROR_COPY_ADDRESS,
    ble_gap_ERROR_FIND_CONNECTION_HANDLE,
    ble_gap_ERROR_INFER_ADDRESS,
    ble_gap_ERROR_NO_ADDRESS_SET,
    ble_gap_ERROR_SET_ADVERTISING_DATA,
    ble_gap_ERROR_SET_NAME,
    ble_gap_ERROR_SET_SCAN_RESPONSE_DATA,
    ble_gap_ERROR_START_ADVERTISING,
    ble_gap_ERROR_START_DISCOVERY,

    ble_gatt_ERROR_INIT_ADD_SERVICES,
    ble_gatt_ERROR_INIT_UPDATE_COUNTER,

    ble_gap_central_NO_PEER,
    ble_gap_central_INVALID_PARAMS,
    ble_gap_central_CHARACTERISTIC_NOT_FOUND,
    ble_gap_central_DESCRIPTOR_NOT_FOUND,
    ble_gap_central_INDICATION_SUBSCRIBE_FAILED,
} ble_ErrorCode;

typedef enum {
    ble_TX_POWER_MAX,
    ble_TX_POWER_HIGH,
    ble_TX_POWER_MID,
    ble_TX_POWER_LOW,
    ble_TX_POWER_MIN,
} ble_TxPowerLevel;

typedef uint8_t ble_MacAddress[6];
typedef char    ble_DeviceName[32];
typedef ble_uuid_t ble_Uuid; // Use with macro BLE_UUID16_DECLARE(···).

typedef struct {
    ble_MacAddress mac_address;
    ble_DeviceName device_name;
    void (*handle_gatt_service_subscribe)(struct ble_gap_event*);
} ble_gap_Config;

typedef struct {
    ble_MacAddress mac_address; ///< { 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 } to connect to any.
    ble_DeviceName device_name; ///< Device name to use, if empty string  connect to any.
    uint16_t       required_service_uuid; ///< Required service UUID to connect to. If 0, ignore.
} ble_gap_ConnectionTarget;

typedef void (*ble_gap_IndicationHandler)(void*);

typedef struct {
    ble_Uuid service_uuid; ///< Service UUID to subscribe to.
    ble_Uuid characteristic_uuid; ///< Characteristic UUID to subscribe to.
    ble_gap_IndicationHandler handler; ///< Handler to call when an indication is received.
} ble_gap_IndicationSubscription;

typedef ble_gap_IndicationSubscription ble_gap_IndicationSubscriptions[10];