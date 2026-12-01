#include "controller.h"
#include "audio_effects.h"
#include <stdint.h>
#include <stdio.h>         
#include "hardware/i2c.h"  
#include "pico/i2c_slave.h" 
#include "hardware/gpio.h"


extern AudioEffect* effect_library[];
extern volatile int current_effect;

typedef struct {
    uint8_t raw_params[3]; 
    bool new_data_flag;    
} ControlState_t;

volatile ControlState_t global_controls = {0};
#define PICO_I2C_ADDR 0x44
#define PICO_I2C_SDA 2
#define PICO_I2C_SCK 3
#define PICO_I2C i2c1



// The Interrupt Handler - Just grab the bytes and get out
volatile int next_effect_index = 0; // Temporary storage for the requested effect

void i2c_slave_handler(i2c_inst_t *i2c, i2c_slave_event_t event) {
    static int byte_count = 0;
    
    switch (event) {
        case I2C_SLAVE_RECEIVE: 
        { // <--- OPENING BRACKET
            uint8_t incoming = i2c_read_byte_raw(i2c);
            
            if (byte_count == 0) {
                next_effect_index = incoming;
            } 
            else if (byte_count <= 3) {
                global_controls.raw_params[byte_count - 1] = incoming;
            }
            byte_count++;
            break;
        } // <--- CLOSING BRACKET

        case I2C_SLAVE_FINISH: 
            byte_count = 0;
            global_controls.new_data_flag = true;
            break;

        default:
            break;
    }
}
void setup_i2c(){
    i2c_init(PICO_I2C,1000000);
    gpio_set_function(PICO_I2C_SDA,GPIO_FUNC_I2C);
    gpio_pull_up(PICO_I2C_SDA);
    
    gpio_set_function(PICO_I2C_SCK,GPIO_FUNC_I2C);
    gpio_pull_up(PICO_I2C_SCK);

    i2c_slave_init(PICO_I2C,PICO_I2C_ADDR,&i2c_slave_handler);
}


void apply_remote_controls() {
    if (!global_controls.new_data_flag) return;

    // 1. Validate and switch the effect index
    if (next_effect_index >= 0 && next_effect_index < TOTAL_EFFECTS) {
        current_effect = next_effect_index;
    } else {
        // Fallback: if STM32 sends a bad index, stay on current or default to 0
        printf("Error: Invalid Effect Index %d received!\n", next_effect_index);
    }

    // 2. Get the pointer to the now-active effect
    AudioEffect* active = effect_library[current_effect];

    if (active != nullptr) {
        for (int i = 0; i < 3; i++) {
            if (active->params[i] != nullptr) {
                // Map 0-255 to the parameter's min/max range
                float normalized = (float)global_controls.raw_params[i] / 255.0f;
                float range = active->max_vals[i] - active->min_vals[i];
                
                // Update the actual float parameter in the effect class
                *(active->params[i]) = active->min_vals[i] + (normalized * range);
            }
        }

        // --- Debug Output ---
        printf("--- I2C Sync: %s ---\n", active->name);
        for (int i = 0; i < 3; i++) {
            if (active->params[i] != nullptr) {
                printf("  Param[%d] (%s): Raw=%u -> Value=%.3f\n", 
                        i, 
                        active->knob_names[i], 
                        global_controls.raw_params[i], 
                        *(active->params[i]));
            }
        }
        printf("---------------------------\n");
    }
    
    // Reset the flag so we don't process the same data twice
    global_controls.new_data_flag = false;
}
void simulate_stm32_input(uint8_t p0, uint8_t p1, uint8_t p2) {
    printf("\n[SIMULATOR] Injecting: %d, %d, %d\n", p0, p1, p2);
    
    // Manually fill the "I2C" buffer
    global_controls.raw_params[0] = p0;
    global_controls.raw_params[1] = p1;
    global_controls.raw_params[2] = p2;
    
    // Trigger the flag exactly like the I2C interrupt would
    global_controls.new_data_flag = true;
    
    // Apply the changes immediately
    apply_remote_controls();
}

void choose_effect_digitally(int effect, uint8_t p1, uint8_t p2, uint8_t p3){
    current_effect = effect;
    AudioEffect* active = effect_library[current_effect];
    simulate_stm32_input(p1,p2,p3);
};