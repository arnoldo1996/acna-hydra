#include "SpectralEngine.h"

#include <algorithm>
#include <cmath>

namespace hydra
{
namespace
{
constexpr float pi = 3.14159265358979323846f;

float clampf (float v, float lo, float hi) noexcept
{
    return std::min (hi, std::max (lo, v));
}
} // namespace

SpectralEngine::SpectralEngine()
{
    currentGainDb.fill (0.0f);
    targetGainDb.fill (0.0f);
}

float SpectralEngine::bandCentre (int index, int count) noexcept
{
    if (count <= 1)
        return 20.0f;

    const float t = (float) index / (float) (count - 1);
    return 20.0f * std::pow (1000.0f, t);
}

void SpectralEngine::prepare (double newSampleRate, int maximumBlockSize, int channels)
{
    sampleRate = std::max (8000.0, newSampleRate);
    blockSize = std::max (1, maximumBlockSize);
    numChannels = std::clamp (channels, 1, 2);

    dryBuffer.setSize (numChannels, blockSize, false, false, true);
    dryBuffer.clear();

    const int combSize = juce::nextPowerOfTwo ((int) std::ceil (sampleRate * 0.05) + 4);
    for (auto& buffer : combBuffers)
        buffer.assign ((size_t) combSize, 0.0f);

    updateCombDelay (1000.0f);
    reset();
    currentMix = 0.5f;
    currentOutputGain = 1.0f;
    lastMode = -1;
    lastResonance = -1.0f;
    lastFilterFrequency = -1.0f;
    lastBandCount = -1;
}

void SpectralEngine::reset()
{
    for (auto& band : bands)
        band.reset();
    master.reset();
    for (auto& buffer : combBuffers)
        std::fill (buffer.begin(), buffer.end(), 0.0f);
    combWrite = 0;
}

void SpectralEngine::setBandCount (int newCount)
{
    const int n = std::clamp (newCount, 8, maxBands);
    if (n == bandCount)
        return;

    bandCount = n;
    for (auto& band : bands)
        band.reset();
    lastBandCount = -1;
}

void SpectralEngine::updateCombDelay (float frequency)
{
    if (combBuffers[0].empty())
        return;

    const int maximum = (int) combBuffers[0].size() - 2;
    const float safeFrequency = std::clamp (frequency, 20.0f, 20000.0f);
    combDelaySamples = std::clamp ((int) std::round (sampleRate / safeFrequency), 1, std::max (1, maximum));
}

void SpectralEngine::updateMasterFilter (int mode, float resonance, float frequency)
{
    const float cutoff = std::clamp (frequency, 20.0f, 20000.0f);
    if (mode == lastMode
        && std::abs (resonance - lastResonance) < 0.001f
        && std::abs (cutoff - lastFilterFrequency) < 0.01f)
        return;

    lastMode = mode;
    lastResonance = resonance;
    lastFilterFrequency = cutoff;

    const float bandQ = 0.7f + std::clamp (resonance, 0.0f, 1.0f) * 4.0f;

    switch (mode)
    {
        case 0:
            master.setLowPass (sampleRate, cutoff, 0.707);
            break;
        case 1:
            master.setHighPass (sampleRate, cutoff, 0.707);
            break;
        case 2:
            master.setBandPass (sampleRate, cutoff, bandQ);
            break;
        case 4:
            master.setNotch (sampleRate, cutoff, bandQ);
            break;
        case 5:
            master.setPeaking (sampleRate, cutoff, 0.9, 0.0);
            updateCombDelay (cutoff);
            break;
        case 6:
            master.setPeaking (sampleRate, cutoff, bandQ, 6.0);
            break;
        case 3:
        default:
            master.setPeaking (sampleRate, cutoff, 0.9, 0.0);
            break;
    }
}

float SpectralEngine::processComb (int channel, float input) noexcept
{
    auto& buffer = combBuffers[(size_t) (channel & 1)];
    if (buffer.empty())
        return input;

    const int size = (int) buffer.size();
    int readIndex = combWrite - combDelaySamples;
    if (readIndex < 0)
        readIndex += size;

    const float delayed = buffer[(size_t) readIndex];
    buffer[(size_t) combWrite] = std::tanh (input + delayed * 0.42f);
    return input + delayed * 0.38f;
}

void SpectralEngine::process (juce::AudioBuffer<float>& buffer,
                              const float* targetGainsDb,
                              int numBands,
                              float resonance,
                              float mixAmount,
                              int filterMode,
                              float outputGainDb,
                              float filterFrequency)
{
    const int n = buffer.getNumSamples();
    const int channels = std::min (buffer.getNumChannels(), 2);
    if (n <= 0 || channels <= 0)
        return;

    const int activeBands = std::clamp (numBands, 8, maxBands);
    if (activeBands != bandCount)
        setBandCount (activeBands);

    if (activeBands != lastBandCount)
    {
        for (int b = 0; b < activeBands; ++b)
            currentGainDb[(size_t) b] = clampf (targetGainsDb[b], -36.0f, 24.0f);
        lastBandCount = activeBands;
    }

    for (int b = 0; b < activeBands; ++b)
        targetGainDb[(size_t) b] = clampf (targetGainsDb[b], -36.0f, 24.0f);

    updateMasterFilter (filterMode, resonance, filterFrequency);

    const int copyChannels = std::min (channels, dryBuffer.getNumChannels());
    for (int ch = 0; ch < copyChannels; ++ch)
        dryBuffer.copyFrom (ch, 0, buffer, ch, 0, n);

    const float mixStart = currentMix;
    const float mixEnd = clampf (mixAmount, 0.0f, 1.0f);
    const float gainStart = currentOutputGain;
    const float gainEnd = std::pow (10.0f, outputGainDb / 20.0f);

    const float q = 0.76f + clampf (resonance, 0.0f, 1.0f) * 3.8f;
    constexpr int subBlock = 32;

    for (int pos = 0; pos < n; pos += subBlock)
    {
        const int len = std::min (subBlock, n - pos);
        const float smoothing = 1.0f - std::exp (-(float) len / ((float) sampleRate * 0.025f));

        for (int b = 0; b < activeBands; ++b)
        {
            const float target = targetGainDb[(size_t) b];
            currentGainDb[(size_t) b] += (target - currentGainDb[(size_t) b]) * smoothing;
            const float frequency = bandCentre (b, activeBands);
            bands[(size_t) b].setPeaking (sampleRate, frequency, q, currentGainDb[(size_t) b]);
        }

        for (int i = 0; i < len; ++i)
        {
            const float t = n > 1 ? (float) (pos + i) / (float) (n - 1) : 1.0f;
            const float mix = mixStart + (mixEnd - mixStart) * t;
            const float dryGain = 1.0f - mix;
            const float wetGain = mix;
            const float outGain = gainStart + (gainEnd - gainStart) * t;

            const bool useComb = filterMode == 5;

            for (int ch = 0; ch < channels; ++ch)
            {
                const float input = buffer.getSample (ch, pos + i);
                float wet = input;
                for (int b = 0; b < activeBands; ++b)
                    wet = bands[(size_t) b].process (ch, wet);
                wet = master.process (ch, wet);
                if (useComb)
                    wet = processComb (ch, wet);

                const float dry = dryBuffer.getSample (ch, pos + i);
                buffer.setSample (ch, pos + i, dry * dryGain + wet * wetGain * outGain);
            }

            if (useComb)
                combWrite = (combWrite + 1) % (int) combBuffers[0].size();
        }
    }

    currentMix = mixEnd;
    currentOutputGain = gainEnd;
}
} // namespace hydra
