/* EchoForge V2 - Integrated C++ DSP Framework
 * Hardware: Raspberry Pi Pico 2 (RP2350)
 * Architecture: Floating-point pipeline with DMA/I2S
 * Copyright 2026 Grug Huhler & EchoForge Team
 */

#include <cstdio>
#include <cmath>
#include "pico/stdlib.h"

// Wrap C SDK headers to ensure the C++ linker finds the hardware functions
extern "C" {
    #include "hardware/clocks.h"
    #include "hardware/dma.h"
    #include "hardware/irq.h"
    #include "hardware/pio.h"
    #include "i2s.pio.h"
    #include "arm_math.h"
}

#include <stdio.h>
#include <stdlib.h>


// Your Project Headers
#include "audio_effects.h"
#include "controller.h"
#include "ssd1306.h"
#include "display.h"
#include "encoders.h"
#include "lib/fonts/font5x8.h"
#include "lib/fonts/font6x8.h"
#include "lib/fonts/font8x8.h"
#include "bypass.h"
#include "menu.h"

#include <hardware/gpio.h>
#include <hardware/i2c.h>
#include "tools/image_pico_board.h"
#include "pico/multicore.h"
#include "arm_math.h"
#include "fir_coeffs.h"
#include "control_queue.h"

// Hardware Pin Definitions
#define PIN_SCK 10
#define PIN_BCK 11
#define PIN_LRCK 12
#define PIN_DOUT 13
#define PIN_DIN 14

// Debug Pins for Timing Analysis
#define PIN_DEBUG_RX 21
#define PIN_DEBUG_TX 20
#define PIN_DEBUG_SW 19

#ifndef PICO_DEFAULT_LED_PIN
#define PICO_DEFAULT_LED_PIN 25
#endif

#define SDA 4
#define OLED_SCL_PIN 5
#define MENU_SELECT_PIN 0

#define PI_F 3.1415926536f
#define MAX_INT_F 2147483647.0f
#define SAMPLE_RATE 48828.125f
#define SAMPLES_PER_BUFFER 128
#define NUM_BUFFERS 3
#define BLOCK_SIZE (SAMPLES_PER_BUFFER / 2)



static bool last_select_state = true;
static uint64_t last_select_time = 0;

// 3 Cyclic buffers: Native 32-bit 2's complement format
int32_t audio_buffers[NUM_BUFFERS][SAMPLES_PER_BUFFER];

// DMA Globals
volatile int dma_tx_ch0, dma_tx_ch1;
volatile int dma_rx_ch0, dma_rx_ch1;

// Control indices for buffer rotating
volatile int rx_fill_idx = 1;
volatile int tx_drain_idx = 2;
volatile int process_index = -1;

/* This is for an FIR implementation from Arm's CMSIS_DSP library */
static float32_t fir_state[NUM_TAPS + BLOCK_SIZE - 1];
static arm_fir_instance_f32 fir_left;


void init_fir()
{
  arm_fir_init_f32(&fir_left, NUM_TAPS, (float32_t *)&fir_coeffs[0],
                   &fir_state[0], BLOCK_SIZE);
}

bool select_button_pressed_event()
{
    bool current_state = gpio_get(MENU_SELECT_PIN);
    uint64_t now = time_us_64();

    if (current_state != last_select_state &&
        now - last_select_time >= 20000) {

        last_select_time = now;
        last_select_state = current_state;

        if (!current_state) {
            return true;
        }
    }

    return false;
}



/* This is a test function you can use to ignore the input data
 * and just output a generated sine wave.
 */

void make_sine(int32_t *buf, double hz)
{
  static float phase = 0.0f;
  float phase_increment = 2.0f * PI_F * hz / SAMPLE_RATE;

  for (int i = 0; i < SAMPLES_PER_BUFFER; i += 2) {
    float sample = sinf(phase) * MAX_INT_F/2;
    buf[i] = (int32_t)sample;       // Left channel
    buf[i+1] = (int32_t)sample;     // Right channel
    phase += phase_increment;
    if (phase > 2.0f * PI_F) {
      phase -= 2.0f * PI_F;
    }
  }
}

/* This function sets the output of the left channel to be
 * the product of the signals from the left and right channels.
 * You can see a frequency shift
 */

void __attribute__ ((noinline)) process_buffer_mult(int32_t *buf)
{
  for (int i = 0; i < SAMPLES_PER_BUFFER; i += 2) {
    float sample1 = ((float) buf[i])/2147483648.0;
    float sample2 = ((float) buf[i+1])/2147483648.0;

    buf[i] = sample2*sample1*4000000000.0;
  }
}

/* This function passes the left channel data through an FIR
 * filter (from Arm's CMSIS_DSP library.  Right channel data
 * is just passed through.
 */

void __attribute__ ((noinline)) process_buffer_fir(int32_t *buf)
{
  float32_t float_in[BLOCK_SIZE];
  float32_t float_out[BLOCK_SIZE];

  // De-interleave buf[i] (left channel) and convert to float
  // buf[i] is left, buf[i+1] is right.
  for (int i = 0, j = 0; i < SAMPLES_PER_BUFFER; i += 2, j++) {
    float_in[j] = ((float)buf[i]) * (1.0f / 2147483648.0f);
  }

 // Apply FIR filter
arm_fir_f32(&fir_left, float_in, float_out, BLOCK_SIZE);

// Apply the selected guitar effect
for (int i = 0; i < BLOCK_SIZE; i++) {
    float_out[i] = process_audio_frame(float_out[i]);
}

// Convert back and place it in buf[i]
for (int i = 0, j = 0; i < SAMPLES_PER_BUFFER; i += 2, j++) {
    float sample = float_out[j] * 2147483647.0f;

    // Simple clipping to prevent overflow
    if (sample > 2147483647.0f) sample = 2147483647.0f;
    if (sample < -2147483648.0f) sample = -2147483648.0f;

    buf[i] = (int32_t)sample;
    // buf[i+1] remains unaltered, passing the signal straight through
}
}

// --- DMA Interrupt Handler (Extern C for the hardware vector table) ---
extern "C" void __isr dma_handler() {
    uint32_t ints = dma_hw->ints0;

    // ----- RX Channels Check -----
    if (ints & (1u << dma_rx_ch0)) {
        dma_hw->ints0 = 1u << dma_rx_ch0; 
        gpio_xor_mask(1u << PIN_DEBUG_RX); 
        int completed_buf = rx_fill_idx;
        process_index = completed_buf;
        rx_fill_idx = (rx_fill_idx + 1) % NUM_BUFFERS;
        dma_channel_set_write_addr(dma_rx_ch0, audio_buffers[(completed_buf + 2) % NUM_BUFFERS], false);
    }
    if (ints & (1u << dma_rx_ch1)) {
        dma_hw->ints0 = 1u << dma_rx_ch1;
        gpio_xor_mask(1u << PIN_DEBUG_RX);
        int completed_buf = rx_fill_idx;
        process_index = completed_buf;
        rx_fill_idx = (rx_fill_idx + 1) % NUM_BUFFERS;
        dma_channel_set_write_addr(dma_rx_ch1, audio_buffers[(completed_buf + 2) % NUM_BUFFERS], false);
    }

    // ----- TX Channels Check -----
    if (ints & (1u << dma_tx_ch0)) {
        dma_hw->ints0 = 1u << dma_tx_ch0;
        gpio_xor_mask(1u << PIN_DEBUG_TX);
        int completed_buf = tx_drain_idx;
        tx_drain_idx = (tx_drain_idx + 1) % NUM_BUFFERS;
        dma_channel_set_read_addr(dma_tx_ch0, audio_buffers[(completed_buf + 2) % NUM_BUFFERS], false);
    }
    if (ints & (1u << dma_tx_ch1)) {
        dma_hw->ints0 = 1u << dma_tx_ch1;
        gpio_xor_mask(1u << PIN_DEBUG_TX);
        int completed_buf = tx_drain_idx;
        tx_drain_idx = (tx_drain_idx + 1) % NUM_BUFFERS;
        dma_channel_set_read_addr(dma_tx_ch1, audio_buffers[(completed_buf + 2) % NUM_BUFFERS], false);
    }
}

void core1_entry(void){
    

 

  // REMEMBER TO MAKE THE SELECT FOR ENCODER 4
  struct Encoder encoder1 = {.a_pin=22, .b_pin=26, .value=0,
                             .last_a=0, .last_time=0, .encoder_index=0};
  struct Encoder encoder2 = {.a_pin=8, .b_pin=9, .value=0,
                             .last_a=0, .last_time=0, .encoder_index=1};
  struct Encoder encoder3 = {.a_pin=17, .b_pin=18, .value=0,
                             .last_a=0, .last_time=0, .encoder_index=2};
  struct Encoder encoder4 = {.a_pin=6, .b_pin=7, .value=0,
                             .last_a=0, .last_time=0, .encoder_index=3};

    struct  bypass select_button = {
    .pin = MENU_SELECT_PIN,
    .last_state = 0,
    .enabled = false,
    .last_time = 0
};
  encoder_init(&encoder1);
  encoder_init(&encoder2);
  encoder_init(&encoder3);
  encoder_init(&encoder4);  // Reserved for future menu navigation

 gpio_init(MENU_SELECT_PIN);
 gpio_set_dir(MENU_SELECT_PIN, GPIO_IN);
 gpio_pull_up(MENU_SELECT_PIN);

  struct bypass right_switch = {.pin=27, .last_state=0,
                                .enabled=false, .last_time=0};
  struct bypass left_switch = {.pin=15, .last_state=0,
                               .enabled=false, .last_time=0};
  struct bypass middle_switch = {.pin=16, .last_state=0,
                                 .enabled=false, .last_time=0};
  bypass_init(&right_switch);
  bypass_init(&left_switch);
  bypass_init(&middle_switch);
  bypass_init(&select_button);

  init_i2c();  // Existing OLED init from display.c; verify implementation
  menu_init();  
  
  int effect_index = 0;
  
  uint64_t last_display_us = 0;
  DisplaySnapshot received_snapshot = {};

  int previous_value = encoder4.value;
  
gpio_init(MENU_SELECT_PIN);
gpio_set_dir(MENU_SELECT_PIN, GPIO_IN);
gpio_pull_up(MENU_SELECT_PIN);
  
  while (true) {


    menu_encoder_control(&encoder4);

    int current_value = encoder4.value;

    if (current_value != previous_value) {

        int direction = current_value - previous_value;

        menu_rotate(direction);

        previous_value = current_value;

        if (menu_is_master_mix_screen())
        {
            ControlCommand command = {
                .type = CMD_SET_MASTER_MIX,
                .index = 0,
                .value = menu_get_master_mix_percent() * 10
            };

            while (!send_control_command(command))
            {
                tight_loop_contents();
            }
        }
    }

    
if (select_button_pressed_event())
{
    // The master-mix screen uses the same button to return to the menu.
    bool effect_selection_changed = menu_select();

    if (effect_selection_changed)
    {
        // Update all three DSP effect slots after an effect was selected.
        for (int slot = 0; slot < 3; slot++)
        {
            int effect_index = menu_get_selected_at(slot);

            ControlCommand command = {
                .type = CMD_SET_EFFECT_SLOT,
                .index = slot,
                .value = effect_index
            };

            // Ensure the DSP receives the updated slot.
            while (!send_control_command(command))
            {
                tight_loop_contents();
            }
        }
    }
}


    
    // Poll parameter knobs once each (encoder 4 is for a future menu).
    parameter_control(&encoder1);
    parameter_control(&encoder2);
    parameter_control(&encoder3);


    // LEFT FOOTSWITCH - EFFECT 1
    if (bypass_control(&left_switch))
    {
        ControlCommand command = {
            .type = CMD_TOGGLE_EFFECT_SLOT,
            .index = 0,
            .value = 0
        };

        send_control_command(command);
    }

    // MIDDLE FOOTSWITCH - EFFECT 2
    if (bypass_control(&middle_switch))
    {
        ControlCommand command = {
            .type = CMD_TOGGLE_EFFECT_SLOT,
            .index = 1,
            .value = 0
        };

        send_control_command(command);
    }

    // RIGHT FOOTSWITCH - EFFECT 3
    if (bypass_control(&right_switch))
    {
        ControlCommand command = {
            .type = CMD_TOGGLE_EFFECT_SLOT,
            .index = 2,
            .value = 0
        };

        send_control_command(command);
    }

 


  
uint64_t now_us = time_us_64();

if (now_us - last_display_us >= 100000u)
{
    // Drain old display snapshots
    while (receive_display_snapshot(&received_snapshot)) {}

    if (menu_needs_update())
    {
        if (menu_is_master_mix_screen())
        {
            display_master_mix(menu_get_master_mix_percent());
            menu_clear_update();
        }
        else
        {
            int highlighted = menu_get_highlighted();

            // Show four items per page, including Master Mix.
            int first_visible = (highlighted / 4) * 4;

            const char *visible_names[4] = {
                nullptr, nullptr, nullptr, nullptr
            };

            int visible_order[4] = {
                0, 0, 0, 0
            };
            bool visible_is_setting[4] = {
                false, false, false, false
            };

            for (int i = 0; i < 4; i++)
            {
                int index = first_visible + i;

                if (index > TOTAL_EFFECTS)
                    break;

                if (index == TOTAL_EFFECTS)
                {
                    visible_names[i] = "MASTER MIX";
                    visible_is_setting[i] = true;
                }
                else if (effect_library[index] != nullptr &&
                         effect_library[index]->name != nullptr)
                {
                    visible_names[i] = effect_library[index]->name;
                }
                else
                {
                    visible_names[i] = "Unknown";
                }

                visible_order[i] = menu_get_selected_order(index);
            }

            display_effect_menu(
                visible_names,
                visible_order,
                visible_is_setting,
                highlighted - first_visible,
                menu_get_selected_count()
            );

            menu_clear_update();
        }
    }

    last_display_us = now_us;
}

  tight_loop_contents();  // Yield to other tasks, if any
  // Function never ends */
}
}




int main() {
    // 1. System Initialization
    set_sys_clock_khz(150000, true);
    stdio_init_all();
    control_queue_init();

    // 2. GPIO and Debug Setup
    gpio_init(PICO_DEFAULT_LED_PIN);
    gpio_set_dir(PICO_DEFAULT_LED_PIN, GPIO_OUT);
    gpio_init(PIN_DEBUG_RX); gpio_set_dir(PIN_DEBUG_RX, GPIO_OUT);
    gpio_init(PIN_DEBUG_TX); gpio_set_dir(PIN_DEBUG_TX, GPIO_OUT);
    gpio_init(PIN_DEBUG_SW); gpio_set_dir(PIN_DEBUG_SW, GPIO_OUT);

    // Initialization Sequence (Flash LED)
    for (int i = 0; i < 4; i++) {
        gpio_put(PICO_DEFAULT_LED_PIN, i % 2 == 0);
        sleep_ms(250);
    }

    printf("EchoForge V2: Initializing C++ DSP Engine...\n");

    // Initialize I2C Controller (STM32 interface)
  
    // Zero out buffers
    for (int i = 0; i < NUM_BUFFERS; i++) {
        for (int j = 0; j < SAMPLES_PER_BUFFER; j++) {
            audio_buffers[i][j] = 0;
        }
    }

    // 3. PIO I2S Hardware Setup
    PIO pio = pio0;
    uint sm = pio_claim_unused_sm(pio, true);
    uint offset = pio_add_program(pio, &i2s_program);
    i2s_program_init(pio, sm, offset, PIN_DOUT, PIN_DIN, PIN_SCK);

    // 4. DMA Channel Allocation
    dma_rx_ch0 = dma_claim_unused_channel(true);
    dma_rx_ch1 = dma_claim_unused_channel(true);
    dma_tx_ch0 = dma_claim_unused_channel(true);
    dma_tx_ch1 = dma_claim_unused_channel(true);

    // --- RX PING DMA Configuration ---
    dma_channel_config rx_c0 = dma_channel_get_default_config(dma_rx_ch0);
    channel_config_set_transfer_data_size(&rx_c0, DMA_SIZE_32);
    channel_config_set_read_increment(&rx_c0, false);
    channel_config_set_write_increment(&rx_c0, true);
    channel_config_set_dreq(&rx_c0, pio_get_dreq(pio, sm, false)); 
    channel_config_set_chain_to(&rx_c0, dma_rx_ch1);
    dma_channel_configure(dma_rx_ch0, &rx_c0, audio_buffers[1], &pio->rxf[sm], SAMPLES_PER_BUFFER, false);

    // --- RX PONG DMA Configuration ---
    dma_channel_config rx_c1 = dma_channel_get_default_config(dma_rx_ch1);
    channel_config_set_transfer_data_size(&rx_c1, DMA_SIZE_32);
    channel_config_set_read_increment(&rx_c1, false);
    channel_config_set_write_increment(&rx_c1, true);
    channel_config_set_dreq(&rx_c1, pio_get_dreq(pio, sm, false));
    channel_config_set_chain_to(&rx_c1, dma_rx_ch0);
    dma_channel_configure(dma_rx_ch1, &rx_c1, audio_buffers[2], &pio->rxf[sm], SAMPLES_PER_BUFFER, false);

    // --- TX PING DMA Configuration ---
    dma_channel_config tx_c0 = dma_channel_get_default_config(dma_tx_ch0);
    channel_config_set_transfer_data_size(&tx_c0, DMA_SIZE_32);
    channel_config_set_read_increment(&tx_c0, true);
    channel_config_set_write_increment(&tx_c0, false);
    channel_config_set_dreq(&tx_c0, pio_get_dreq(pio, sm, true)); 
    channel_config_set_chain_to(&tx_c0, dma_tx_ch1);
    dma_channel_configure(dma_tx_ch0, &tx_c0, &pio->txf[sm], audio_buffers[2], SAMPLES_PER_BUFFER, false);

    // --- TX PONG DMA Configuration ---
    dma_channel_config tx_c1 = dma_channel_get_default_config(dma_tx_ch1);
    channel_config_set_transfer_data_size(&tx_c1, DMA_SIZE_32);
    channel_config_set_read_increment(&tx_c1, true);
    channel_config_set_write_increment(&tx_c1, false);
    channel_config_set_dreq(&tx_c1, pio_get_dreq(pio, sm, true));
    channel_config_set_chain_to(&tx_c1, dma_tx_ch0);
    dma_channel_configure(dma_tx_ch1, &tx_c1, &pio->txf[sm], audio_buffers[0], SAMPLES_PER_BUFFER, false);

    // 5. Interrupt Setup
    dma_channel_set_irq0_enabled(dma_rx_ch0, true);
    dma_channel_set_irq0_enabled(dma_rx_ch1, true);
    dma_channel_set_irq0_enabled(dma_tx_ch0, true);
    dma_channel_set_irq0_enabled(dma_tx_ch1, true);
    irq_set_exclusive_handler(DMA_IRQ_0, dma_handler);
    irq_set_enabled(DMA_IRQ_0, true);

    // Pre-fill TX FIFO to sync timing
    for (int i = 0; i < 4; i++) { pio_sm_put(pio, sm, 0); }

    // Start Hardware
    uint32_t start_mask = (1u << dma_rx_ch0) | (1u << dma_tx_ch0);

    process_index = 0;

    multicore_launch_core1(core1_entry);

    dma_start_channel_mask(start_mask);
    pio_sm_set_enabled(pio, sm, true);

   
    process_index = 0;
    int last_processed = -1;
    ControlCommand command;
    DisplaySnapshot snapshot;
    uint64_t last_snapshot_us = 0;
    // 6. Real-time DSP Loop
    while (true) {
      if (receive_control_command(&command)) {
    
        switch (command.type) {
          case CMD_SELECT_EFFECT:
          if (command.index >= 0 && command.index < TOTAL_EFFECTS) {
              current_effect = command.index;
          }
          
          break;

          case CMD_TOGGLE_BYPASS:
          set_current_effect_enabled(
              !get_current_effect_enabled()
          );
          break;


          case CMD_SET_EFFECT_SLOT:
            // Assign selected effect to a slot
           set_effect_slot(command.index, command.value);
           break;
            case CMD_TOGGLE_EFFECT_SLOT:
           // Toggle the effect assigned to this slot
            toggle_effect_slot(command.index);
            break;

            case CMD_SET_MASTER_MIX:
              set_master_mix((float)command.value / 1000.0f);
              break;

            case CMD_ADJUST_PARAMETER:
          adjust_effect_parameter(command.index, command.value);
          break;
        }   
      }
        if (process_index != last_processed) {
            last_processed = process_index;

          

            gpio_put(PIN_DEBUG_SW, 1); // Logic High: Processing started
            
            if (last_processed >= 0 && last_processed < NUM_BUFFERS) {
                int32_t *buf = audio_buffers[last_processed];

                // --- PIPELINE: 32-bit INT -> Float -> DSP -> 32-bit INT ---
                for (int i = 0; i < SAMPLES_PER_BUFFER; i++) {
                    // Convert to Float Normalized [-1.0, 1.0]
                    float sample_in = (float)buf[i] / 2147483648.0f;

                    // Execute current C++ effect from library
                    float sample_out = process_audio_frame(sample_in);

                    // Clamp to prevent wrap-around distortion
                    if (sample_out > 1.0f) sample_out = 1.0f;
                    if (sample_out < -1.0f) sample_out = -1.0f;
                    
                    // Convert back to 32-bit INT
                    buf[i] = (int32_t)(sample_out * 2147483647.0f);
                }
            }
            gpio_put(PIN_DEBUG_SW, 0); // Logic Low: Processing finished
        }

        uint64_t now_us = time_us_64();

        if (now_us - last_snapshot_us >= 100000) {
            create_display_snapshot(&snapshot);
            send_display_snapshot(&snapshot);
            last_snapshot_us = now_us;
        }
        tight_loop_contents();
    }
    return 0;
}