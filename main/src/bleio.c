#include "bleio.h"

// project
#include "log.h"

// -------------------------------------------------------------------------------------------------
// Forward declarations
//

void       _reportChrAcess(uint16_t conn_handle, uint16_t attr_handle, void* arg);
static int _handleInputChrAccess(
        uint16_t                     conn_handle,
        uint16_t                     attr_handle,
        struct ble_gatt_access_ctxt* ctxt,
        void*                        arg);
static int _handleOutputChrAccess(
        uint16_t                     conn_handle,
        uint16_t                     attr_handle,
        struct ble_gatt_access_ctxt* ctxt,
        void*                        arg);

// -------------------------------------------------------------------------------------------------
// Private: Variables
//

static bleio_Config _config  = { 0 };
static bool         _is_init = false;

static const ble_uuid16_t _input_svc_uuid                = BLE_UUID16_INIT(0x1812); // HID.
static const ble_uuid16_t _input_chr_uuid                = BLE_UUID16_INIT(0x2BC3); // Mute.
static uint16_t           _input_chr_value_handle        = 0;
static uint16_t           _input_chr_conn_handle         = 0;
static bool               _input_chr_conn_handle_is_init = false;
static bool               _input_ind_status              = false;

static const ble_uuid16_t _output_svc_uuid = BLE_UUID16_INIT(0x184D); // Microphone Control Service.
static const ble_uuid16_t _output_chr_uuid = BLE_UUID16_INIT(0x2BC3); // Mute.
static uint16_t           _output_chr_value_handle        = 0;
static uint16_t           _output_chr_conn_handle         = 0;
static bool               _output_chr_conn_handle_is_init = false;
static bool               _output_ind_status              = false;

static const struct ble_gatt_svc_def _gatt_services[] = {
    { .type = BLE_GATT_SVC_TYPE_PRIMARY,
        .uuid = &_input_svc_uuid.u,
        .characteristics = (struct ble_gatt_chr_def[]){
            {
                .uuid       = &_input_chr_uuid.u,
                .access_cb  = _handleInputChrAccess,
                .flags      = BLE_GATT_CHR_F_READ | BLE_GATT_CHR_F_INDICATE,
                .val_handle = &_input_chr_value_handle },
            { 0 } // No more characteristics in this service.
        }
    },
    { .type = BLE_GATT_SVC_TYPE_PRIMARY,
      .uuid = &_output_svc_uuid.u,
      .characteristics = (struct ble_gatt_chr_def[]){
            {
                .uuid       = &_output_chr_uuid.u,
                .access_cb  = _handleOutputChrAccess,
                .flags      = BLE_GATT_CHR_F_READ | BLE_GATT_CHR_F_WRITE | BLE_GATT_CHR_F_INDICATE,
                .val_handle = &_output_chr_value_handle },
            { 0 } // No more characteristics in this service.
        }
    },
    { 0 }  // No more services
};

static void _sendInputIndication(void) {
    const bool must_send_indication = _input_chr_conn_handle_is_init && _input_ind_status;
    if (must_send_indication) {
        ble_gatts_indicate(_input_chr_conn_handle, _input_chr_value_handle);
        //log_debug("gatt", "input indication sent!");
    }
}

static void _sendOutputIndication(void) {
    const bool must_send_indication = _output_chr_conn_handle_is_init && _output_ind_status;
    if (must_send_indication) {
        ble_gatts_indicate(_output_chr_conn_handle, _output_chr_value_handle);
        //log_debug("gatt", "output indication sent!");
    }
}

// -------------------------------------------------------------------------------------------------
// Private: Methods
//

void _reportChrAcess(uint16_t conn_handle, uint16_t attr_handle, void* arg) {
    if (conn_handle != BLE_HS_CONN_HANDLE_NONE) {
        log_info(
                "gatt",
                "characteristic access; conn_handle=%d attr_handle=%d",
                conn_handle,
                attr_handle);
    } else {
        log_debug("gatt", "characteristic accessed by nimble stack; attr_handle=%d", attr_handle);
    }
}

static int _handleInputChrAccess(
        uint16_t                     conn_handle,
        uint16_t                     attr_handle,
        struct ble_gatt_access_ctxt* ctxt,
        void*                        arg) {
    _reportChrAcess(conn_handle, attr_handle, arg);

    switch (ctxt->op) {
        case BLE_GATT_ACCESS_OP_READ_CHR: // Read characteristic event
            log_debug("gatt", "_handleInputChrAccess: read event");

            // Process according to handle
            if (attr_handle == _input_chr_value_handle) {
                const bool value = _config.callback_get_intput();
                const int  rc    = os_mbuf_append(ctxt->om, &value, sizeof(value));
                return rc == 0 ? 0 : BLE_ATT_ERR_INSUFFICIENT_RES;

            } else {
                log_error("gatt", "_handleInputChrAccess: read unknown handle %d", attr_handle);
                return BLE_ATT_ERR_UNLIKELY;
            }
        default:
            log_error("gatt", "_handleInputChrAccess: unknown operation %d", ctxt->op);
            return BLE_ATT_ERR_UNLIKELY;
    }
}

static int _handleOutputChrAccess(
        uint16_t                     conn_handle,
        uint16_t                     attr_handle,
        struct ble_gatt_access_ctxt* ctxt,
        void*                        arg) {
    _reportChrAcess(conn_handle, attr_handle, arg);
    switch (ctxt->op) {
        case BLE_GATT_ACCESS_OP_READ_CHR: // Read characteristic event
            log_debug("gatt", "_handleInputChrAccess: read event");

            // Process according to handle
            if (attr_handle == _output_chr_value_handle) {
                const bool value = _config.callback_get_output();
                const int  rc    = os_mbuf_append(ctxt->om, &value, sizeof(value));
                return rc == 0 ? 0 : BLE_ATT_ERR_INSUFFICIENT_RES;

            } else {
                log_error("gatt", "_handleInputChrAccess: read unknown handle %d", attr_handle);
                return BLE_ATT_ERR_UNLIKELY;
            }

        case BLE_GATT_ACCESS_OP_WRITE_CHR: // Write characteristic event
            // Process according to handle
            if (attr_handle == _output_chr_value_handle) {
                if (ctxt->om->om_len != 1) {
                    log_error("gatt", "_handleOutputChrAccess: wrong length %d", ctxt->om->om_len);
                    return BLE_ATT_ERR_UNLIKELY;
                }

                const bool desired_output_state = ctxt->om->om_data[0];
                _config.callback_set_output(desired_output_state); // !
                log_debug("gatt", "_handleOutputChrAccess: write %d", desired_output_state);
                return 0;

            } else {
                log_error("gatt", "_handleOutputChrAccess: read unknown handle %d", attr_handle);
                return BLE_ATT_ERR_UNLIKELY;
            }

        default:
            log_error("gatt", "_handleOutputChrAccess: unknown operation %d", ctxt->op);
            return BLE_ATT_ERR_UNLIKELY;
    }
}

// -------------------------------------------------------------------------------------------------
// Public
//

void bleio_init(const bleio_Config config) {
    _config = config;
    assert(_config.callback_get_intput != NULL);
    assert(_config.callback_set_output != NULL);
    assert(_config.callback_get_output != NULL);
    log_info("central", "init(.callback_set_output=%p)", _config.callback_set_output);
    _is_init = true;
    return;
}

bool bleio_isInit(void) { return _is_init; }

const struct ble_gatt_svc_def* bleio_getGattServices(void) {
    assert(_is_init);
    return _gatt_services;
}

void bleio_handleInputChangeEvent(void) {
    _sendInputIndication();
    vTaskDelay(250); // Throttle caller to avoid sending too many indications.
    return;
}

void bleio_handleOutputChangeEvent(void) {
    _sendOutputIndication();
    vTaskDelay(250); // Throttle caller to avoid sending too many indications.
    return;
}

void bleio_handleGattServiceSubscribe(struct ble_gap_event* event) {
    // Check connection handle
    if (event->subscribe.conn_handle != BLE_HS_CONN_HANDLE_NONE) {
        log_info(
                "gatt",
                "subscribe event; conn_handle=%d attr_handle=%d",
                event->subscribe.conn_handle,
                event->subscribe.attr_handle);
    } else {
        log_info("gatt", "subscribe by nimble stack; attr_handle=%d", event->subscribe.attr_handle);
    }

    // Indications
    if (event->subscribe.attr_handle == _input_chr_value_handle) {
        // Update heart rate subscription status
        _input_chr_conn_handle         = event->subscribe.conn_handle;
        _input_chr_conn_handle_is_init = true;
        _input_ind_status              = event->subscribe.cur_indicate;
    }
    if (event->subscribe.attr_handle == _output_chr_value_handle) {
        // Update heart rate subscription status
        _output_chr_conn_handle         = event->subscribe.conn_handle;
        _output_chr_conn_handle_is_init = true;
        _output_ind_status              = event->subscribe.cur_indicate;
    }
}
