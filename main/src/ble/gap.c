#include "ble/gap.h"

// STD
#include <assert.h>
#include <stdbool.h>
#include <string.h>

// IDF
#include "host/util/util.h"           // For ble_hs_util_... stuff.
#include "services/gap/ble_svc_gap.h" // For ble_svc_gap_... stuff.

// Project
#include "./gap/central.h"
#include "./gap/common.h"
#include "./gap/peripheral.h"
#include "log.h"

// -------------------------------------------------------------------------------------------------
// Private: Variables
//

// This config file must be stored during the GAP service initialization, but can not be used
// until after the whole stack is initialed.
static ble_gap_Config _init_config = { 0 };

// -------------------------------------------------------------------------------------------------
// Public
//

/// @brief Initialize GAP service, but not GAP advertising.
///
/// Due to the way the NimBLE stack is set up, GAP advertising must be initialized in a separate
/// function. Specifically, the Host and LL threads must sync up. Hence, the initialization of the
/// advetisement data is posponed until right before advertising starts. This function only
/// initializes the NimBLE stack and the GAP service and stores the config for later.
///
/// @note this method is called `initService` instead of plain `init` because the NimBLE
/// already declares a `ble_gap_init` function that would clash with this one.
///
ble_ErrorCode ble_gap_initService(const ble_gap_Config config) {
    // Init Nimble stack gap service
    ble_svc_gap_init();

    // Copy input configuration
    memcpy(&_init_config, &config, sizeof(ble_gap_Config));

    // Init complete
    return ble_OK;
}

/// @brief Initialize and start advertising.
///
ble_ErrorCode ble_gap_advertise(void) {
    // clang-format off
    ble_ErrorCode error;
    if ((error = gap_common_initRuntime(_init_config))  != ble_OK) { return error; } // Finalize initialization in host thread.
    if ((error = ble_gap_peripheral_advertise())        != ble_OK) { return error; }
    // clang-format on

    return ble_OK;
}

/// @brief Start scanning for devices.
///
ble_ErrorCode ble_gap_discover(const ble_gap_ConnectionTarget target) {
    // clang-format off
    ble_ErrorCode error;
    if ((error = gap_common_initRuntime(_init_config))  != ble_OK) { return error; } // Finalize initialization in host thread.
    if ((error = ble_gap_central_discover(target))      != ble_OK) { return error; }
    // clang-format on

    return ble_OK;
}

bool ble_gap_isConnected(void) {
    return ble_gap_central_isConnected(); // @todo this only works for central role, not peripheral.
};

ble_ErrorCode ble_gap_subscribeToIndication(
        const ble_Uuid*           service_uuid_ptr,
        const ble_Uuid*           characteristic_uuid_ptr,
        ble_gap_IndicationHandler handler) {
    // @todo this only works for central role, not peripheral.
    assert(ble_gap_central_isConnected());
    return ble_gap_central_subscribeToIndication(
            service_uuid_ptr,
            characteristic_uuid_ptr,
            handler);
}
