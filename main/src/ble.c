#include "ble.h"

// STD
#include <string.h>

// IDF
#include "esp_bt.h"
#include "esp_err.h"

// Project
#include "ble/gap.h"
#include "ble/gatt.h"
#include "ble/nimble.h"
#include "log.h"

// -------------------------------------------------------------------------------------------------
// Private
//

static enum { _NOT_INIT, _ADVERTISE, _DISCOVERY } _gap_mode = _NOT_INIT;

static ble_Config               _config             = { 0 };
static ble_AdvertisingConfig    _advertising_config = { 0 };
static ble_ScanningConfig       _scanning_config    = { 0 };
static ble_gap_ConnectionTarget _scanning_target    = { 0 };

static void _handle_nimble_to_gap_callback(void) {
    switch (_gap_mode) {
        case _ADVERTISE:
            assert(ble_gap_advertise() == ble_OK);
            break;
        case _DISCOVERY:
            assert(ble_gap_discover(_scanning_target) == ble_OK);
            break;
        default:
            log_error("ble", "nimble to gap callback called without init");
            assert(0); // This should never happen.
            break;
    }
}

void _handleGattServiceRegister(struct ble_gatt_register_ctxt* ctxt, void* arg) {
    char buf[BLE_UUID_STR_LEN];

    switch (ctxt->op) {
        case BLE_GATT_REGISTER_OP_SVC: // Service register event
            log_info(
                    "gatt",
                    "registered service %s with handle=%d",
                    ble_uuid_to_str(ctxt->svc.svc_def->uuid, buf),
                    ctxt->svc.handle);
            break;

        case BLE_GATT_REGISTER_OP_CHR: // Characteristic register event
            log_info(
                    "gatt",
                    "registering characteristic %s with "
                    "def_handle=%d val_handle=%d",
                    ble_uuid_to_str(ctxt->chr.chr_def->uuid, buf),
                    ctxt->chr.def_handle,
                    ctxt->chr.val_handle);
            break;

        case BLE_GATT_REGISTER_OP_DSC: // Descriptor register event
            log_info(
                    "gatt",
                    "registering descriptor %s with handle=%d",
                    ble_uuid_to_str(ctxt->dsc.dsc_def->uuid, buf),
                    ctxt->dsc.handle);
            break;

        default:
            assert(0);
            break;
    }
}

void _handleGattServiceSubscribe(struct ble_gap_event* event) {
    log_info("gatt", "subscribe by nimble stack; attr_handle=%d", event->subscribe.attr_handle);
}

void _setBleTxPower(ble_TxPowerLevel tx_power) {
    log_info("ble_gap", "Try to set BLE TX power to: %d", tx_power);

    esp_power_level_t esp_tx_power = ESP_PWR_LVL_N0; // Default to 0 dBm
    switch (tx_power) {
        case ble_TX_POWER_MAX:
            esp_tx_power = ESP_PWR_LVL_P9; // +9 dBm
            break;
        case ble_TX_POWER_HIGH:
            esp_tx_power = ESP_PWR_LVL_P6; // +6 dBm
            break;
        case ble_TX_POWER_MID:
            esp_tx_power = ESP_PWR_LVL_N0; // 0 dBm
            break;
        case ble_TX_POWER_LOW:
            esp_tx_power = ESP_PWR_LVL_N6; // -6 dBm
            break;
        case ble_TX_POWER_MIN:
            esp_tx_power = ESP_PWR_LVL_N12; // -12 dBm
            break;
        default:
            log_error("ble_gap", "Invalid TX power level: %d", tx_power);
            return;
    }

    esp_err_t err;
    if ((err = esp_ble_tx_power_set(ESP_BLE_PWR_TYPE_DEFAULT, esp_tx_power)) != ESP_OK) {
        log_error("ble_gap", "Failed to set BLE TX power default: %s\n", esp_err_to_name(err));
    }
    if ((err = esp_ble_tx_power_set(ESP_BLE_PWR_TYPE_ADV, esp_tx_power)) != ESP_OK) {
        log_error("ble_gap", "Failed to set BLE TX power adv: %s\n", esp_err_to_name(err));
    }
    if ((err = esp_ble_tx_power_set(ESP_BLE_PWR_TYPE_SCAN, esp_tx_power)) != ESP_OK) {
        log_error("ble_gap", "Failed to set BLE TX power scan: %s\n", esp_err_to_name(err));
    }
}

ble_ErrorCode _run_delayed_init_() {
    ble_ErrorCode error;

    // Optional callbacks
    if (_advertising_config.handle_gatt_service_register == NULL) {
        _advertising_config.handle_gatt_service_register = _handleGattServiceRegister;
    }
    if (_advertising_config.handle_gatt_service_subscribe == NULL) {
        _advertising_config.handle_gatt_service_subscribe = _handleGattServiceSubscribe;
    }

    // Prepare scanning target data, if any (only relevant for discovery mode).
    memcpy(_scanning_target.mac_address,
           _scanning_config.target_mac_address,
           sizeof(ble_MacAddress));
    memcpy(_scanning_target.device_name,
           _scanning_config.target_device_name,
           sizeof(ble_DeviceName));
    _scanning_target.required_service_uuid = _scanning_config.target_service_uuid;

    // NimBLE stack config
    ble_nimble_Config nimble_config = {
        .handle_stack_sync = _handle_nimble_to_gap_callback, // Connect GAP-NimBLE stack.
        .handle_gatt_service_register
        = _advertising_config.handle_gatt_service_register, // Connect GATT-NimBLE.
    };

    // GAP service config
    ble_gap_Config gap_config = {
        .mac_address = { 0 },
        .device_name = { 0 },
        .handle_gatt_service_subscribe
        = _advertising_config.handle_gatt_service_subscribe, // Connect GATT-GAP.
    };
    memcpy(gap_config.mac_address, _config.mac_address, sizeof(ble_MacAddress));
    memcpy(gap_config.device_name, _config.device_name, sizeof(ble_DeviceName));

    // GATT service config
    ble_gatt_Config gatt_config = {
        .p_gatt_services = _advertising_config.p_gatt_services,
    };

    // Init
    //* I'm not sure how NimBLE stack works, but the order in which I start the following
    //* is important. For instance, GAP needs the NimBLE stack to be present, and at the same
    //* time, the nimble host may not start before GAP is fully setup because it must invoke
    //* the GAP service callbacks.
    // clang-format off
    if ((error = ble_nimble_init(nimble_config))    != ble_OK) return error;
    if ((error = ble_gap_initService(gap_config))   != ble_OK) return error;
    if ((error = ble_gatt_init(gatt_config))        != ble_OK) return error;
    // clang-format on

    // Set TX power
    _setBleTxPower(_config.tx_power);

    log_info("ble", "BLE completely initialized");
    return ble_OK;
}

// -------------------------------------------------------------------------------------------------
// Public
//

ble_ErrorCode ble_init(const ble_Config config) {
    memcpy(&_config, &config, sizeof(ble_Config));
    return ble_OK;
}

ble_ErrorCode ble_startAdvertising(const ble_AdvertisingConfig advertising_config) {
    memcpy(&_advertising_config, &advertising_config, sizeof(ble_AdvertisingConfig));

    _gap_mode = _ADVERTISE;

    // clang-format off
    ble_ErrorCode error;
    if ((error = _run_delayed_init_())        != ble_OK) return error;
    if ((error =  ble_nimble_startHostTask()) != ble_OK) return error;
    // clang-format on

    return ble_OK;
}

ble_ErrorCode ble_startScanning(const ble_ScanningConfig scanning_config) {
    memcpy(&_scanning_config, &scanning_config, sizeof(ble_ScanningConfig));

    _gap_mode = _DISCOVERY;

    // clang-format off
    ble_ErrorCode error;
    if ((error = _run_delayed_init_())        != ble_OK) return error;
    if ((error =  ble_nimble_startHostTask()) != ble_OK) return error;
    // clang-format on

    return ble_OK;
}

bool ble_isConnected(void) { return ble_gap_isConnected(); }

ble_ErrorCode ble_subscribeToIndication(
        const ble_Uuid*           service_uuid_ptr,
        const ble_Uuid*           characteristic_uuid_ptr,
        ble_gap_IndicationHandler handler) {

    return ble_gap_subscribeToIndication(
            service_uuid_ptr,
            characteristic_uuid_ptr,
            handler);
}
