#include "./central.h"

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
#include "nimble_central_utils/esp_central.h"

// -------------------------------------------------------------------------------------------------
// Private: Variables
//

static ble_gap_ConnectionTarget _target = { 0 };
static const struct peer*       _peer   = NULL;

static struct {
    struct ble_gap_disc_params params;
} _discovery_data = { 0 };

static struct {
    uint16_t                  attr_handle;
    ble_gap_IndicationHandler handler;
} _indication_handlers[10] = { 0 };

static void (*_connection_handler)(void) = NULL;

// -------------------------------------------------------------------------------------------------
// Private: forward declarations
//

static ble_ErrorCode _initDiscovery(void);
static ble_ErrorCode _startDiscovery(void);

static int _handleCentralEvents(struct ble_gap_event* event, void* arg);

// -------------------------------------------------------------------------------------------------
// Private: Discovery: Connection
//

static bool _checkIfShouldConnect(const struct ble_gap_disc_desc* disc) {
    // The device has to be advertising connectability.
    if (disc->event_type != BLE_HCI_ADV_RPT_EVTYPE_ADV_IND
        && disc->event_type != BLE_HCI_ADV_RPT_EVTYPE_DIR_IND) {
        return false;
    }

    // Parse advertising fields.
    struct ble_hs_adv_fields fields;
    const int                rc = ble_hs_adv_parse_fields(&fields, disc->data, disc->length_data);
    if (rc != 0) {
        return false;
    }

    // If _target.mac_address is not { 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 }, check if target
    // address matches. If a MAC address was provided and it does not match, then skip this device.
    if (memcmp(_target.mac_address, (uint8_t[6]){ 0 }, sizeof(ble_MacAddress)) != 0
        && memcmp(_target.mac_address, disc->addr.val, sizeof(ble_MacAddress)) != 0) {
        return false;
    }

    // If _target.device_name is not empty, check if target name matches. If a device name was
    // provided and it does not match, then skip this device.
    if (strlen(_target.device_name) > 0) {
        if (fields.name == NULL) {
            return false; // No name found in advertisement data.
        }

        // Extract name from advertisement data.
        char buffer[32] = { 0 };
        assert(fields.name_len < sizeof(buffer) - 1);
        memcpy(buffer, fields.name, fields.name_len);
        buffer[fields.name_len] = '\0';

        // Check if name matches.
        if (strncmp(_target.device_name, buffer, strlen(_target.device_name)) != 0) {
            return false; // Name does not match.
        }
    }

    // If -target.required_service_uuid is not 0, check if target service UUID matches. If a service
    // UUID was provided and it does not match, then skip this device. Otherwise continue checks.
    if (_target.required_service_uuid != 0) {
        bool service_uuid_found = false;
        for (int i = 0; i < fields.num_uuids16; i++) {
            if (ble_uuid_u16(&fields.uuids16[i].u) == _target.required_service_uuid) {
                service_uuid_found = true;
                break;
            }
        }

        if (!service_uuid_found) {
            return false;
        }
    }

    log_warn(
            "ble_gap",
            "Found a match for target with address %s, name %s, and service UUID %d",
            report_convertAddressToStr(disc->addr.val),
            _target.device_name,
            _target.required_service_uuid);

    return true; // Valid target found!
}

static void _connectToPeer(const struct ble_gap_disc_desc* disc) {
    int rc;
    log_info(
            "ble_gap",
            "Connecting to %s",
            report_convertAddressToStr(((struct ble_gap_disc_desc*)disc)->addr.val));

    // Scanning must be stopped before a connection can be initiated.
    rc = ble_gap_disc_cancel();
    if (rc != 0) {
        log_info(
                "ble_gap",
                "Failed to cancel scan; rc=%d; "
                "This is expected if the scan was already cancelled.",
                rc);
        return;
    }

    // Try to connect the the advertiser. Allow 30 seconds (30000 ms) for timeout.
    ble_addr_t* addr = &((struct ble_gap_disc_desc*)disc)->addr;
    rc               = ble_gap_connect(
            gap_common_getMacAddressType(),
            addr,
            30000,
            NULL,
            _handleCentralEvents,
            NULL);
    if (rc != 0) {
        log_error(
                "ble_gap",
                "Error: Failed to connect to device; addr_type=%d addr=%s; rc=%d",
                addr->type,
                report_convertAddressToStr(addr->val),
                rc);
        return;
    }
}

// -------------------------------------------------------------------------------------------------
// Private: Indications
//

static const ble_gap_IndicationHandler _findIndicationHandler(const uint16_t attr_handle) {
    const uint8_t num_params = sizeof(_indication_handlers) / sizeof(_indication_handlers[0]);
    for (int i = 0; i < num_params; i++) {
        if (_indication_handlers[i].attr_handle == attr_handle) {
            return _indication_handlers[i].handler;
        }
    }
    return NULL;
}

static ble_ErrorCode _addIndicationHandler(
        const uint16_t            attr_handle,
        ble_gap_IndicationHandler handler) {
    assert(attr_handle != 0);
    assert(handler != NULL);

    // Search for next empty slot in the indication subscribers array. If found, store the handler.
    const uint8_t num_params = sizeof(_indication_handlers) / sizeof(_indication_handlers[0]);
    for (int i = 0; i < num_params; i++) {
        if (_indication_handlers[i].handler == NULL) {
            _indication_handlers[i].attr_handle = attr_handle;
            _indication_handlers[i].handler     = handler;
            return ble_OK;
        }
    }
    return ble_gap_central_INDICATION_SUBSCRIBE_FAILED;
}

static int _handleIndication(struct ble_gap_event* event, void* arg) {
    if (event->type == BLE_GAP_EVENT_NOTIFY_RX) {
        log_info(
                "central",
                "Notification from handle 0x%04x, length %d",
                event->notify_rx.attr_handle,
                event->notify_rx.om->om_len);

        const ble_gap_IndicationHandler handler
                = _findIndicationHandler(event->notify_rx.attr_handle);
        if (handler != NULL) {
            handler(event->notify_rx.om->om_data);
        } else {
            log_warn("central", "No handler found for attr %d", event->notify_rx.attr_handle);
        }
    }
    return 0;
}

static int _handleWriteComplete(
        uint16_t                     conn_handle,
        const struct ble_gatt_error* error,
        struct ble_gatt_attr*        attr,
        void*                        arg) {
    log_info(
            "ble_gap",
            "Write alert level char completed; status=%d conn_handle=%d",
            error->status,
            conn_handle);

    return 0;
}

// -------------------------------------------------------------------------------------------------
// Private: Callbacks
//

/// @brief Called when service discovery of the specified peer has completed.
static void _handlePeerDiscoveryComplete(const struct peer* peer, int status, void* arg) {
    if (status != 0) {
        log_error(
                "ble_gap",
                "Error: Service discovery failed; status=%d conn_handle=%d. Terminating connection",
                status,
                peer->conn_handle);
        ble_gap_terminate(peer->conn_handle, BLE_ERR_REM_USER_CONN_TERM);
        return;
    }

    // Service discovery has completed successfully.  Now we have a complete
    // list of services, characteristics, and descriptors that the peer supports.
    log_info("ble_gap", "Service discovery complete; conn_handle=%d", peer->conn_handle);
    _peer = peer; // Store the peer for later use.
    return;
}

// -------------------------------------------------------------------------------------------------
// Private: Discovery events
//

/// @brief Discovery event handler, found a device.
static int _handleDiscoveryEventDiscovery(struct ble_gap_event* event, void* arg) {
    log_debug("ble_gap", "_handleDiscoveryEventDiscovery");
    report_logScanEvent(event);

    if (_checkIfShouldConnect(&event->disc)) {
        _connectToPeer(&event->disc);
    }

    return 0;
}

/// @brief A new connection was established or a connection attempt failed.
static int _handleDiscoveryEventLinkEstablished(struct ble_gap_event* event, void* arg) {
    if (event->connect.status == 0) {
        log_info("ble_gap", "Connection established");
        int rc = 0;

        // Log connection descriptor
        struct ble_gap_conn_desc desc;
        rc = ble_gap_conn_find(event->connect.conn_handle, &desc);
        assert(rc == 0);
        report_logConnectionDescriptor(&desc);

        // Store connection descriptor
        assert(peer_add(event->link_estab.conn_handle) == 0);

        // ? Uncomment if encryption is NOT needed.
        // rc = peer_disc_all(event->link_estab.conn_handle, _handlePeerDiscoveryComplete, NULL);
        // return 0;

        // Initiate security - It will perform
        // - Pairing (Exchange keys)
        // - Bonding (Store keys)
        // - Encryption (Enable encryption)
        // - Will invoke event BLE_GAP_EVENT_ENC_CHANGE
        rc = ble_gap_security_initiate(event->connect.conn_handle);
        if (rc != 0) {
            log_error("ble_gap", "Security could not be initiated, rc = %d", rc);
            return ble_gap_terminate(event->connect.conn_handle, BLE_ERR_REM_USER_CONN_TERM);
        } else {
            log_info("ble_gap", "Connection secured");
        }

    } else {
        // Connection attempt failed; resume scanning.
        log_error("ble_gap", "Connection failed; status=%d", event->connect.status);
        _startDiscovery(); // Resume scanning.
    }

    return 0;
}

/// @brief Connection terminated.
static int _handleDiscoveryEventDisconnect(struct ble_gap_event* event, void* arg) {
    // Connection terminated.
    log_info("ble_gap", "disconnect; reason=%d ", event->disconnect.reason);
    report_logConnectionDescriptor(&event->disconnect.conn);

    _peer = NULL;                                    // Forget the peer.
    peer_delete(event->disconnect.conn.conn_handle); // Forget connection.
    _startDiscovery();                               // Restart scanning.
    return 0;
}

/// @brief Discovery completed.
static int _handleDiscoveryEventDiscoveryComplete(struct ble_gap_event* event, void* arg) {
    log_info("ble_gap", "discovery complete; reason=%d", event->disc_complete.reason);
    return 0;
}

/// @brief Encryption has been enabled or disabled for this connection.
static int _handleDiscoveryEventEncryptionChanged(struct ble_gap_event* event, void* arg) {
    log_info("ble_gap", "Encryption change event; status=%d", event->enc_change.status);
    int rc = 0;

    // Log connection (report new encryption status)
    struct ble_gap_conn_desc desc;
    rc = ble_gap_conn_find(event->enc_change.conn_handle, &desc);
    assert(rc == 0);
    report_logConnectionDescriptor(&desc);

    // Discover services for peer.
    rc = peer_disc_all(event->link_estab.conn_handle, _handlePeerDiscoveryComplete, NULL);
    return 0;
}

/// @brief A notification or indication was received.
static int _handleDiscoveryEventNotifyRx(struct ble_gap_event* event, void* arg) {
    if (event->notify_rx.indication) {
        log_info(
                "ble_gap",
                "indication received; conn_handle=%d attr_handle=%d attr_len=%d indication=%d",
                event->notify_rx.conn_handle,
                event->notify_rx.attr_handle,
                OS_MBUF_PKTLEN(event->notify_rx.om),
                event->notify_rx.indication);

        _handleIndication(event, arg);

    } else {
        log_info(
                "ble_gap",
                "notification received; conn_handle=%d attr_handle=%d attr_len=%d",
                event->notify_rx.conn_handle,
                event->notify_rx.attr_handle,
                OS_MBUF_PKTLEN(event->notify_rx.om));
        // Attribute data is contained in event->notify_rx.om. Use
        //`os_mbuf_copydata` to copy the data received in notification mbuf
    }

    return 0;
}

/// @brief MTU size was updated.
static int _handleDiscoveryEventUpdateMtu(struct ble_gap_event* event, void* arg) {
    log_info(
            "ble_gap",
            "mtu update event; conn_handle=%d cid=%d mtu=%d",
            event->mtu.conn_handle,
            event->mtu.channel_id,
            event->mtu.value);
    return 0;
}

/// @brief A repeat pairing event was received.
///
/// We already have a bond with the peer, but it is attempting to
/// establish a new secure link. This app sacrifices security for
/// convenience: just throw away the old bond and accept the new link.
///
static int _handleDiscoveryEventRepeatPairing(struct ble_gap_event* event, void* arg) {
    log_info("ble_gap", "repeat pairing event");

    return 0; //! Skip for now
    //      struct ble_gap_conn_desc desc;
    //      struct ble_hs_adv_fields fields;
    //     // Delete the old bond.
    //     int rc = ble_gap_conn_find(event->repeat_pairing.conn_handle, &desc);
    //     assert(rc == 0);
    //     ble_store_util_delete_peer(&desc.peer_id_addr);
    //     // Return BLE_GAP_REPEAT_PAIRING_RETRY to indicate that the host should
    //     // continue with the pairing operation.
    //     return BLE_GAP_REPEAT_PAIRING_RETRY;
}

static int _handleCentralEvents(struct ble_gap_event* event, void* arg) {
    assert(arg == NULL); // No optional args expected.
    log_debug("ble_gap", "_handleCentralEvents: %d", event->type);

    switch (event->type) {
        case BLE_GAP_EVENT_DISC:
            return _handleDiscoveryEventDiscovery(event, arg);
        case BLE_GAP_EVENT_LINK_ESTAB:
            return _handleDiscoveryEventLinkEstablished(event, arg);
        case BLE_GAP_EVENT_DISCONNECT:
            return _handleDiscoveryEventDisconnect(event, arg);
        case BLE_GAP_EVENT_DISC_COMPLETE:
            return _handleDiscoveryEventDiscoveryComplete(event, arg);
        case BLE_GAP_EVENT_ENC_CHANGE:
            return _handleDiscoveryEventEncryptionChanged(event, arg);
        case BLE_GAP_EVENT_NOTIFY_RX:
            return _handleDiscoveryEventNotifyRx(event, arg);
        case BLE_GAP_EVENT_MTU:
            return _handleDiscoveryEventUpdateMtu(event, arg);
        case BLE_GAP_EVENT_REPEAT_PAIRING:
            return _handleDiscoveryEventRepeatPairing(event, arg);
        default:
            log_debug("ble_gap", "Unknown event type: %d", event->type);
            return 0;
    }
}

// -------------------------------------------------------------------------------------------------
// Private: Init Discovery
//

static ble_ErrorCode _initDiscovery(void) {
    _discovery_data.params.filter_duplicates = 1; // Filter repeated advs from same device.
    _discovery_data.params.passive           = 1; // Passive scanning, don't send followup requests.
    _discovery_data.params.itvl   = 0; // BLE_GAP_SCAN_ITVL_MS(900); // 1000 ms interval //!!!!!
    _discovery_data.params.window = 0; // Default window.
    _discovery_data.params.filter_policy = 0; // Default filter policy.
    _discovery_data.params.limited       = 0; // General discovery.

    // Initialize data structures to track connected peers.
    const int rc = peer_init(MYNEWT_VAL(BLE_MAX_CONNECTIONS), 64, 64, 64);
    assert(rc == 0);

    return ble_OK;
}

static ble_ErrorCode _startDiscovery(void) {
    // Start discovery
    if (ble_gap_disc(
                gap_common_getMacAddressType(),
                BLE_HS_FOREVER,
                &_discovery_data.params,
                _handleCentralEvents,
                NULL)) {
        log_error("ble_gap", "failed to start discovery");
        return ble_gap_ERROR_START_DISCOVERY;
    }

    log_info("ble_gap", "discovery started!");
    return ble_OK;
}

// --------------------------------------------------------------------------------------------------
// API
//

ble_ErrorCode ble_gap_central_discover(const ble_gap_ConnectionTarget target) {
    memcpy(&_target, &target, sizeof(ble_gap_ConnectionTarget));
    _connection_handler = NULL; //! connection_handler;

    // clang-format off
    ble_ErrorCode error;
    if ((error = _initDiscovery())  != ble_OK ) return error;
    if ((error = _startDiscovery()) != ble_OK ) return error;
    // clang-format on
    return ble_OK;
}

bool ble_gap_central_isConnected(void) { return _peer != NULL; }

ble_ErrorCode ble_gap_central_Write(
        const ble_Uuid* service_uuid_ptr,
        const ble_Uuid* characteristic_uuid_ptr,
        const uint8_t*  data,
        size_t          data_length) {
    if (_peer == NULL) {
        log_error("ble_gap", "No peer connected!");
        return ble_gap_central_NO_PEER;
    }
    if (data == NULL || data_length == 0) {
        log_error("ble_gap", "Data to write is NULL or empty!");
        return ble_gap_central_INVALID_PARAMS;
    }

    const struct peer_chr* chr
            = peer_chr_find_uuid(_peer, service_uuid_ptr, characteristic_uuid_ptr);
    if (!chr) {
        log_error("central", "Characteristic not found!");
        return ble_gap_central_CHARACTERISTIC_NOT_FOUND;
    }

    ble_gattc_write_flat(
            _peer->conn_handle,
            chr->chr.val_handle,
            data,
            data_length,
            _handleWriteComplete,
            NULL);

    return ble_OK;
}

ble_ErrorCode ble_gap_central_subscribeToIndication(
        const ble_Uuid*           service_uuid_ptr,
        const ble_Uuid*           characteristic_uuid_ptr,
        ble_gap_IndicationHandler handler) {
    if (_peer == NULL) {
        log_error("ble_gap", "No peer connected!");
        return ble_gap_central_NO_PEER;
    }
    if (handler == NULL) {
        log_error("ble_gap", "Indication handler is NULL!");
        return ble_gap_central_INVALID_PARAMS;
    }

    const struct peer_dsc* dsc = peer_dsc_find_uuid(
            _peer,
            BLE_UUID16_DECLARE(0x1812),
            BLE_UUID16_DECLARE(0x2BC3),
            BLE_UUID16_DECLARE(0x2902));
    if (!dsc) {
        log_error("central", "Descriptor not found!");
        return ble_gap_central_DESCRIPTOR_NOT_FOUND;
    }

    const uint16_t cccd_val = 0x0002; // 0x0001 = notifications, 0x0002 = indications
    ble_gattc_write_flat(
            _peer->conn_handle,
            dsc->dsc.handle,
            &cccd_val,
            sizeof(cccd_val),
            _handleWriteComplete,
            NULL);

    // Store that we subscribed to this indication to call the approrpriate handler later.
    const uint16_t attr_handle = dsc->dsc.handle - 1; //!!
    return _addIndicationHandler(attr_handle, handler);
}

