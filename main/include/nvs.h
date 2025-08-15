#pragma once

#include <stdbool.h>

typedef enum {
    nvs_OK = 0,
    nvs_ERROR_NOT_INIT,
} nvs_ErrorCode;

nvs_ErrorCode nvs_init(void);
bool          nvs_isInit(void);
