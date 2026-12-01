/* ============================================================================
 * ECHOFORGE DSP ARCHITECTURE: NORMALIZED FLOATING-POINT PIPELINE
 * ============================================================================
 * REASONING:
 * 1. BIT-AGNOSTIC DESIGN: 
 * By returning and accepting floats normalized between [-1.0, 1.0], the 
 * core DSP logic is decoupled from hardware bit-depth. Whether we use 
 * 16-bit (current SDK), 24-bit (hardware target), or 32-bit audio, these 
 * functions remain mathematically identical.
 *
 * 2. SAMPLING FLEXIBILITY:
 * This allows us to change our sampling bit-rate or hardware interface 
 * (e.g., swapping a 16-bit DAC for a 24-bit DAC) by simply updating the 
 * scaling factor in the I2S handler. The effects code never needs "surgery."
 *
 * 3. HEADROOM & PRECISION:
 * Floating-point math prevents "integer wrap-around" errors mid-calculation. 
 * Internal signals can exceed 1.0 (clipping range) during processing without 
 * losing data, allowing for complex multi-effect stacking before the 
 * final "Master Clamp" is applied at the DAC output.
 * ============================================================================
 */
#include "audio_effects.h"
#include <math.h>
#include <cstdio>

// ---------------------------------------------------------
// 1. CLEAN BYPASS CLASS
// ---------------------------------------------------------
class BypassEffect : public AudioEffect {
public:
    BypassEffect() {
        name = "Clean Bypass";
        // No parameters needed, so we set them to nullptr
        knob_names[0] = "N/A"; params[0] = nullptr;
        knob_names[1] = "N/A"; params[1] = nullptr;
        knob_names[2] = "N/A"; params[2] = nullptr;
    }

    float process(float input) override {
        // Pure mathematical transparency
        return input; 
    }
};
// ---------------------------------------------------------
// 2. FUZZ EFFECT CLASS
// ---------------------------------------------------------
class FuzzEffect : public AudioEffect {
public:
    float gain = 5.0f;
    float threshold = 0.8f;

    FuzzEffect() {
        name = "Fuzz Distortion";
        knob_names[0] = "Gain";      params[0] = &gain;
        knob_names[1] = "Threshold"; params[1] = &threshold;
        knob_names[2] = "N/A";       params[2] = nullptr;
        
        min_vals[0] = 1.0f;  max_vals[0] = 20.0f;
        min_vals[1] = 0.1f;  max_vals[1] = 1.0f;
    }

    float process(float input) override {
        float boosted = input * gain;
        if (boosted > threshold)  return threshold;
        if (boosted < -threshold) return -threshold;
        return boosted;
    }
};

// ---------------------------------------------------------
// 3. BITCRUSH EFFECT CLASS
// ---------------------------------------------------------
class BitcrushEffect : public AudioEffect {
public:
    float bits = 4.0f; // Stored as float for knob logic

    BitcrushEffect() {
        name = "Bitcrusher";
        knob_names[0] = "Bit Depth"; params[0] = &bits;
        knob_names[1] = "N/A";       params[1] = nullptr;
        knob_names[2] = "N/A";       params[2] = nullptr;

        min_vals[0] = 1.0f;  max_vals[0] = 16.0f;
    }

    float process(float input) override {
        float levels = powf(2.0f, roundf(bits));
        return roundf(input * levels) / levels;
    }
};

// ---------------------------------------------------------
// 4. DELAY EFFECT CLASS
// ---------------------------------------------------------
class DelayEffect : public AudioEffect {
private:
    static const int MAX_SAMPLES = 48000;
    float buffer[MAX_SAMPLES] = {0.0f};
    int write_ptr = 0;

public:
    float feedback = 0.5f;
    float mix = 0.4f;
    float time = 0.25f;

    DelayEffect() {
        name = "Variable Delay";
        knob_names[0] = "Feedback"; params[0] = &feedback;
        knob_names[1] = "Mix";      params[1] = &mix;
        knob_names[2] = "Time";     params[2] = &time;

        min_vals[0] = 0.0f;   max_vals[0] = 0.95f;
        min_vals[1] = 0.0f;   max_vals[1] = 1.0f;
        min_vals[2] = 0.05f;  max_vals[2] = 1.0f;
    }

    float process(float input) override {
        int offset = (int)(time * 48000.0f);
        if (offset >= MAX_SAMPLES) offset = MAX_SAMPLES - 1;

        int read_ptr = (write_ptr - offset + MAX_SAMPLES) % MAX_SAMPLES;
        float delayed_sample = buffer[read_ptr];
        
        buffer[write_ptr] = input + (delayed_sample * feedback);
        write_ptr = (write_ptr + 1) % MAX_SAMPLES;

        return (input * (1.0f - mix)) + (delayed_sample * mix);
    }
};
// ---------------------------------------------------------
// 5. TREMOLO EFFECT CLASS
// ---------------------------------------------------------
class TremoloEffect : public AudioEffect {
private:
    float phase = 0.0f;
    const float PI_2 = 6.28318530718f;

public:
    float frequency = 5.0f; // Speed in Hz
    float depth = 0.8f;     // Intensity (0.0 to 1.0)

    TremoloEffect() {
        name = "Classic Tremolo";
        knob_names[0] = "Speed";  params[0] = &frequency;
        knob_names[1] = "Depth";  params[1] = &depth;
        knob_names[2] = "N/A";    params[2] = nullptr;

        min_vals[0] = 0.5f;  max_vals[0] = 15.0f; // 0.5Hz to 15Hz
        min_vals[1] = 0.0f;  max_vals[1] = 1.0f;
    }

    float process(float input) override {
        // 1. Calculate LFO value (oscillates between -1.0 and 1.0)
        float lfo = sinf(phase);

        // 2. Map LFO to gain multiplier (oscillates between [1.0 - depth] and 1.0)
        // If depth is 1.0, it goes from 0.0 to 1.0 (Full cut)
        // If depth is 0.5, it goes from 0.5 to 1.0 (Subtle)
        float multiplier = 1.0f - (depth * 0.5f * (1.0f + lfo));

        // 3. Advance phase based on frequency and sample rate (48828.125 Hz)
        phase += (PI_2 * frequency) / 48828.125f;
        if (phase >= PI_2) phase -= PI_2;

        return input * multiplier;
    }
};

// ---------------------------------------------------------
// 1-5: The Staples
// ---------------------------------------------------------
// (Bypass, Fuzz, Bitcrush, Delay, Tremolo - You already have these)

// 6. TUBE OVERDRIVE (Soft Clipping)
class OverdriveEffect : public AudioEffect {
public:
    float drive = 2.0f;
    OverdriveEffect() {
        name = "Tube Overdrive";
        knob_names[0] = "Drive"; params[0] = &drive;
        min_vals[0] = 1.0f; max_vals[0] = 10.0f;
    }
    float process(float input) override {
        float x = input * drive;
        return (x > 1.0f) ? 0.66f : (x < -1.0f) ? -0.66f : x - (x*x*x/3.0f);
    }
};

// 7. CHORUS (Short Modulated Delay)
class ChorusEffect : public AudioEffect {
    float buf[2048] = {0}; int p = 0; float ph = 0;
public:
    float rate = 1.5f; float depth = 0.5f;
    ChorusEffect() {
        name = "Chorus";
        knob_names[0] = "Rate"; params[0] = &rate;
        knob_names[1] = "Depth"; params[1] = &depth;
        min_vals[0] = 0.1f; max_vals[0] = 5.0f;
        min_vals[1] = 0.0f; max_vals[1] = 1.0f;
    }
    float process(float input) override {
        float mod = (sinf(ph) + 1.0f) * 10.0f * depth;
        ph += (6.28f * rate) / 48828.0f;
        if (ph > 6.28f) ph -= 6.28f;
        buf[p] = input;
        float out = buf[(p - 100 - (int)mod + 2048) % 2048];
        p = (p + 1) % 2048;
        return (input + out) * 0.5f;
    }
};

// 8. FLANGER (Very Short Modulated Delay + Feedback)
class FlangerEffect : public AudioEffect {
    float buf[512] = {0}; int p = 0; float ph = 0;
public:
    float feedback = 0.7f;
    FlangerEffect() {
        name = "Flanger";
        knob_names[0] = "Feedback"; params[0] = &feedback;
        min_vals[0] = 0.0f; max_vals[0] = 0.95f;
    }
    float process(float input) override {
        float mod = (sinf(ph) + 1.0f) * 5.0f;
        ph += (0.5f * 6.28f) / 48828.0f;
        buf[p] = input + (buf[(p - 5 - (int)mod + 512) % 512] * feedback);
        float out = buf[(p - 5 - (int)mod + 512) % 512];
        p = (p + 1) % 512;
        return (input + out) * 0.5f;
    }
};

// 9. VIBRATO (Pitch Modulation)
class VibratoEffect : public AudioEffect {
    float buf[1024] = {0}; int p = 0; float ph = 0;
public:
    float rate = 5.0f; float depth = 0.5f;
    VibratoEffect() {
        name = "Vibrato";
        knob_names[0] = "Rate"; params[0] = &rate;
        knob_names[1] = "Depth"; params[1] = &depth;
        min_vals[0] = 0.5f; max_vals[0] = 10.0f;
        min_vals[1] = 0.0f; max_vals[1] = 1.0f;
    }
    float process(float input) override {
        float mod = (sinf(ph) + 1.0f) * 20.0f * depth;
        ph += (6.28f * rate) / 48828.0f;
        buf[p] = input;
        float out = buf[(p - 50 - (int)mod + 1024) % 1024];
        p = (p + 1) % 1024;
        return out;
    }
};

// 10. RING MODULATOR (Robot Sound)
class RingModEffect : public AudioEffect {
    float ph = 0;
public:
    float freq = 440.0f;
    RingModEffect() {
        name = "Ring Modulator";
        knob_names[0] = "Freq"; params[0] = &freq;
        min_vals[0] = 20.0f; max_vals[0] = 2000.0f;
    }
    float process(float input) override {
        float carrier = sinf(ph);
        ph += (6.28f * freq) / 48828.0f;
        return input * carrier;
    }
};

// 11. AUTOWAH (Envelope Follower + Simple Filter)
class AutoWahEffect : public AudioEffect {
    float env = 0;
public:
    AutoWahEffect() { name = "AutoWah"; }
    float process(float input) override {
        env = (0.99f * env) + (0.01f * fabsf(input)); // Low pass the amplitude
        float cutoff = 0.1f + (env * 0.8f);
        static float lp = 0;
        lp += cutoff * (input - lp); // Simple One-pole filter
        return lp;
    }
};

// 12. WAVEFOLDER (West Coast Synthesis)
class WavefolderEffect : public AudioEffect {
public:
    float gain = 2.0f;
    WavefolderEffect() { name = "Wavefolder"; knob_names[0]="Gain"; params[0]=&gain; min_vals[0]=1.0f; max_vals[0]=10.0f; }
    float process(float input) override {
        float x = input * gain;
        // Recursive folding logic
        while (x > 1.0f || x < -1.0f) {
            if (x > 1.0f) x = 2.0f - x;
            if (x < -1.0f) x = -2.0f - x;
        }
        return x;
    }
};

// 13. OCTAVE DOWN (Zero-Crossing Tracker)
class OctaveDownEffect : public AudioEffect {
    bool state = false; bool last_sign = false;
public:
    OctaveDownEffect() { name = "Octave Down"; }
    float process(float input) override {
        bool sign = (input > 0);
        if (sign && !last_sign) state = !state;
        last_sign = sign;
        return state ? 0.5f : -0.5f; // Square wave sub
    }
};

// 14. HARD GATE (Noise Suppression)
class GateEffect : public AudioEffect {
public:
    float thresh = 0.05f;
    GateEffect() { name = "Noise Gate"; knob_names[0]="Thresh"; params[0]=&thresh; min_vals[0]=0.0f; max_vals[0]=0.2f; }
    float process(float input) override {
        return (fabsf(input) < thresh) ? 0.0f : input;
    }
};

// 15. BIT-FLIP (Digital Chaos)
class BitFlipEffect : public AudioEffect {
public:
    BitFlipEffect() { name = "Bit-Flip Distortion"; }
    float process(float input) override {
        int32_t x = (int32_t)(input * 2147483647.0f);
        x = x ^ 0x00FF0000; // Flip mid-bytes
        return (float)x / 2147483648.0f;
    }
};

// 16. BOOST (Pure Gain)
class BoostEffect : public AudioEffect {
public:
    float vol = 1.5f;
    BoostEffect() { name = "Clean Boost"; knob_names[0]="Level"; params[0]=&vol; min_vals[0]=1.0f; max_vals[0]=5.0f; }
    float process(float input) override { return input * vol; }
};

// 17. REVERSE DELAY (Half-Second Buffer)
class ReverseDelayEffect : public AudioEffect {
    float buf[24000] = {0}; int p = 0;
public:
    ReverseDelayEffect() { name = "Reverse Delay"; }
    float process(float input) override {
        buf[p] = input;
        float out = buf[23999 - p];
        p = (p + 1) % 24000;
        return (input * 0.5f) + (out * 0.5f);
    }
};

// 18. SQUARE WAVE SYNTH (Guitar to Synth)
class GuitarSynthEffect : public AudioEffect {
public:
    GuitarSynthEffect() { name = "Guitar Synth"; }
    float process(float input) override {
        return (input > 0) ? 0.4f : -0.4f;
    }
};

// 19. TREMOLO SQUARE (Hard Chop)
class ChopEffect : public AudioEffect {
    float ph = 0;
public:
    float rate = 4.0f;
    ChopEffect() { name = "Hard Chop"; knob_names[0]="Rate"; params[0]=&rate; min_vals[0]=1.0f; max_vals[0]=20.0f; }
    float process(float input) override {
        float lfo = (sinf(ph) > 0) ? 1.0f : 0.0f;
        ph += (6.28f * rate) / 48828.0f;
        return input * lfo;
    }
};

// 20. ASYMMETRIC CLIPPER (Vintage Overdrive)
class AsymClipEffect : public AudioEffect {
public:
    AsymClipEffect() { name = "Asymmetric Clip"; }
    float process(float input) override {
        float x = input * 4.0f;
        if (x > 0.8f) return 0.8f; // Positive clips hard
        if (x < -0.4f) return -0.4f + (x * 0.1f); // Negative clips soft
        return x;
    }
};

// 21. LO-FI TELEPHONE (Bandpass Filter)
class PhoneEffect : public AudioEffect {
    float lp = 0, hp = 0;
public:
    PhoneEffect() { name = "Telephone"; }
    float process(float input) override {
        lp += 0.2f * (input - lp);
        hp += 0.1f * (lp - hp);
        return lp - hp;
    }
};

// 22. TILT EQ (One Knob Tone)
class TiltEffect : public AudioEffect {
    float lp = 0;
public:
    float tilt = 0.5f;
    TiltEffect() { name = "Tilt EQ"; knob_names[0]="Tilt"; params[0]=&tilt; min_vals[0]=0.0f; max_vals[0]=1.0f; }
    float process(float input) override {
        lp += 0.1f * (input - lp);
        return (input * tilt) + (lp * (1.0f - tilt));
    }
};

// 23. STUTTER (Momentary Loop)
class StutterEffect : public AudioEffect {
    float buf[4000] = {0}; int p = 0;
public:
    StutterEffect() { name = "Stutter"; }
    float process(float input) override {
        static int count = 0;
        if (count < 2000) buf[p] = input;
        float out = buf[p];
        p = (p + 1) % 2000;
        count = (count + 1) % 4000;
        return out;
    }
};

// 24. DC OFFSET (Weird Harmonic Shift)
class OffsetEffect : public AudioEffect {
public:
    float off = 0.2f;
    OffsetEffect() { name = "DC Offset"; knob_names[0]="Bias"; params[0]=&off; min_vals[0]=-0.5f; max_vals[0]=0.5f; }
    float process(float input) override { return input + off; }
};

// 25. PANIC (Maximum Filth)
class PanicEffect : public AudioEffect {
public:
    PanicEffect() { name = "PANIC"; }
    float process(float input) override {
        return (input > 0.01f || input < -0.01f) ? (input > 0 ? 0.9f : -0.9f) : 0;
    }
};

// ---------------------------------------------------------
// LIBRARY REGISTRATION
// ---------------------------------------------------------

static BypassEffect eff0; static FuzzEffect eff1; static BitcrushEffect eff2; 
static DelayEffect eff3; static TremoloEffect eff4; static OverdriveEffect eff5;
static ChorusEffect eff6; static FlangerEffect eff7; static VibratoEffect eff8;
static RingModEffect eff9; static AutoWahEffect eff10; static WavefolderEffect eff11;
static OctaveDownEffect eff12; static GateEffect eff13; static BitFlipEffect eff14;
static BoostEffect eff15; static ReverseDelayEffect eff16; static GuitarSynthEffect eff17;
static ChopEffect eff18; static AsymClipEffect eff19; static PhoneEffect eff20;
static TiltEffect eff21; static StutterEffect eff22; static OffsetEffect eff23;
static PanicEffect eff24;

AudioEffect* effect_library[] = {
    &eff0, &eff1, &eff2, &eff3, &eff4, &eff5, &eff6, &eff7, &eff8, &eff9,
    &eff10, &eff11, &eff12, &eff13, &eff14, &eff15, &eff16, &eff17, &eff18, &eff19,
    &eff20, &eff21, &eff22, &eff23, &eff24
};

volatile int current_effect = 0;
const int TOTAL_EFFECTS = 25;


///////////////////////////////
// THREE-EFFECT SLOT SYSTEM
///////////////////////////////

// Slot 0 = Left footswitch
// Slot 1 = Middle footswitch
// Slot 2 = Right footswitch

static float master_mix = 1.0f; // Global wet/dry mix (0.0 to 1.0)

static int effect_slots[AUDIO_EFFECT_SLOTS] = {
    -1, -1, -1
};

static bool slot_enabled[AUDIO_EFFECT_SLOTS] = {
    false, false, false
};

extern "C" void set_master_mix(float mix) {
    if (mix < 0.0f) mix = 0.0f;
    if (mix > 1.0f) mix = 1.0f;
    master_mix = mix;
}

// Assign an effect to a slot

extern "C" void set_effect_slot(int slot, int effect_index)
{
    if (slot < 0 || slot >= AUDIO_EFFECT_SLOTS)
        return;

    if (effect_index < -1 || effect_index >= TOTAL_EFFECTS)
        return;

    // Keep the current ON/OFF state
    // if the assigned effect has not changed
    if (effect_slots[slot] == effect_index)
        return;

    // Assign the new effect
    effect_slots[slot] = effect_index;

    // Newly assigned effects start ON
    // Empty slots remain OFF
    slot_enabled[slot] = (effect_index != -1);
}


// Toggle the assigned effect ON or OFF
extern "C" void toggle_effect_slot(int slot)
{
    if (slot < 0 || slot >= AUDIO_EFFECT_SLOTS)
        return;

    // Ignore empty slots
    if (effect_slots[slot] == -1)
        return;

    slot_enabled[slot] = !slot_enabled[slot];
}

// Get the effect assigned to a slot
extern "C" int get_effect_slot(int slot)
{
    if (slot < 0 || slot >= AUDIO_EFFECT_SLOTS)
        return -1;

    return effect_slots[slot];
}

// Check whether the slot is enabled
extern "C" bool get_effect_slot_enabled(int slot)
{
    if (slot < 0 || slot >= AUDIO_EFFECT_SLOTS)
        return false;

    return slot_enabled[slot];
}


int get_total_effects()
{
    return TOTAL_EFFECTS;
}

const char* get_effect_name(int index)
{
    if (index < 0 || index >= TOTAL_EFFECTS)
        return "Unknown";

    return effect_library[index]->name;
}

// The Bridge function for your I2S/main loop
// extern "C" float process_audio_frame(float input) {
//     return effect_library[current_effect]->process(input);
// }
extern "C" void adjust_effect_parameter(int encoder_index, int direction) {

    // Check that the encoder index is valid (0-2)
    if (encoder_index < 0 || encoder_index >= 3) {
        return;
    }

    // Check that the selected effect is valid
    if (current_effect < 0 || current_effect >= TOTAL_EFFECTS) {
        return;
    }

    // Only accept clockwise or counterclockwise movement
    if (direction != 1 && direction != -1) {
        return;
    }

    // Get currently selected effect
    AudioEffect* effect = effect_library[current_effect];

    // Get the parameter controlled by this encoder
    float* parameter = effect->params[encoder_index];

    // Ignore unused parameters
    if (parameter == nullptr) {
        return;
    }

    // Get the parameter limits
    float minimum = effect->min_vals[encoder_index];
    float maximum = effect->max_vals[encoder_index];

    // Adjust by 1% of the parameter range
    float step = (maximum - minimum) / 100.0f;

    *parameter += direction * step;

    // Clamp parameter to its allowed range
    if (*parameter > maximum) {
        *parameter = maximum;
    }

    if (*parameter < minimum) {
        *parameter = minimum;
    }

    // Update coefficients when changing filter parameters
    if (current_effect == 25) {
        static_cast<PanicEffect*>(effect);
    }

}
    extern "C" const char* get_effect_name(void) {

    if (current_effect < 0 || current_effect >= TOTAL_EFFECTS) {
        return "Unknown";
    }

    return effect_library[current_effect]->name;
    }

extern "C" const char* get_parameter_name(int parameter_index) {

    // Check that the selected effect is valid
    if (current_effect < 0 || current_effect >= TOTAL_EFFECTS) {
        return "N/A";
    }

    // Check that the parameter index is valid (0-2)
    if (parameter_index < 0 || parameter_index >= 3) {
        return "N/A";
    }

    // Get the selected effect
    AudioEffect* effect = effect_library[current_effect];

    // Return the parameter name
    return effect->knob_names[parameter_index];
}

extern "C" float get_parameter_value(int parameter_index) {

    // Check that the selected effect is valid
    if (current_effect < 0 || current_effect >= TOTAL_EFFECTS) {
        return 0.0f;
    }

    // Check that the parameter index is valid
    if (parameter_index < 0 || parameter_index >= 3) {
        return 0.0f;
    }

    // Get the selected effect
    AudioEffect* effect = effect_library[current_effect];

    // Check whether this parameter exists
    if (effect->params[parameter_index] == nullptr) {
        return 0.0f;
    }

    // Return the current parameter value
    return *(effect->params[parameter_index]);
}

extern "C" void set_current_effect_enabled(bool enabled)
{
    if (current_effect < 0 || current_effect >= TOTAL_EFFECTS) {
        return;
    }

    AudioEffect* effect = effect_library[current_effect];

    if (effect != nullptr) {
        effect->setEnabled(enabled);
    }
}

extern "C" bool get_current_effect_enabled(void)
{
    // Check that the selected effect is valid
    if (current_effect < 0 || current_effect >= TOTAL_EFFECTS) {
        return false;
    }

    // Get the selected effect
    AudioEffect* effect = effect_library[current_effect];

    if (effect == nullptr) {
        return false;
    }

    // Return whether the effect is enabled
    return effect->isEnabled();
}


extern "C" float process_audio_frame(float input)
{
    float dry = input;
    float wet = input;
    //float output = input;

    // Process all three effect slots in order
    for (int slot = 0; slot < AUDIO_EFFECT_SLOTS; slot++)
    {
        int effect_index = effect_slots[slot];

        // Skip empty or invalid slots
        if (effect_index < 0 ||
            effect_index >= TOTAL_EFFECTS)
        {
            continue;
        }

        // Skip effects that are turned OFF
        if (!slot_enabled[slot])
        {
            continue;
        }

        AudioEffect* effect = effect_library[effect_index];

        if (effect == nullptr)
        {
            continue;
        }

        // Pass audio through the effect
        wet = effect->process(wet);
    }

    return dry + (wet - dry) * master_mix;
}




extern "C" void create_display_snapshot(DisplaySnapshot *snapshot) {

    // 1. Check for a valid pointer
    if (snapshot == nullptr) {
        return;
    }

    // 2. Get the currently selected effect
    int index = current_effect;

    // 3. Validate the effect index
    if (index < 0 || index >= TOTAL_EFFECTS) {
        return;
    }

    // 4. Get the selected effect
    AudioEffect* effect = effect_library[index];

    if (effect == nullptr) {
        return;
    }

    // 5. Copy the effect name
    snprintf(snapshot->effect_name,
             sizeof(snapshot->effect_name),
             "%s",
             effect->name ? effect->name : "Unknown");

    // 6. Copy all three parameter names and values
    for (int i = 0; i < 3; i++) {

        snprintf(snapshot->parameter_names[i],
                 sizeof(snapshot->parameter_names[i]),
                 "%s",
                 effect->knob_names[i] ? effect->knob_names[i] : "N/A");

        if (effect->params[i] != nullptr) {
            snapshot->parameter_values[i] = *(effect->params[i]);
        } else {
            snapshot->parameter_values[i] = 0.0f;
        }
    }

    // 7. Copy the effect bypass status
    snapshot->enabled = effect->isEnabled();
}

