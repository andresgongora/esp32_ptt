#include "./common.h"

// STD
#include <stddef.h>
#include <stdint.h>
#include <string.h>

// IDF
#include "host/util/util.h"           // For ble_hs_util_... stuff.
#include "services/gap/ble_svc_gap.h" // For ble_svc_gap_... stuff.

// Project
#include "./report.h"
#include "log.h"

// -------------------------------------------------------------------------------------------------
// Private: Variables
//

static struct {
    uint8_t        mac_address_type;
    ble_MacAddress mac_address;
    ble_DeviceName device_name;
    void (*handle_gatt_service_subscribe)(struct ble_gap_event*);
} _runtime_config = { 0 };

// -------------------------------------------------------------------------------------------------
// Private: Init
//

ble_ErrorCode _initMacAddress(const ble_MacAddress* p_desired_mac_address) {
    int rc = 0;

    // Ensure proper BT identity address is set (random preferred)
    if ((rc = ble_hs_util_ensure_addr(0)) != 0) {
        log_error("ble_gap", "device does not have any available bt address!");
        return ble_gap_ERROR_NO_ADDRESS_SET;
    }

    // Infer BT address type for advertising (no privacy for now)
    if ((rc = ble_hs_id_infer_auto(0, &_runtime_config.mac_address_type)) != 0) {
        log_error("ble_gap", "failed to infer address type, error code: %d", rc);
        return ble_gap_ERROR_INFER_ADDRESS;
    }

    // Get HW MAC address
    ble_MacAddress hw_mac_address = { 0 };
    if ((rc = ble_hs_id_copy_addr(_runtime_config.mac_address_type, hw_mac_address, NULL)) != 0) {
        log_error("ble_gap", "failed to copy device address, error code: %d", rc);
        return ble_gap_ERROR_COPY_ADDRESS;
    }

    // Set desired MAC address. If none given (all 0), use the HW MAC instead.
    const bool is_mac_zero = (memcmp(*p_desired_mac_address, "\0\0\0\0\0\0", 6) == 0);
    if (is_mac_zero) {
        memcpy(_runtime_config.mac_address, hw_mac_address, sizeof(ble_MacAddress));
    } else {
        memcpy(_runtime_config.mac_address, *p_desired_mac_address, sizeof(ble_MacAddress));
    }

    // Report MAC address
    log_info(
            "ble_gap",
            "MAC address set to: %s",
            report_convertAddressToStr(_runtime_config.mac_address));
    return ble_OK;
}

ble_ErrorCode _initDeviceName(const ble_DeviceName* p_desired_device_name) {
    // If provided name is empty, use "ESP32" as default
    const bool           is_name_empty = (*p_desired_device_name[0] == '\0');
    const ble_DeviceName default_name  = "ESP32";

    // Store desired name. Use conveninece functions to paste the name in case it gets cropped
    // or is not suitable. This is a bit a sideroad but it works.
    const int rc = is_name_empty ? ble_svc_gap_device_name_set(default_name)
                                 : ble_svc_gap_device_name_set(*p_desired_device_name);
    if (rc != 0) {
        log_error(
                "ble_gap",
                "failed to set device name to %s, error code: %d",
                *p_desired_device_name,
                rc);
        return ble_gap_ERROR_SET_NAME;
    }

    // Copy name back and report
    const char* parsed_name = ble_svc_gap_device_name();
    memcpy(_runtime_config.device_name, parsed_name, sizeof(ble_DeviceName));
    log_info("ble_gap", "device name set to: %s", _runtime_config.device_name);

    return ble_OK;
}

ble_ErrorCode _initServiceSubscribeCallback(void (*callback)(struct ble_gap_event*)) {
    assert(callback != NULL);
    _runtime_config.handle_gatt_service_subscribe = callback;
    return ble_OK;
}

// -------------------------------------------------------------------------------------------------
// Public API
//

ble_ErrorCode gap_common_initRuntime(const ble_gap_Config config) {
    ble_ErrorCode error;

    // clang-format off
    if ((error = _initMacAddress(&config.mac_address)) != ble_OK ) return error;
    if ((error = _initDeviceName(&config.device_name)) != ble_OK ) return error;
    if ((error = _initServiceSubscribeCallback(config.handle_gatt_service_subscribe)) != ble_OK ) return error;

    log_info("ble_gap", "discovery MAC address set to: %s", report_convertAddressToStr(_runtime_config.mac_address));
    log_info("ble_gap", "discovery device name set to: %s", _runtime_config.device_name);
    // clang-format on

    return error;
}

uint8_t gap_common_getMacAddressType(void) { return _runtime_config.mac_address_type; }
const ble_MacAddress* gap_common_getMacAddressPtr(void) { return &_runtime_config.mac_address; }
const ble_DeviceName* gap_common_getDeviceNamePtr(void) { return &_runtime_config.device_name; }

void gap_common_handleGattServiceSubsribeEvent(struct ble_gap_event* event) {
    _runtime_config.handle_gatt_service_subscribe(event);
}
