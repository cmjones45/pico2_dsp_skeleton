/*
 * signal_chain.h - EchoForge V2 DSP Signal Chain Controller
 * Hardware: Raspberry Pi Pico 2 (RP2350)
 * Architecture: Floating-point pipeline with dynamic effect routing
 */

#ifndef SIGNAL_CHAIN_H
#define SIGNAL_CHAIN_H

#include "audio_effects.h"

#define MAX_CHAIN_EFFECTS 8

class SignalChain {
private:
    AudioEffect* chain[MAX_CHAIN_EFFECTS];
    int effect_count;

public:
    // Lifecycle & Initialization
    SignalChain();

    // Topology & Container Management
    bool addEffect(AudioEffect* effect);
    bool removeEffect(int index);
    bool moveEffect(int from_index, int to_index);
    bool swapEffects(int index1, int index2);
    bool replaceEffect(int index, AudioEffect* new_effect);
    void clear();

    // State & Parameter Control
    bool setEffectEnabled(int index, bool enabled);
    AudioEffect* getEffect(int index);
    int getEffectCount();

    // Real-Time Audio Processing
    float process(float input);
};

#endif // SIGNAL_CHAIN_H