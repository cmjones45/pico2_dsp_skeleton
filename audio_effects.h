
#ifndef AUDIO_EFFECTS_H
#define AUDIO_EFFECTS_H

#include <stdint.h>
#include <stdbool.h>
#include "control_queue.h"

// ==========================================
// C++ AUDIO EFFECT CLASS
// ==========================================

#ifdef __cplusplus

class AudioEffect {
public:
    const char* name;
    const char* knob_names[3];
    float* params[3];
    float min_vals[3];
    float max_vals[3];
    bool enabled;

    AudioEffect() : enabled(true) {
        for (int i = 0; i < 3; i++) {
            knob_names[i] = "N/A";
            params[i] = nullptr;
            min_vals[i] = 0.0f;
            max_vals[i] = 1.0f;
        }
    }

    virtual ~AudioEffect() {}

    virtual float process(float input) = 0;

    void setEnabled(bool state) {
        enabled = state;
    }

    bool isEnabled() const {
        return enabled;
    }
};

// ==========================================
// EFFECT LIBRARY
// ==========================================

extern AudioEffect* effect_library[];
extern const int TOTAL_EFFECTS;

int get_total_effects();
const char* get_effect_name(int index);

#endif


// ==========================================
// C / C++ BRIDGE
// ==========================================

#ifdef __cplusplus
extern "C" {
#endif

// ==========================================
// THREE-EFFECT SLOT SYSTEM
// ==========================================

// Slot 0 = Left footswitch
// Slot 1 = Middle footswitch
// Slot 2 = Right footswitch

#define AUDIO_EFFECT_SLOTS 3

void set_master_mix(float mix);

// Assign an effect to a slot
// Use -1 to clear a slot
void set_effect_slot(int slot, int effect_index);

// Toggle a slot ON or OFF
void toggle_effect_slot(int slot);

// Get the effect assigned to a slot
int get_effect_slot(int slot);

// Check whether a slot is enabled
bool get_effect_slot_enabled(int slot);


// ==========================================
// AUDIO PROCESSING
// ==========================================

// Process selected, enabled effects in order
float process_audio_frame(float input);


// ==========================================
// PARAMETER CONTROL
// ==========================================

extern volatile int current_effect;

void adjust_effect_parameter(
    int encoder_index,
    int direction
);

const char* get_effect_name(void);

const char* get_parameter_name(
    int parameter_index
);

float get_parameter_value(
    int parameter_index
);


// ==========================================
// EXISTING BYPASS FUNCTIONS
// ==========================================

void set_current_effect_enabled(bool enabled);

bool get_current_effect_enabled(void);




void create_display_snapshot(
    DisplaySnapshot *snapshot
);


#ifdef __cplusplus
}
#endif

#endif // AUDIO_EFFECTS_H
