#ifndef BYPASS_H
#define BYPASS_H

#include <stdint.h>
#include <stdbool.h>

struct bypass {
    unsigned int pin;
    bool last_state;
    bool enabled;
    unsigned long long last_time;
};

#ifdef __cplusplus
extern "C" {
#endif

void bypass_init(struct bypass *bypass);
bool bypass_control(struct bypass *bypass);

#ifdef __cplusplus
}
#endif
#endif // BYPASS_H

