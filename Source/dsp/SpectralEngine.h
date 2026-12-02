#pragma once

#include "Biquad.h"

#include <juce_audio_basics/juce_audio_basics.h>

#include <array>
#include <vector>

namespace hydra
{
class SpectralEngine
{
public:
    static constexpr int maxBands = 32;

    SpectralEngine();

    void prepare (double sampleRate, int maximumBlockSize, int numChannels);
    void reset();
    void setBandCount (int newCount);
    int getBandCount() const noexcept { return bandCount; }

    void process (juce::AudioBuffer<float>& buffer,
                  const float* targetGainsDb,
                  int numBands,
                  float resonance,
                  float mixAmount,
                  int filterMode,
                  float outputGainDb,
                  float filterFrequency);

    static float bandCentre (int index, int count) noexcept;

private:
    void updateMasterFilter (int mode, float resonance, float frequency);
    float processComb (int channel, float input) noexcept;
    void updateCombDelay (float frequency);

    double sampleRate = 44100.0;
    int blockSize = 512;
    int numChannels = 2;
    int bandCount = 32;

    std::array<Biquad, maxBands> bands;
    Biquad master;
    std::array<float, maxBands> currentGainDb {};
    std::array<float, maxBands> targetGainDb {};

    juce::AudioBuffer<float> dryBuffer;
    std::array<std::vector<float>, 2> combBuffers;
    int combWrite = 0;
    int combDelaySamples = 1;

    float currentMix = 0.5f;
    float currentOutputGain = 1.0f;
    int lastMode = -1;
    float lastResonance = -1.0f;
    float lastFilterFrequency = -1.0f;
    int lastBandCount = -1;

    JUCE_LEAK_DETECTOR (SpectralEngine)
};
} // namespace hydra
