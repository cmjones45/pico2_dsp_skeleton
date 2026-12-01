
#ifndef CONTROL_QUEUE_H
#define CONTROL_QUEUE_H

#include <stdbool.h>
#include "pico/util/queue.h"

#ifdef __cplusplus
extern "C" {
#endif

// ==========================================
// CONTROL COMMAND TYPES
// ==========================================

typedef enum {
    CMD_SELECT_EFFECT,
    CMD_TOGGLE_BYPASS,
    CMD_ADJUST_PARAMETER,

    // New three-effect pedalboard commands
    CMD_SET_EFFECT_SLOT,
    CMD_TOGGLE_EFFECT_SLOT,
    CMD_SET_MASTER_MIX

} ControlCommandType;


// ==========================================
// CONTROL COMMAND STRUCTURE
// ==========================================

typedef struct {
    ControlCommandType type;

    // For slot commands: 0=Left, 1=Middle, 2=Right
    int index;

    // For CMD_SET_EFFECT_SLOT:
    // Effect library index, or -1 for empty
    int value;

} ControlCommand;


// ==========================================
// OLED DISPLAY SNAPSHOT
// ==========================================

typedef struct {
    char effect_name[32];
    char parameter_names[3][32];
    float parameter_values[3];
    bool enabled;

} DisplaySnapshot;


// ==========================================
// QUEUE DECLARATIONS
// ==========================================

extern queue_t control_queue;
extern queue_t display_queue;


// ==========================================
// QUEUE FUNCTIONS
// ==========================================

void control_queue_init(void);

bool send_control_command(ControlCommand command);

bool receive_control_command(ControlCommand *command);

bool send_display_snapshot(const DisplaySnapshot *snapshot);

bool receive_display_snapshot(DisplaySnapshot *snapshot);


#ifdef __cplusplus
}
#endif

#endif // CONTROL_QUEUE_H
