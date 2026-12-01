
#ifndef DISPLAY_H
#define DISPLAY_H

#include <stdbool.h>

#include "pico/stdlib.h"
#include "ssd1306.h"
#include "control_queue.h"

#include "hardware/i2c.h"
#include "hardware/gpio.h"

// ==========================================
// I2C CONFIGURATION
// ==========================================

#define PICO_I2C_SDA 4
#define PICO_I2C_SCK 5
#define PICO_I2C i2c0

// ==========================================
// OLED CONFIGURATION
// ==========================================

#define OLED_ADDR 0x3D

// OLED display object
extern ssd1306_t oled;


// ==========================================
// C / C++ COMPATIBILITY
// ==========================================

#ifdef __cplusplus
extern "C" {
#endif


// ==========================================
// INITIALIZATION
// ==========================================

void init_i2c(void);


// ==========================================
// ENCODER DISPLAY
// ==========================================

void encoder_value(int value, int x, int y);


// ==========================================
// EFFECT PARAMETER DISPLAY
// ==========================================

void display_effect_snapshot(
    const DisplaySnapshot *snapshot);


// ==========================================
// THREE-EFFECT SELECTION MENU
// ==========================================

// Displays up to four effects on the OLED.
//
// visible_names:
//     Names of the four visible effects.
//
// visible_selected:
//     Whether each effect is selected.
//
// highlighted_row:
//     Highlighted row (0 to 3).
//
// selected_count:
//     Number of selected effects (0 to 3).

void display_effect_menu(
    const char *visible_names[4],
    const int visible_order[4],
    const bool visible_is_setting[4],
    int highlighted_row,
    int selected_count);

void display_master_mix(int mix_percent);


#ifdef __cplusplus
}
#endif

#endif // DISPLAY_H
