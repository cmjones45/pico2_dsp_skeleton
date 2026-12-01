#ifndef ENCODERS_H
#define ENCODERS_H

#include <stdint.h>
#include <stdbool.h>

#include "pico/stdlib.h"

struct Encoder {
    uint32_t a_pin;
    uint32_t b_pin;
    int value;
    bool last_a;
    uint64_t last_time;
    int encoder_index; 
};

#ifdef __cplusplus
extern "C" {
#endif

void encoder_init(struct Encoder *encoder);
void parameter_control(struct Encoder *encoder);
void menu_encoder_control(struct Encoder *encoder);


#ifdef __cplusplus
}
#endif
#endif // ENCODERS_H