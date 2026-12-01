#include "encoders.h"
#include "pico/stdlib.h"
#include "control_queue.h"
#include "audio_effects.h"

void encoder_init(struct Encoder *encoder)
{
    gpio_init(encoder->a_pin);
    gpio_set_dir(encoder->a_pin, GPIO_IN);
    gpio_pull_up(encoder->a_pin);

    gpio_init(encoder->b_pin);
    gpio_set_dir(encoder->b_pin, GPIO_IN);
    gpio_pull_up(encoder->b_pin);

    encoder->value = 0;
    encoder->last_a = gpio_get(encoder->a_pin);
    encoder->last_time = 0;
}

void parameter_control(struct Encoder *encoder)
{
    uint64_t current_time;
    bool current_a = gpio_get(encoder->a_pin);
    bool b = gpio_get(encoder->b_pin);
    
    if (encoder->last_a == 1 && current_a == 0) {
        current_time = time_us_64();

        if ((current_time - encoder->last_time) >= 2000) {
            if (!b) {
                encoder->value++;
                ControlCommand command = {
                    .type = CMD_ADJUST_PARAMETER,
                    .index = encoder->encoder_index,
                    .value = 1
                };

                send_control_command(command);
            } else {
                encoder->value--;
                ControlCommand command = {
                    .type = CMD_ADJUST_PARAMETER,
                    .index = encoder->encoder_index,
                    .value = -1
                };

                send_control_command(command);
            }

            encoder->last_time = current_time;
        }
    }

    encoder->last_a = current_a;
}

void menu_encoder_control(struct Encoder *encoder)
{
    uint64_t current_time;
    bool current_a = gpio_get(encoder->a_pin);
    bool b = gpio_get(encoder->b_pin);

    if (encoder->last_a == 1 && current_a == 0) {

        current_time = time_us_64();

        if ((current_time - encoder->last_time) >= 2000) {

            if (!b) {
                encoder->value++;
            } else {
                encoder->value--;
            }

            encoder->last_time = current_time;
        }
    }

    encoder->last_a = current_a;
}