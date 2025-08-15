#pragma once

// STD
#include <stdbool.h>

// IDF
#include "host/ble_hs.h"

typedef struct {
    bool (*callback_get_intput)(void);
    void (*callback_set_output)(bool);
    bool (*callback_get_output)(void);
} bleio_Config;

void                           bleio_init(const bleio_Config);
bool                           bleio_isInit(void);
const struct ble_gatt_svc_def* bleio_getGattServices(void);

void bleio_handleInputChangeEvent(void);
void bleio_handleOutputChangeEvent(void);
void bleio_handleGattServiceSubscribe(struct ble_gap_event* event);

