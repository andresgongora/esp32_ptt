#include "peripheral.h"

// STD
#include <assert.h>
#include <stdbool.h>
#include <string.h>

// IDF
#include "host/util/util.h"           // For ble_hs_util_... stuff.
#include "services/gap/ble_svc_gap.h" // For ble_svc_gap_... stuff.

// Project
#include "./common.h"
#include "./report.h"
#include "log.h"

// -------------------------------------------------------------------------------------------------
// Private: Variables
//

static struct {
    struct ble_hs_adv_fields  adv_fields;
    struct ble_hs_adv_fields  response_fields;
    struct ble_gap_adv_params adv_params;
} _adv_data = { 0 };

// -------------------------------------------------------------------------------------------------
// Private: forward declarations
//

static ble_ErrorCode _initAdvertising(void);
static ble_ErrorCode _startAdvertising(void);

static int _handleAdvertisingEvents(struct ble_gap_event* event, void* arg);
static int _handleAdvertisingEventConnect(struct ble_gap_event* event, void* arg);
static int _handleAdvertisingEvent_disconnect(struct ble_gap_event* event, void* arg);
static int _handleAdvertisingEventConnectionUpdated(struct ble_gap_event* event, void* arg);
static int _handleAdvertisingEventAdvertisingComplete(struct ble_gap_event* event, void* arg);
static int _handleAdvertisingEventNotificationSent(struct ble_gap_event* event, void* arg);
static int _handleAdvertisingEventSubscribe(struct ble_gap_event* event, void* arg);
static int _handleAdvertisingEventMtu(struct ble_gap_event* event, void* arg);

// -------------------------------------------------------------------------------------------------
// Private: Advertising events
//

/// @brief NimBLE stack event handler
///
/// NimBLE applies an event-driven model to keep GAP service going.
/// This is a callback function registered when calling
/// ble_gap_adv_start API and called when a GAP event arrives.
static int _handleAdvertisingEvents(struct ble_gap_event* event, void* arg) {
    assert(arg == NULL); // No optional args expected.

    switch (event->type) {
        case BLE_GAP_EVENT_CONNECT:
            return _handleAdvertisingEventConnect(event, arg);
        case BLE_GAP_EVENT_DISCONNECT:
            return _handleAdvertisingEvent_disconnect(event, arg);
        case BLE_GAP_EVENT_CONN_UPDATE:
            return _handleAdvertisingEventConnectionUpdated(event, arg);
        case BLE_GAP_EVENT_ADV_COMPLETE:
            return _handleAdvertisingEventAdvertisingComplete(event, arg);
        case BLE_GAP_EVENT_NOTIFY_TX:
            return _handleAdvertisingEventNotificationSent(event, arg);
        case BLE_GAP_EVENT_SUBSCRIBE:
            return _handleAdvertisingEventSubscribe(event, arg);
        case BLE_GAP_EVENT_MTU:
            return _handleAdvertisingEventMtu(event, arg);
        default:
            log_debug("ble_gap", "unknown event type: %d", event->type);
            return 0;
    }
}

/// @brief A new connection was established or a connection attempt failed.
static int _handleAdvertisingEventConnect(struct ble_gap_event* event, void* arg) {
    int                      rc = 0;
    struct ble_gap_conn_desc desc;

    log_debug(
            "ble_gap",
            "connection %s; status=%d",
            event->connect.status == 0 ? "established" : "failed",
            event->connect.status);

    // Connection succeeded
    if (event->connect.status == 0) {
        // Check connection handle and print it
        if ((rc = ble_gap_conn_find(event->connect.conn_handle, &desc)) != 0) {
            log_error("ble_gap", "failed to find connection by handle, error code: %d", rc);
            return rc;
        }
        report_logConnectionDescriptor(&desc);

        // Update connection parameters
        struct ble_gap_upd_params params = { .itvl_min            = desc.conn_itvl,
                                             .itvl_max            = desc.conn_itvl,
                                             .latency             = 3,
                                             .supervision_timeout = desc.supervision_timeout };
        if ((rc = ble_gap_update_params(event->connect.conn_handle, &params)) != 0) {
            log_error("ble_gap", "failed to update connection parameters, error code: %d", rc);
            return rc;
        }
    }
    // Connection failed, restart advertising
    else {
        _startAdvertising();
    }

    return rc;
}

/// @brief A connection was terminated
static int _handleAdvertisingEvent_disconnect(struct ble_gap_event* event, void* arg) {
    log_info("ble_gap", "disconnected from peer; reason=%d", event->disconnect.reason);
    _startAdvertising();
    return 0;
}

/// @brief Connection parameters were updated
static int _handleAdvertisingEventConnectionUpdated(struct ble_gap_event* event, void* arg) {
    int                      rc = 0;
    struct ble_gap_conn_desc desc;

    // The central has updated the connection parameters.
    log_info("ble_gap", "connection updated; status=%d", event->conn_update.status);

    if ((rc = ble_gap_conn_find(event->conn_update.conn_handle, &desc)) != 0) {
        log_error("ble_gap", "failed to find connection by handle, error code: %d", rc);
        return rc;
    }

    report_logConnectionDescriptor(&desc);
    return rc;
}

/// @brief Advertising completed
static int _handleAdvertisingEventAdvertisingComplete(struct ble_gap_event* event, void* arg) {
    // Advertising completed, restart advertising
    log_info("ble_gap", "advertise complete; reason=%d", event->adv_complete.reason);
    _startAdvertising();
    return 0;
}

static int _handleAdvertisingEventNotificationSent(struct ble_gap_event* event, void* arg) {
    if ((event->notify_tx.status != 0) && (event->notify_tx.status != BLE_HS_EDONE)) {
        // Print notification info on error
        log_info(
                "ble_gap",
                "notify event; conn_handle=%d attr_handle=%d status=%d is_indication=%d",
                event->notify_tx.conn_handle,
                event->notify_tx.attr_handle,
                event->notify_tx.status,
                event->notify_tx.indication);
    }
    return 0;
}

static int _handleAdvertisingEventSubscribe(struct ble_gap_event* event, void* arg) {
    // Print subscription info to log
    log_info(
            "ble_gap",
            "subscribe event; conn_handle=%d attr_handle=%d "
            "reason=%d prevn=%d curn=%d previ=%d curi=%d",
            event->subscribe.conn_handle,
            event->subscribe.attr_handle,
            event->subscribe.reason,
            event->subscribe.prev_notify,
            event->subscribe.cur_notify,
            event->subscribe.prev_indicate,
            event->subscribe.cur_indicate);

    // GATT subscribe event callback
    gap_common_handleGattServiceSubsribeEvent(event); // Callback.
    return 0;
}

static int _handleAdvertisingEventMtu(struct ble_gap_event* event, void* arg) {
    // Print MTU update info to log
    log_info(
            "ble_gap",
            "mtu update event; conn_handle=%d cid=%d mtu=%d",
            event->mtu.conn_handle,
            event->mtu.channel_id,
            event->mtu.value);
    return 0;
}

// -------------------------------------------------------------------------------------------------
// Private: Advertising
//

static ble_ErrorCode _initAdvertising(void) {
    // Set advertising flags
    _adv_data.adv_fields.flags = BLE_HS_ADV_F_DISC_GEN | BLE_HS_ADV_F_BREDR_UNSUP;

    // Set device name
    _adv_data.adv_fields.name             = (uint8_t*)gap_common_getDeviceNamePtr();
    _adv_data.adv_fields.name_len         = strlen(*gap_common_getDeviceNamePtr());
    _adv_data.adv_fields.name_is_complete = 1;

    // Set device tx power
    _adv_data.adv_fields.tx_pwr_lvl            = BLE_HS_ADV_TX_PWR_LVL_AUTO;
    _adv_data.adv_fields.tx_pwr_lvl_is_present = 1;

    // Set device appearance
    _adv_data.adv_fields.appearance            = 0x0200;
    _adv_data.adv_fields.appearance_is_present = 1;

    // Set device LE role
    _adv_data.adv_fields.le_role            = 0x00;
    _adv_data.adv_fields.le_role_is_present = 1;

    // Set device address
    _adv_data.response_fields.device_addr            = *gap_common_getMacAddressPtr();
    _adv_data.response_fields.device_addr_type       = gap_common_getMacAddressType();
    _adv_data.response_fields.device_addr_is_present = 1;

    // Set advertising interval
    _adv_data.response_fields.adv_itvl            = BLE_GAP_ADV_ITVL_MS(1000);
    _adv_data.response_fields.adv_itvl_is_present = 1;

    // Set non-connectable and general discoverable mode to be a beacon
    _adv_data.adv_params.conn_mode = BLE_GAP_CONN_MODE_UND;
    _adv_data.adv_params.disc_mode = BLE_GAP_DISC_MODE_GEN;

    // Set advertising interval
    _adv_data.adv_params.itvl_min = BLE_GAP_ADV_ITVL_MS(1000);
    _adv_data.adv_params.itvl_max = BLE_GAP_ADV_ITVL_MS(1020);

    return ble_OK;
}

static ble_ErrorCode _startAdvertising(void) {
    // Set advertiement fields
    if (ble_gap_adv_set_fields(&_adv_data.adv_fields) != 0) {
        log_error("ble_gap", "failed to set advertising data");
        return ble_gap_ERROR_SET_ADVERTISING_DATA;
    }

    // Set scan response fields
    if (ble_gap_adv_rsp_set_fields(&_adv_data.response_fields) != 0) {
        log_error("ble_gap", "failed to set scan response data");
        return ble_gap_ERROR_SET_SCAN_RESPONSE_DATA;
    }

    // Start advertising
    if (ble_gap_adv_start(
                gap_common_getMacAddressType(),
                NULL,
                BLE_HS_FOREVER,
                &_adv_data.adv_params,
                _handleAdvertisingEvents,
                NULL)) {
        log_error("ble_gap", "failed to start advertising");
        return ble_gap_ERROR_START_ADVERTISING;
    }

    log_info("ble_gap", "advertising started!");
    return ble_OK;
}

// -------------------------------------------------------------------------------------------------
// Public
//

ble_ErrorCode ble_gap_peripheral_advertise(void) {
    // clang-format off
    ble_ErrorCode error;
    if ((error = _initAdvertising())   != ble_OK ) return error;
    if ((error = _startAdvertising())  != ble_OK ) return error;
    // clang-format on
    return ble_OK;
}
