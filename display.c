
/**
 * Copyright (c) 2025 tapiocode
 * https://github.com/tapiocode
 * MIT License
 */

#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>

#include "pico/stdlib.h"
#include "hardware/gpio.h"
#include "hardware/i2c.h"

#include "ssd1306.h"
#include "display.h"
#include "audio_effects.h"

// Fonts
#include "lib/fonts/font5x8.h"
#include "lib/fonts/font6x8.h"
#include "lib/fonts/font8x8.h"

#include "tools/image_pico_board.h"

// OLED display object
ssd1306_t oled;


// ==========================================
// OLED INITIALIZATION
// ==========================================

void init_i2c(void)
{
    i2c_init(PICO_I2C, 400 * 1000);

    gpio_set_function(PICO_I2C_SDA, GPIO_FUNC_I2C);
    gpio_set_function(PICO_I2C_SCK, GPIO_FUNC_I2C);

    gpio_pull_up(PICO_I2C_SDA);
    gpio_pull_up(PICO_I2C_SCK);

    ssd1306_init(
        &oled,
        128,
        64,
        OLED_ADDR,
        PICO_I2C,
        0
    );
}


// ==========================================
// DISPLAY ENCODER VALUE
// ==========================================

void encoder_value(int value, int x, int y)
{
    char str[12];

    snprintf(str, sizeof(str), "%d", value);

    ssd1306_draw_str(
        &oled,
        x,
        y,
        str,
        &font8x8_font
    );

    ssd1306_show(&oled);
}


// ==========================================
// DISPLAY EFFECT PARAMETERS
// ==========================================

void display_effect_snapshot(
    const DisplaySnapshot *snapshot)
{
    if (snapshot == NULL)
        return;

    char value_text1[20];
    char value_text2[20];
    char value_text3[20];

    snprintf(
        value_text1,
        sizeof(value_text1),
        "%.2f",
        snapshot->parameter_values[0]
    );

    snprintf(
        value_text2,
        sizeof(value_text2),
        "%.2f",
        snapshot->parameter_values[1]
    );

    snprintf(
        value_text3,
        sizeof(value_text3),
        "%.2f",
        snapshot->parameter_values[2]
    );

    // Clear OLED
    ssd1306_clear(&oled);

    // Effect name
    ssd1306_draw_str(
        &oled,
        0,
        0,
        snapshot->effect_name,
        &font8x8_font
    );

    // Parameter 1
    ssd1306_draw_str(
        &oled,
        0,
        16,
        snapshot->parameter_names[0],
        &font8x8_font
    );

    ssd1306_draw_str(
        &oled,
        64,
        16,
        value_text1,
        &font8x8_font
    );

    // Parameter 2
    ssd1306_draw_str(
        &oled,
        0,
        32,
        snapshot->parameter_names[1],
        &font8x8_font
    );

    ssd1306_draw_str(
        &oled,
        64,
        32,
        value_text2,
        &font8x8_font
    );

    // Parameter 3
    ssd1306_draw_str(
        &oled,
        0,
        48,
        snapshot->parameter_names[2],
        &font8x8_font
    );

    ssd1306_draw_str(
        &oled,
        64,
        48,
        value_text3,
        &font8x8_font
    );

    // Update OLED
    ssd1306_show(&oled);
}


// ==========================================
// THREE-EFFECT SELECTION MENU
// ==========================================

void display_effect_menu(
    const char *visible_names[4],
    const int visible_order[4],
    const bool visible_is_setting[4],
    int highlighted_row,
    int selected_count)
{
    char count_text[12];

    if (visible_names == NULL ||
        visible_order == NULL ||
        visible_is_setting == NULL)
    {
        return;
    }

    // Clear previous screen
    ssd1306_clear(&oled);

    // Display menu title
    ssd1306_draw_str(
        &oled,
        0,
        0,
        "EFFECTS",
        &font6x8_font
    );

    // Display selected effect count
    snprintf(
        count_text,
        sizeof(count_text),
        "%d/3",
        selected_count
    );

    ssd1306_draw_str(
        &oled,
        104,
        0,
        count_text,
        &font6x8_font
    );

    // Draw four visible effect entries
    for (int i = 0; i < 4; i++)
    {
        if (visible_names[i] == NULL)
            continue;

        int y = 14 + (i * 12);

        // Highlight currently selected row
        if (i == highlighted_row)
        {
            ssd1306_draw_str(
                &oled,
                0,
                y,
                ">",
                &font5x8_font
            );
        }

        int name_x = 8;
        if (!visible_is_setting[i])
        {
            char order_label[4];
            if (visible_order[i] >= 1 && visible_order[i] <= 3)
                snprintf(order_label, sizeof(order_label), "[%d]", visible_order[i]);
            else
                snprintf(order_label, sizeof(order_label), "[ ]");

            ssd1306_draw_str(
                &oled,
                8,
                y,
                order_label,
                &font5x8_font
            );
            name_x = 32;
        }

        // Limit long effect names to fit screen
        char effect_text[24];

        snprintf(
            effect_text,
            sizeof(effect_text),
            visible_is_setting[i] ? "%.23s" : "%.15s",
            visible_names[i]
        );

        // Display effect name
        ssd1306_draw_str(
            &oled,
            name_x,
            y,
            effect_text,
            &font5x8_font
        );
    }

    // Transfer framebuffer to OLED
    ssd1306_show(&oled);
}
void display_master_mix(int mix_percent)
{
    char value_text[16];

    if (mix_percent < 0)
        mix_percent = 0;
    if (mix_percent > 100)
        mix_percent = 100;

    snprintf(value_text, sizeof(value_text), "%d%% WET", mix_percent);

    ssd1306_clear(&oled);
    ssd1306_draw_str(&oled, 0, 0, "MASTER MIX", &font8x8_font);
    ssd1306_draw_str(&oled, 0, 20, value_text, &font8x8_font);
    ssd1306_draw_str(&oled, 0, 40, "TURN: ADJUST", &font5x8_font);
    ssd1306_draw_str(&oled, 0, 52, "PRESS: BACK", &font5x8_font);
    ssd1306_show(&oled);
}
