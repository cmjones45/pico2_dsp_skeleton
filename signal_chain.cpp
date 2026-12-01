#include "signal_chain.h"

// ============================================================================
// CONSTRUCTOR
// ============================================================================

SignalChain::SignalChain()
{
    effect_count = 0;
    for (int i = 0; i < MAX_CHAIN_EFFECTS; i++)
    {
        chain[i] = nullptr;
    }
}

// ============================================================================
// ADD EFFECT
// ============================================================================

bool SignalChain::addEffect(AudioEffect* effect)
{
    if (effect_count >= MAX_CHAIN_EFFECTS || effect == nullptr)
        return false;

    chain[effect_count] = effect;
    effect_count++;
    return true;
}

// ============================================================================
// REMOVE EFFECT
// ============================================================================

bool SignalChain::removeEffect(int index)
{
    if (index < 0 || index >= effect_count)
        return false;

    // Shift elements left
    for (int i = index; i < effect_count - 1; i++)
    {
        chain[i] = chain[i + 1];
    }

    chain[effect_count - 1] = nullptr;
    effect_count--;
    return true;
}

// ============================================================================
// MOVE EFFECT
// ============================================================================

bool SignalChain::moveEffect(int from_index, int to_index)
{
    if (from_index < 0 || from_index >= effect_count)
        return false;

    if (to_index < 0 || to_index >= effect_count)
        return false;

    if (from_index == to_index)
        return true;

    AudioEffect* effect = chain[from_index];

    if (from_index > to_index)
    {
        for (int i = from_index; i > to_index; i--)
        {
            chain[i] = chain[i - 1];
        }
    }
    else
    {
        for (int i = from_index; i < to_index; i++)
        {
            chain[i] = chain[i + 1];
        }
    }

    chain[to_index] = effect;
    return true;
}

// ============================================================================
// SWAP EFFECTS
// ============================================================================

bool SignalChain::swapEffects(int index1, int index2)
{
    if (index1 < 0 || index1 >= effect_count)
        return false;

    if (index2 < 0 || index2 >= effect_count)
        return false;

    AudioEffect* temp = chain[index1];
    chain[index1] = chain[index2];
    chain[index2] = temp;
    return true;
}

// ============================================================================
// REPLACE EFFECT
// ============================================================================

bool SignalChain::replaceEffect(int index, AudioEffect* new_effect)
{
    if (index < 0 || index >= effect_count || new_effect == nullptr)
        return false;

    chain[index] = new_effect;
    return true;
}

// ============================================================================
// CLEAR
// ============================================================================

void SignalChain::clear()
{
    for (int i = 0; i < effect_count; i++)
    {
        chain[i] = nullptr;
    }
    effect_count = 0;
}

// ============================================================================
// ENABLE / DISABLE EFFECT
// ============================================================================

bool SignalChain::setEffectEnabled(int index, bool enabled)
{
    if (index < 0 || index >= effect_count)
        return false;

    chain[index]->enabled = enabled;
    return true;
}

// ============================================================================
// GET EFFECT
// ============================================================================

AudioEffect* SignalChain::getEffect(int index)
{
    if (index < 0 || index >= effect_count)
        return nullptr;

    return chain[index];
}

// ============================================================================
// GET EFFECT COUNT
// ============================================================================

int SignalChain::getEffectCount()
{
    return effect_count;
}

// ============================================================================
// PROCESS AUDIO
// ============================================================================

float SignalChain::process(float input)
{
    float output = input;

    for (int i = 0; i < effect_count; i++)
    {
        if (chain[i] != nullptr && chain[i]->enabled)
        {
            output = chain[i]->process(output);
        }
    }

    return output;
}