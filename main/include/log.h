#pragma once

#include <stdbool.h>

typedef struct {
    bool        enable;
} log_Config;

void log_init(log_Config);
bool log_isInit(void);

void log_debug(const char* module, const char* format, ...);
void log_info(const char* module, const char* format, ...);
void log_warn(const char* module, const char* format, ...);
void log_error(const char* module, const char* format, ...);

