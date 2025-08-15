#include "log.h"

#include <assert.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "esp_log.h"

// -------------------------------------------------------------------------------------------------
// Private
//

typedef enum {
    _LOG_LEVEL_DEBUG = 0,
    _LOG_LEVEL_INFO,
    _LOG_LEVEL_WARN,
    _LOG_LEVEL_ERROR,
} _LogLevel;

static log_Config _config  = { .enable = true };
static bool       _is_init = false;

static void _log_message(_LogLevel level, const char* module, const char* format, va_list args) {
    if (!_config.enable) {
        return;
    }

    static char message[256]; // Static buffer to avoid stack overflow.
    vsnprintf(message, sizeof(message), format, args);

    switch (level) {
        case _LOG_LEVEL_DEBUG:
            ESP_LOGD(module, "%s", message);
            break;
        case _LOG_LEVEL_INFO:
            ESP_LOGI(module, "%s", message);
            break;
        case _LOG_LEVEL_WARN:
            ESP_LOGW(module, "%s", message);
            break;
        case _LOG_LEVEL_ERROR:
            ESP_LOGE(module, "%s", message);
            break;
        default:
            return; // Invalid log level
    }
}

// -------------------------------------------------------------------------------------------------
// Public
//

void log_init(const log_Config config) {
    _config = config;
    log_info("log", "init(.enable=%s)", _config.enable == true ? "true" : "false");

    // Disable all log levels when not enabled.
    if (!_config.enable) {
        ESP_LOGI("log", "Logging is disabled. Turning off NOW");
        esp_log_level_set("*", ESP_LOG_NONE);
        return;
    }

    _is_init = true;
    return;
}

bool log_isInit(void) { return _is_init; }

void log_debug(const char* module, const char* format, ...) {
    if (!_config.enable) { return; }

    va_list args;
    va_start(args, format);
    _log_message(_LOG_LEVEL_DEBUG, module, format, args);
    va_end(args);
}

void log_info(const char* module, const char* format, ...) {
    if (!_config.enable) { return; }

    va_list args;
    va_start(args, format);
    _log_message(_LOG_LEVEL_INFO, module, format, args);
    va_end(args);
}

void log_warn(const char* module, const char* format, ...) {
    if (!_config.enable) { return; }

    va_list args;
    va_start(args, format);
    _log_message(_LOG_LEVEL_WARN, module, format, args);
    va_end(args);
}

void log_error(const char* module, const char* format, ...) {
    if (!_config.enable) { return; }

    va_list args;
    va_start(args, format);
    _log_message(_LOG_LEVEL_ERROR, module, format, args);
    va_end(args);
}
