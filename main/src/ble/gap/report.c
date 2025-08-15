#include "report.h"

// IDF
#include "host/ble_gap.h"

// Project
#include "log.h"

// -------------------------------------------------------------------------------------------------
// Private: Reports
//

/// @brief Convert a UUID to a string
static char* _convertUuidToStr(const ble_uuid_t* uuid) {
    static char buffer[BLE_UUID_STR_LEN] = { 0 };
    sprintf(buffer, "%s", ble_uuid_to_str(uuid, buffer));
    return buffer;
}

/// @brief Convert a byte array to a string
static char* _convertBytesToStr(const uint8_t* bytes, int len) {
    static char buffer[255] = { 0 };
    int         offset      = 0;
    for (int i = 0; i < len; i++) {
        offset += snprintf(
                buffer + offset,
                sizeof(buffer) - offset,
                "%s0x%02x",
                i != 0 ? ":" : "",
                bytes[i]);
        if (offset >= sizeof(buffer)) {
            break; // Prevent buffer overflow
        }
    }
    return buffer;
}

static void _logDiscoveredFields(const struct ble_hs_adv_fields* fields) {
    if (fields->flags != 0) {
        log_info("ble_gap", "    flags\t\t0x%02x", fields->flags);
    }

    if (fields->uuids16 != NULL) {
        log_info("ble_gap", "    uuids16(%scomplete)\t", fields->uuids16_is_complete ? "" : "in");
        for (int i = 0; i < fields->num_uuids16; i++) {
            log_info("ble_gap", "        %s", _convertUuidToStr(&fields->uuids16[i].u));
        }
    }

    if (fields->uuids32 != NULL) {
        log_info("ble_gap", "    uuids32(%scomplete)\t", fields->uuids32_is_complete ? "" : "in");
        for (int i = 0; i < fields->num_uuids32; i++) {
            log_info("ble_gap", "        %s", _convertUuidToStr(&fields->uuids32[i].u));
        }
    }

    if (fields->uuids128 != NULL) {
        log_info("ble_gap", "    uuids128(%scomplete)\t", fields->uuids128_is_complete ? "" : "in");
        for (int i = 0; i < fields->num_uuids128; i++) {
            log_info("ble_gap", "        %s", _convertUuidToStr(&fields->uuids128[i].u));
        }
    }

    if (fields->name != NULL) {
        char buffer[32] = { 0 };
        assert(fields->name_len < sizeof(buffer) - 1);
        memcpy(buffer, fields->name, fields->name_len);
        buffer[fields->name_len] = '\0';
        log_info(
                "ble_gap",
                "    name(%scomplete)\t%s",
                fields->name_is_complete ? "" : "in",
                buffer);
    }

    if (fields->tx_pwr_lvl_is_present) {
        log_info("ble_gap", "    tx_pwr_lvl\t%d", fields->tx_pwr_lvl);
    }

    if (fields->slave_itvl_range != NULL) {
        log_info(
                "ble_gap",
                "    slave_itvl_range\t%s",
                _convertBytesToStr(fields->slave_itvl_range, BLE_HS_ADV_SLAVE_ITVL_RANGE_LEN));
    }

    if (fields->sm_tk_value_is_present) {
        log_info("ble_gap", "    sm_tk_value\t%s", _convertBytesToStr(fields->sm_tk_value, 16));
    }

    if (fields->sm_oob_flag_is_present) {
        log_info("ble_gap", "    sm_oob_flag\t%d", fields->sm_oob_flag);
    }

    if (fields->sol_uuids16 != NULL) {
        log_info("ble_gap", "    sol_uuids16");
        for (int i = 0; i < fields->sol_num_uuids16; i++) {
            log_info("ble_gap", "        %s", _convertUuidToStr(&fields->sol_uuids16[i].u));
        }
    }

    if (fields->sol_uuids32 != NULL) {
        log_info("ble_gap", "    sol_uuids32");
        for (int i = 0; i < fields->sol_num_uuids32; i++) {
            log_info("ble_gap", "        %s", _convertUuidToStr(&fields->sol_uuids32[i].u));
        }
    }

    if (fields->sol_uuids128 != NULL) {
        log_info("ble_gap", "    sol_uuids128");
        for (int i = 0; i < fields->sol_num_uuids128; i++) {
            log_info("ble_gap", "        %s", _convertUuidToStr(&fields->sol_uuids128[i].u));
        }
    }

    if (fields->svc_data_uuid16 != NULL) {
        log_info(
                "ble_gap",
                "    svc_data_uuid16\t%s",
                _convertBytesToStr(fields->svc_data_uuid16, fields->svc_data_uuid16_len));
    }

    if (fields->appearance_is_present) {
        log_info("ble_gap", "    appearance\t0x%04x", fields->appearance);
    }

    if (fields->adv_itvl_is_present) {
        log_info("ble_gap", "    adv_itvl\t\t0x%04x", fields->adv_itvl);
    }

    if (fields->le_role_is_present) {
        log_info("ble_gap", "    le_role\t\t%d", fields->le_role);
    }

    if (fields->svc_data_uuid32 != NULL) {
        log_info(
                "ble_gap",
                "    svc_data_uuid32\t%s",
                _convertBytesToStr(fields->svc_data_uuid32, fields->svc_data_uuid32_len));
    }

    if (fields->svc_data_uuid128 != NULL) {
        log_info(
                "ble_gap",
                "    svc_data_uuid128\t%s",
                _convertBytesToStr(fields->svc_data_uuid128, fields->svc_data_uuid128_len));
    }

    if (fields->uri != NULL) {
        log_info("ble_gap", "    uri\t\t%s", _convertBytesToStr(fields->uri, fields->uri_len));
    }

    if (fields->mfg_data != NULL) {
        log_info(
                "ble_gap",
                "    mfg_data\t\t%s",
                _convertBytesToStr(fields->mfg_data, fields->mfg_data_len));
    }

    log_info("ble_gap", "");
}

// -------------------------------------------------------------------------------------------------
// Public: Reports
//

char* report_convertAddressToStr(const uint8_t address[]) {
    static char buffer[18] = { 0 };
    sprintf(buffer,
            "%02X:%02X:%02X:%02X:%02X:%02X",
            address[5],
            address[4],
            address[3],
            address[2],
            address[1],
            address[0]);
    return buffer;
}

void report_logConnectionDescriptor(const struct ble_gap_conn_desc* desc) {
    log_info("ble_gap", "connection descriptor:");
    log_info("ble_gap", "\tconnection handle: %d", desc->conn_handle);
    log_info(
            "ble_gap",
            "\tdevice id address: type=%d, value=%s",
            desc->our_id_addr.type,
            report_convertAddressToStr(desc->our_id_addr.val));
    log_info(
            "ble_gap",
            "\tpeer id address: type=%d, value=%s",
            desc->peer_id_addr.type,
            report_convertAddressToStr(desc->peer_id_addr.val));
    log_info(
            "ble_gap",
            "\tconn_itvl=%d, conn_latency=%d, supervision_timeout=%d, "
            "encrypted=%d, authenticated=%d, bonded=%d",
            desc->conn_itvl,
            desc->conn_latency,
            desc->supervision_timeout,
            desc->sec_state.encrypted,
            desc->sec_state.authenticated,
            desc->sec_state.bonded);
}

void report_logScanEvent(const struct ble_gap_event* event) {
    log_info(
            "ble_gap",
            "%s\taddr_type=%d\trssi=%d",
            report_convertAddressToStr(event->disc.addr.val),
            event->disc.addr.type,
            event->disc.rssi);

    struct ble_hs_adv_fields fields;
    const int rc = ble_hs_adv_parse_fields(&fields, event->disc.data, event->disc.length_data);
    if (rc != 0) {
        log_warn("ble_gap", "failed to parse advertisement fields, error code: %d", rc);
        return;
    }

    _logDiscoveredFields(&fields);
}
