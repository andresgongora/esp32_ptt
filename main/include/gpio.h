#pragma once

#include <stdbool.h>

typedef struct {
    int input_pin;
    int output_pin;
} gpio_Config;

typedef void (*gpio_Callback)(bool);

void gpio_init(gpio_Config);
bool gpio_isInit(void);

/// @brief Register a callback. Will be invoked on input change and on first register.
void gpio_registerCallback(gpio_Callback);

void gpio_setOutput(bool);
bool gpio_getOutput(void);
bool gpio_getInput(void);

