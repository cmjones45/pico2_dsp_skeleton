#include "bypass.h"
#include "pico/stdlib.h"
#include "hardware/gpio.h"

void bypass_init(struct bypass *bypass) {
    gpio_init(bypass->pin);
    gpio_set_dir(bypass->pin, false);
    gpio_pull_up(bypass->pin);

    bypass->last_state = gpio_get(bypass->pin);
    bypass->enabled = false;
    bypass->last_time = 0;
}

bool bypass_control(struct bypass *bypass) {
    unsigned long long current_time = time_us_64();
    bool current_state = gpio_get(bypass->pin);

    // Detect falling edge (HIGH to LOW)
    if (bypass->last_state == 1 && current_state == 0) {

        // Check debounce time (50 ms)
        if (current_time - bypass->last_time > 50000) {
            bypass->last_time = current_time;
            bypass->last_state = current_state;
            return true;
        }
    }

    // Update previous state
    bypass->last_state = current_state;

    // No valid button press detected
    return false;
}