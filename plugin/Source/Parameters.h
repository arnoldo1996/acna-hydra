#pragma once

#include <juce_core/juce_core.h>

#include <cmath>

namespace hydra::params
{
inline constexpr const char* flow = "flow";
inline constexpr const char* ripple = "ripple";
inline constexpr const char* turbulence = "turbulence";
inline constexpr const char* viscosity = "viscosity";
inline constexpr const char* pressure = "pressure";
inline constexpr const char* gravity = "gravity";
inline constexpr const char* depth = "depth";
inline constexpr const char* diffusion = "diffusion";
inline constexpr const char* tension = "tension";
inline constexpr const char* mix = "mix";

inline constexpr const char* bands = "bands";
inline constexpr const char* mode = "mode";
inline constexpr const char* resonance = "resonance";
inline constexpr const char* bandAmount = "bandAmount";
inline constexpr const char* filterFreq = "filterFreq";
inline constexpr const char* output = "output";

inline constexpr const char* fluidOn = "fluidOn";
inline constexpr const char* power = "power";
inline constexpr const char* animate = "animate";
inline constexpr const char* tempo = "tempo";

inline constexpr const char* lfoOn[2] = { "lfo1On", "lfo2On" };
inline constexpr const char* lfoRate[2] = { "lfo1Rate", "lfo2Rate" };
inline constexpr const char* lfoShape[2] = { "lfo1Shape", "lfo2Shape" };
inline constexpr const char* lfoDepth[2] = { "lfo1Depth", "lfo2Depth" };
inline constexpr const char* lfoPhase[2] = { "lfo1Phase", "lfo2Phase" };

inline constexpr const char* seqOn[2] = { "seq1On", "seq2On" };
inline constexpr const char* seqDepth[2] = { "seq1Depth", "seq2Depth" };
inline constexpr const char* seqSwing[2] = { "seq1Swing", "seq2Swing" };

inline constexpr const char* envOn = "envOn";
inline constexpr const char* envAttack = "envAttack";
inline constexpr const char* envRelease = "envRelease";
inline constexpr const char* envAmount = "envAmount";

inline constexpr const char* lfoPolarity[2] = { "lfo1Polarity", "lfo2Polarity" };
inline constexpr const char* seqPolarity[2] = { "seq1Polarity", "seq2Polarity" };
inline constexpr const char* envPolarity = "envPolarity";
inline constexpr const char* modAnim = "modAnim";

inline constexpr int numBandParams = 32;

inline juce::String band (int index)
{
    return "band" + juce::String (index + 1).paddedLeft ('0', 2);
}

inline float bandFrequency (int index, int count) noexcept
{
    if (count <= 1)
        return 20.0f;

    return 20.0f * std::pow (1000.0f, (float) index / (float) (count - 1));
}

inline juce::String formatFrequency (float hz)
{
    return hz >= 1000.0f ? juce::String (hz / 1000.0f, hz >= 10000.0f ? 1 : 2) + " kHz"
                         : juce::String (juce::roundToInt (hz)) + " Hz";
}

enum class ModSource
{
    lfo1 = 0,
    lfo2,
    seq1,
    seq2,
    env,
    count
};

enum class ModDest
{
    flow = 0,
    ripple,
    turbulence,
    viscosity,
    pressure,
    gravity,
    depth,
    diffusion,
    tension,
    mix,
    resonance,
    bandAmount,
    filterFreq,
    bandGain,
    count
};

inline constexpr int numModSources = (int) ModSource::count;
inline constexpr int numModDestinations = (int) ModDest::count;

inline const char* modSourceName (ModSource source) noexcept
{
    switch (source)
    {
        case ModSource::lfo1: return "LFO 1";
        case ModSource::lfo2: return "LFO 2";
        case ModSource::seq1: return "SEQ 1";
        case ModSource::seq2: return "SEQ 2";
        case ModSource::env:  return "ENV";
        default:              return "Source";
    }
}

inline const char* modDestName (ModDest destination) noexcept
{
    switch (destination)
    {
        case ModDest::flow:       return "Flow";
        case ModDest::ripple:     return "Ripple";
        case ModDest::turbulence: return "Turbulence";
        case ModDest::viscosity:  return "Viscosity";
        case ModDest::pressure:   return "Pressure";
        case ModDest::gravity:    return "Gravity";
        case ModDest::depth:      return "Depth";
        case ModDest::diffusion:  return "Diffusion";
        case ModDest::tension:    return "Surface Tension";
        case ModDest::mix:        return "Mix";
        case ModDest::resonance:  return "Resonance";
        case ModDest::bandAmount: return "Band Amount";
        case ModDest::filterFreq: return "Master Frequency";
        case ModDest::bandGain:   return "Band Gain";
        default:                  return "Control";
    }
}

inline const char* modDestParameterID (ModDest destination) noexcept
{
    switch (destination)
    {
        case ModDest::flow:       return flow;
        case ModDest::ripple:     return ripple;
        case ModDest::turbulence: return turbulence;
        case ModDest::viscosity:  return viscosity;
        case ModDest::pressure:   return pressure;
        case ModDest::gravity:    return gravity;
        case ModDest::depth:      return depth;
        case ModDest::diffusion:  return diffusion;
        case ModDest::tension:    return tension;
        case ModDest::mix:        return mix;
        case ModDest::resonance:  return resonance;
        case ModDest::bandAmount: return bandAmount;
        case ModDest::filterFreq: return filterFreq;
        default:                  return nullptr;
    }
}

inline ModDest modDestForParameterID (const juce::String& parameterID) noexcept
{
    if (parameterID == flow)       return ModDest::flow;
    if (parameterID == ripple)     return ModDest::ripple;
    if (parameterID == turbulence) return ModDest::turbulence;
    if (parameterID == viscosity)  return ModDest::viscosity;
    if (parameterID == pressure)   return ModDest::pressure;
    if (parameterID == gravity)    return ModDest::gravity;
    if (parameterID == depth)      return ModDest::depth;
    if (parameterID == diffusion)  return ModDest::diffusion;
    if (parameterID == tension)    return ModDest::tension;
    if (parameterID == mix)        return ModDest::mix;
    if (parameterID == resonance)  return ModDest::resonance;
    if (parameterID == bandAmount) return ModDest::bandAmount;
    if (parameterID == filterFreq) return ModDest::filterFreq;
    return ModDest::count;
}

struct ModulationVisual
{
    bool active = false;
    float base = 0.0f;
    float current = 0.0f;
    float minimum = 0.0f;
    float maximum = 0.0f;
};
} // namespace hydra::params
