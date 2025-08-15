#include "gpio.h"

#include "driver/gpio.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "log.h"

// -------------------------------------------------------------------------------------------------
// Private
//

static gpio_Config _config  = { .input_pin = 9, .output_pin = 8 };
static bool        _is_init = false;

static gpio_Callback _callback  = NULL;
static QueueHandle_t _irq_queue = NULL;

static void IRAM_ATTR _handleIsr(void* arg) {
    const uint32_t gpio_pin = (uint32_t)arg;
    xQueueSendFromISR(_irq_queue, &gpio_pin, NULL);
}

static bool _debounceInput(const uint32_t input_pin) {
    const int voting_count     = 5;
    const int voting_threshold = 3;
    int       vote             = 0;

    for (int i = 0; i < voting_count; i++) {
        const bool read  = gpio_get_level(input_pin);
        vote            += read;
    }

    return vote >= voting_threshold;
}

static void _isrTask(void* arg) {
    uint32_t gpio_pin;
    assert(_callback != NULL);
    while (true) {
        if (xQueueReceive(_irq_queue, &gpio_pin, portMAX_DELAY)) {
            const bool input_state = _debounceInput(gpio_pin);
            _callback(input_state);
        }
    }
}

static void _enableIsr(void) {
    gpio_set_intr_type(_config.input_pin, GPIO_INTR_ANYEDGE);
    gpio_install_isr_service(0);
    gpio_isr_handler_add(_config.input_pin, _handleIsr, (void*)_config.input_pin);

    _irq_queue = xQueueCreate(10, sizeof(uint32_t));
    xTaskCreate(_isrTask, "gpio_isr_task", 2048, NULL, 10, NULL);
}

// -------------------------------------------------------------------------------------------------
// Public
//

void gpio_init(const gpio_Config config) {
    _config = config;
    log_debug("gpio", "init(.input_pin=%d, .output_pin=%d)", _config.input_pin, _config.output_pin);

    // Input
    gpio_reset_pin(_config.input_pin);
    gpio_set_direction(_config.input_pin, GPIO_MODE_INPUT);
    gpio_set_pull_mode(_config.input_pin, GPIO_PULLUP_ONLY);

    // Output
    // Must be In+Out to read it back
    // <https://github.com/espressif/esp-idf/commit/86a1d579ffd5ee24aacba153cc309338b69d4807>
    gpio_reset_pin(_config.output_pin);
    gpio_set_direction(_config.output_pin, GPIO_MODE_INPUT_OUTPUT);

    _is_init = true;
}

void gpio_setOutput(bool output_state) {
    log_debug("gpio", "setOutput(%s)", output_state == true ? "1" : "0");
    gpio_set_level(_config.output_pin, output_state);
}

bool gpio_getOutput(void) {
    const bool output_state = gpio_get_level(_config.output_pin);
    log_debug("gpio", "getOutput = %s", output_state == true ? "1" : "0");
    return output_state;
}

bool gpio_getInput(void) {
    const bool input_state = gpio_get_level(_config.input_pin);
    log_debug("gpio", "getInput = %s", input_state == true ? "1" : "0");
    return input_state;
}

void gpio_registerCallback(gpio_Callback callback) {
    _callback = callback;
    _callback(gpio_getInput()); // Run immediately to set to current value.
    _enableIsr();               // Enable ISR for automatic callbacks.
}

bool gpio_isInit(void) { return _is_init; }
