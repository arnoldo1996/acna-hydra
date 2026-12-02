#include "../Source/PluginProcessor.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <cmath>
#include <iostream>

namespace
{
constexpr double testSampleRate = 48000.0;
constexpr int blockSize = 512;

void setParameter (hydra::HydraAudioProcessor& processor, const juce::String& id, float plainValue)
{
    if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (
            processor.getValueTreeState().getParameter (id)))
        ranged->setValueNotifyingHost (ranged->convertTo0to1 (plainValue));
}

bool finiteBuffer (const juce::AudioBuffer<float>& buffer)
{
    for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
        for (int i = 0; i < buffer.getNumSamples(); ++i)
            if (! std::isfinite (buffer.getSample (ch, i)))
                return false;
    return true;
}

double rms (const juce::AudioBuffer<float>& buffer)
{
    double sum = 0.0;
    int count = 0;
    for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
        for (int i = 0; i < buffer.getNumSamples(); ++i)
        {
            const double v = buffer.getSample (ch, i);
            sum += v * v;
            ++count;
        }
    return std::sqrt (sum / std::max (1, count));
}

bool run()
{
    hydra::HydraAudioProcessor processor;
    processor.setPlayConfigDetails (2, 2, testSampleRate, blockSize);
    processor.prepareToPlay (testSampleRate, blockSize);
    processor.setCurrentProgram (37); // Init Fluid
    juce::Thread::sleep (180);

    juce::AudioBuffer<float> source (2, blockSize);
    for (int ch = 0; ch < 2; ++ch)
        for (int i = 0; i < blockSize; ++i)
            source.setSample (ch, i, (float) (0.25 * std::sin (2.0 * juce::MathConstants<double>::pi
                                                              * 1000.0 * (double) i / testSampleRate)));

    // Neutral Init Fluid should be a unity insert.
    setParameter (processor, hydra::params::mix, 0.5f);
    setParameter (processor, hydra::params::output, 0.0f);
    juce::AudioBuffer<float> neutral = source;
    juce::MidiBuffer midi;
    processor.processBlock (neutral, midi);
    if (! finiteBuffer (neutral))
    {
        std::cerr << "Neutral render produced non-finite samples\n";
        return false;
    }

    float maxNeutralError = 0.0f;
    for (int ch = 0; ch < 2; ++ch)
        for (int i = 0; i < blockSize; ++i)
            maxNeutralError = std::max (maxNeutralError, std::abs (neutral.getSample (ch, i) - source.getSample (ch, i)));
    std::cout << "neutral max error: " << maxNeutralError << "\n";
    if (maxNeutralError > 1.0e-4f)
    {
        std::cerr << "Init Fluid is not a neutral insert\n";
        return false;
    }

    // Dry/wet at 0% must be exact dry after the short crossfade settles.
    setParameter (processor, hydra::params::mix, 0.0f);
    juce::AudioBuffer<float> dry = source;
    for (int block = 0; block < 3; ++block)
    {
        dry = source;
        processor.processBlock (dry, midi);
    }
    float maxDryError = 0.0f;
    for (int ch = 0; ch < 2; ++ch)
        for (int i = 0; i < blockSize; ++i)
            maxDryError = std::max (maxDryError, std::abs (dry.getSample (ch, i) - source.getSample (ch, i)));
    std::cout << "dry max error: " << maxDryError << "\n";
    if (maxDryError > 1.0e-6f)
    {
        std::cerr << "Dry/wet at 0% is not exact dry\n";
        return false;
    }

    // Bypass must leave the buffer untouched.
    setParameter (processor, hydra::params::power, 0.0f);
    juce::AudioBuffer<float> bypassed = source;
    processor.processBlock (bypassed, midi);
    float maxBypassError = 0.0f;
    for (int ch = 0; ch < 2; ++ch)
        for (int i = 0; i < blockSize; ++i)
            maxBypassError = std::max (maxBypassError, std::abs (bypassed.getSample (ch, i) - source.getSample (ch, i)));
    std::cout << "bypass max error: " << maxBypassError << "\n";
    if (maxBypassError > 1.0e-7f)
    {
        std::cerr << "Bypass is not bit-transparent\n";
        return false;
    }
    setParameter (processor, hydra::params::power, 1.0f);
    setParameter (processor, hydra::params::mix, 0.8f);

    // Exercise the full factory bank, including fluid and spatial modulation.
    for (int preset = 0; preset < hydra::factoryPresetCount; ++preset)
    {
        processor.setCurrentProgram (preset);
        juce::Thread::sleep (40);

        juce::AudioBuffer<float> test = source;
        for (int block = 0; block < 12; ++block)
        {
            test = source;
            processor.processBlock (test, midi);
            if (! finiteBuffer (test))
            {
                std::cerr << "Non-finite output on preset " << preset << " ("
                          << processor.getPresetName (preset) << ")\n";
                return false;
            }
        }

        const double level = rms (test);
        if (level > 4.0 || level < 0.0)
        {
            std::cerr << "Unreasonable output level on preset " << preset << ": " << level << "\n";
            return false;
        }
    }

    std::cout << "preset bank: 40/40 rendered\n";

    // Source polarity: bipolar spans -depth..+depth, unipolar spans 0..depth.
    setParameter (processor, hydra::params::lfoOn[0], 1.0f);
    setParameter (processor, hydra::params::lfoDepth[0], 1.0f);
    setParameter (processor, hydra::params::lfoPolarity[0], 1.0f); // Bipolar
    for (int block = 0; block < 4; ++block)
    {
        juce::AudioBuffer<float> test = source;
        processor.processBlock (test, midi);
    }
    const float bipolarMin = processor.getSourceMinimum (hydra::params::ModSource::lfo1);
    const float bipolarMax = processor.getSourceMaximum (hydra::params::ModSource::lfo1);
    const float bipolarCurrent = processor.getSourceCurrent (hydra::params::ModSource::lfo1);
    std::cout << "LFO bipolar range: " << bipolarMin << ".." << bipolarMax
              << " current=" << bipolarCurrent << "\n";
    if (std::abs (bipolarMin + 1.0f) > 0.01f || std::abs (bipolarMax - 1.0f) > 0.01f
        || bipolarCurrent < -1.01f || bipolarCurrent > 1.01f)
    {
        std::cerr << "Bipolar source range is wrong\n";
        return false;
    }

    setParameter (processor, hydra::params::lfoPolarity[0], 0.0f); // Unipolar
    for (int block = 0; block < 4; ++block)
    {
        juce::AudioBuffer<float> test = source;
        processor.processBlock (test, midi);
    }
    const float unipolarMin = processor.getSourceMinimum (hydra::params::ModSource::lfo1);
    const float unipolarMax = processor.getSourceMaximum (hydra::params::ModSource::lfo1);
    const float unipolarCurrent = processor.getSourceCurrent (hydra::params::ModSource::lfo1);
    std::cout << "LFO unipolar range: " << unipolarMin << ".." << unipolarMax
              << " current=" << unipolarCurrent << "\n";
    if (std::abs (unipolarMin) > 0.01f || std::abs (unipolarMax - 1.0f) > 0.01f
        || unipolarCurrent < -0.01f || unipolarCurrent > 1.01f)
    {
        std::cerr << "Unipolar source range is wrong\n";
        return false;
    }

    // State round-trip, with the parameters pluginval exercises most aggressively.
    setParameter (processor, hydra::params::fluidOn, 0.0f);
    setParameter (processor, hydra::params::lfoOn[1], 0.0f);
    setParameter (processor, hydra::params::seqOn[1], 0.0f);
    juce::MemoryBlock state;
    processor.getStateInformation (state);

    setParameter (processor, hydra::params::fluidOn, 1.0f);
    setParameter (processor, hydra::params::lfoOn[1], 1.0f);
    setParameter (processor, hydra::params::seqOn[1], 1.0f);
    processor.setStateInformation (state.getData(), (int) state.getSize());

    auto raw = [&processor] (const char* id)
    {
        return processor.getValueTreeState().getRawParameterValue (id)->load();
    };
    std::cout << "restored fluidOn=" << raw (hydra::params::fluidOn)
              << " lfo2On=" << raw (hydra::params::lfoOn[1])
              << " seq2On=" << raw (hydra::params::seqOn[1]) << "\n";
    if (raw (hydra::params::fluidOn) > 0.1f
        || raw (hydra::params::lfoOn[1]) > 0.1f
        || raw (hydra::params::seqOn[1]) > 0.1f)
    {
        std::cerr << "State round-trip failed\n";
        return false;
    }

    // Modulation routing must survive state save/restore.
    processor.setModulationAmount (hydra::params::ModDest::bandGain, hydra::params::ModSource::lfo1, 0.45f);
    processor.setModulationAmount (hydra::params::ModDest::mix, hydra::params::ModSource::env, -0.75f);
    juce::MemoryBlock routedState;
    processor.getStateInformation (routedState);
    processor.clearAllModulation();
    processor.setStateInformation (routedState.getData(), (int) routedState.getSize());
    const float bandGainRoute = processor.getModulationAmount (hydra::params::ModDest::bandGain,
                                                               hydra::params::ModSource::lfo1);
    const float mixRoute = processor.getModulationAmount (hydra::params::ModDest::mix,
                                                          hydra::params::ModSource::env);
    std::cout << "restored routes bandGain/lfo1=" << bandGainRoute << " mix/env=" << mixRoute << "\n";
    if (std::abs (bandGainRoute - 0.45f) > 0.001f || std::abs (mixRoute + 0.75f) > 0.001f)
    {
        std::cerr << "Modulation routing state round-trip failed\n";
        return false;
    }

    std::cout << "fluid energy: " << processor.getFluidEnergy() << "\n";
    std::cout << "SELFTEST PASS\n";
    return true;
}
} // namespace

int main()
{
    juce::ScopedJuceInitialiser_GUI init;
    try
    {
        return run() ? 0 : 1;
    }
    catch (const std::exception& e)
    {
        std::cerr << "Exception: " << e.what() << "\n";
        return 2;
    }
}
