#ifndef CONTROLLER_H
#define CONTROLLER_H

#include <stdint.h>
#include "hardware/i2c.h"
#include "pico/i2c_slave.h"

#ifdef __cplusplus
extern "C" {
#endif

// --- Configuration ---
#define PICO_I2C_ADDR 0x44

// --- Initialization ---
/**
 * Sets up I2C0 on GP4 (SDA) and GP5 (SCL) as a slave.
 */
void setup_i2c();

// --- Processing ---
/**
 * Checks if new data has arrived from STM32 and maps it to the 
 * current active audio effect parameters.
 */
void apply_remote_controls();

// --- Testing ---
/**
 * Forces a parameter update to simulate an STM32 I2C message.
 */
void simulate_stm32_input(uint8_t p0, uint8_t p1, uint8_t p2);
void choose_effect_digitally(int effect, uint8_t p1 = 0, uint8_t p2 = 0, uint8_t p3 = 0);
#ifdef __cplusplus
}
#endif

#endif // CONTROLLER_H