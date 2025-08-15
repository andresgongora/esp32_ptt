#pragma once

// STD
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

// IDF
#include "host/ble_gap.h"
#include "host/util/util.h"
#include "services/gap/ble_svc_gap.h"

/// @brief Convert a MAC address to a string.
///
/// I believe the MAC must be printed in reverse order.
///
/// @param address Input MAC address (6 bytes)
///
char* report_convertAddressToStr(const uint8_t address[]);

/// @brief Print the connection descriptor.
void report_logConnectionDescriptor(const struct ble_gap_conn_desc* desc);

/// @brief Print the advertisement fields from a scan event.
void report_logScanEvent(const struct ble_gap_event* event);
