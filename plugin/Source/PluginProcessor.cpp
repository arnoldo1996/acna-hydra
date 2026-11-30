#include "PluginProcessor.h"
#include "PluginEditor.h"

#include <algorithm>
#include <cmath>

namespace hydra
{
namespace
{
constexpr float pi = 3.14159265358979323846f;
constexpr float twoPi = 6.28318530717958647692f;

float clampf (float v, float lo, float hi) noexcept
{
    return std::min (hi, std::max (lo, v));
}

int bandCountFromParameter (float value) noexcept
{
    const int index = juce::jlimit (0, 2, juce::roundToInt (value));
    return index == 0 ? 8 : index == 1 ? 16 : 32;
}

float beatsPerCycleForRate (int index) noexcept
{
    switch (index)
    {
        case 0: return 4.0f;   // 1/1
        case 1: return 2.0f;   // 1/2
        case 2: return 1.0f;   // 1/4
        case 3: return 0.5f;   // 1/8
        case 4: return 0.25f;  // 1/16
        case 5: return 0.125f; // 1/32
        default: return 1.0f;
    }
}

float lfoShapeValue (int shape, float phase) noexcept
{
    const float p = phase - std::floor (phase);
    switch (shape)
    {
        case 1: return 1.0f - 4.0f * std::abs (p - 0.5f); // triangle
        case 2: return p * 2.0f - 1.0f;                    // saw
        case 3: return p < 0.5f ? 1.0f : -1.0f;            // square
        case 0:
        default: return std::sin (p * pi * 2.0f);
    }
}

juce::AudioParameterFloatAttributes percentAttributes()
{
    return juce::AudioParameterFloatAttributes().withStringFromValueFunction (
        [] (float value, int) { return juce::String (juce::roundToInt (value * 100.0f)) + "%"; });
}

juce::AudioParameterFloatAttributes signedPercentAttributes()
{
    return juce::AudioParameterFloatAttributes().withStringFromValueFunction (
        [] (float value, int)
        {
            const int v = juce::roundToInt (value * 100.0f);
            return (v < 0 ? juce::String ("-") : juce::String()) + juce::String (std::abs (v)) + "%";
        });
}

juce::AudioParameterFloatAttributes dbAttributes()
{
    return juce::AudioParameterFloatAttributes().withStringFromValueFunction (
        [] (float value, int) { return juce::String (value, 1) + " dB"; });
}

juce::AudioParameterFloatAttributes msAttributes()
{
    return juce::AudioParameterFloatAttributes().withStringFromValueFunction (
        [] (float value, int) { return juce::String (juce::roundToInt (value)) + " ms"; });
}

void setPatternToDefault (std::array<std::atomic<float>, 16>& destination, const float* source)
{
    for (int i = 0; i < 16; ++i)
        destination[(size_t) i].store (source[i]);
}
} // namespace

HydraAudioProcessor::HydraAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "HYDRA_STATE", createParameterLayout())
{
    pFlow = apvts.getRawParameterValue (params::flow);
    pRipple = apvts.getRawParameterValue (params::ripple);
    pTurbulence = apvts.getRawParameterValue (params::turbulence);
    pViscosity = apvts.getRawParameterValue (params::viscosity);
    pPressure = apvts.getRawParameterValue (params::pressure);
    pGravity = apvts.getRawParameterValue (params::gravity);
    pDepth = apvts.getRawParameterValue (params::depth);
    pDiffusion = apvts.getRawParameterValue (params::diffusion);
    pTension = apvts.getRawParameterValue (params::tension);
    pMix = apvts.getRawParameterValue (params::mix);
    pBands = apvts.getRawParameterValue (params::bands);
    pMode = apvts.getRawParameterValue (params::mode);
    pResonance = apvts.getRawParameterValue (params::resonance);
    pBandAmount = apvts.getRawParameterValue (params::bandAmount);
    pFilterFreq = apvts.getRawParameterValue (params::filterFreq);
    pOutput = apvts.getRawParameterValue (params::output);
    pFluidOn = apvts.getRawParameterValue (params::fluidOn);
    pPower = apvts.getRawParameterValue (params::power);
    pAnimate = apvts.getRawParameterValue (params::animate);
    pModAnim = apvts.getRawParameterValue (params::modAnim);
    pTempo = apvts.getRawParameterValue (params::tempo);

    for (int i = 0; i < 2; ++i)
    {
        pLfoOn[(size_t) i] = apvts.getRawParameterValue (params::lfoOn[i]);
        pLfoRate[(size_t) i] = apvts.getRawParameterValue (params::lfoRate[i]);
        pLfoShape[(size_t) i] = apvts.getRawParameterValue (params::lfoShape[i]);
        pLfoDepth[(size_t) i] = apvts.getRawParameterValue (params::lfoDepth[i]);
        pLfoPhase[(size_t) i] = apvts.getRawParameterValue (params::lfoPhase[i]);

        pSeqOn[(size_t) i] = apvts.getRawParameterValue (params::seqOn[i]);
        pSeqDepth[(size_t) i] = apvts.getRawParameterValue (params::seqDepth[i]);
        pSeqSwing[(size_t) i] = apvts.getRawParameterValue (params::seqSwing[i]);
    }

    pEnvOn = apvts.getRawParameterValue (params::envOn);
    pEnvAttack = apvts.getRawParameterValue (params::envAttack);
    pEnvRelease = apvts.getRawParameterValue (params::envRelease);
    pEnvAmount = apvts.getRawParameterValue (params::envAmount);

    pSourcePolarity[(size_t) params::ModSource::lfo1] = apvts.getRawParameterValue (params::lfoPolarity[0]);
    pSourcePolarity[(size_t) params::ModSource::lfo2] = apvts.getRawParameterValue (params::lfoPolarity[1]);
    pSourcePolarity[(size_t) params::ModSource::seq1] = apvts.getRawParameterValue (params::seqPolarity[0]);
    pSourcePolarity[(size_t) params::ModSource::seq2] = apvts.getRawParameterValue (params::seqPolarity[1]);
    pSourcePolarity[(size_t) params::ModSource::env] = apvts.getRawParameterValue (params::envPolarity);

    for (int i = 0; i < 32; ++i)
        bandParams[(size_t) i] = apvts.getRawParameterValue (params::band (i));

    const float pattern1[16] = { 0.92f, 0.48f, 0.66f, 0.24f, 0.82f, 0.38f, 0.58f, 0.18f,
                                 0.88f, 0.44f, 0.72f, 0.32f, 0.78f, 0.52f, 0.62f, 0.26f };
    const float pattern2[16] = { 0.30f, 0.74f, 0.42f, 0.88f, 0.24f, 0.62f, 0.36f, 0.80f,
                                 0.28f, 0.68f, 0.46f, 0.94f, 0.20f, 0.56f, 0.34f, 0.86f };
    setPatternToDefault (sequencerPatterns[0], pattern1);
    setPatternToDefault (sequencerPatterns[1], pattern2);

    for (auto& destination : modulationRoutes)
        for (auto& amount : destination)
            amount.store (0.0f);
    for (int source = 0; source < params::numModSources; ++source)
        modulationRoutes[(size_t) params::ModDest::bandGain][(size_t) source].store (1.0f);
    for (auto& offset : fluidModOffsets)
        offset.store (0.0f);
    for (int source = 0; source < params::numModSources; ++source)
    {
        sourceCurrent[(size_t) source].store (0.0f);
        sourceMinimum[(size_t) source].store (0.0f);
        sourceMaximum[(size_t) source].store (0.0f);
    }
    for (auto& modulation : currentBandModulation)
        modulation.store (0.0f);

    currentProgram.store (37); // Init Fluid
    fluid.reset (1u);
    fluidThread.startThread (juce::Thread::Priority::normal);
}

HydraAudioProcessor::~HydraAudioProcessor()
{
    fluidThread.signalThreadShouldExit();
    fluidThread.notify();
    fluidThread.stopThread (2000);
}

juce::AudioProcessorValueTreeState::ParameterLayout HydraAudioProcessor::createParameterLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    const auto addPercent = [&layout] (const char* id, const char* name, float def)
    {
        layout.add (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { id, 1 }, name, juce::NormalisableRange<float> (0.0f, 1.0f, 0.001f), def,
            percentAttributes()));
    };

    const auto addOnOff = [&layout] (const char* id, const juce::String& name, bool def)
    {
        layout.add (std::make_unique<juce::AudioParameterChoice> (
            juce::ParameterID { id, 1 }, name, juce::StringArray { "Off", "On" }, def ? 1 : 0));
    };

    addPercent (params::flow, "Flow", 0.0f);
    addPercent (params::ripple, "Ripple", 0.0f);
    addPercent (params::turbulence, "Turbulence", 0.0f);
    addPercent (params::viscosity, "Viscosity", 0.5f);
    addPercent (params::pressure, "Pressure", 0.0f);
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { params::gravity, 1 }, "Gravity", juce::NormalisableRange<float> (-1.0f, 1.0f, 0.001f), 0.0f,
        signedPercentAttributes()));
    addPercent (params::depth, "Depth", 0.5f);
    addPercent (params::diffusion, "Diffusion", 0.0f);
    addPercent (params::tension, "Surface Tension", 0.5f);
    addPercent (params::mix, "Mix", 0.5f);
    addPercent (params::resonance, "Resonance", 0.3f);
    addPercent (params::bandAmount, "Band Amount", 0.0f);
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { params::filterFreq, 1 }, "Master Frequency",
        juce::NormalisableRange<float> (20.0f, 20000.0f, 1.0f, 0.3f), 4000.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction (
            [] (float value, int) { return params::formatFrequency (value); })));

    layout.add (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { params::bands, 1 }, "Bands", juce::StringArray { "8", "16", "32" }, 2));
    layout.add (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { params::mode, 1 }, "Filter Mode",
        juce::StringArray { "Low-pass", "High-pass", "Band-pass", "Flat", "Notch", "Comb", "Bell" }, 3));

    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { params::output, 1 }, "Output", juce::NormalisableRange<float> (-24.0f, 12.0f, 0.1f), 0.0f,
        dbAttributes()));
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { params::tempo, 1 }, "Internal Tempo", juce::NormalisableRange<float> (40.0f, 220.0f, 0.01f), 120.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction (
            [] (float value, int) { return juce::String (value, 2) + " BPM"; })));

    addOnOff (params::fluidOn, "Fluid Engine", true);
    addOnOff (params::power, "Power", true);
    addOnOff (params::animate, "UI Animation", false);
    addOnOff (params::modAnim, "Modulation Animation", true);

    for (int i = 0; i < 2; ++i)
    {
        layout.add (std::make_unique<juce::AudioParameterChoice> (
            juce::ParameterID { params::lfoPolarity[i], 1 },
            juce::String ("LFO ") + juce::String (i + 1) + " Polarity",
            juce::StringArray { "Unipolar", "Bipolar" }, 1));
        layout.add (std::make_unique<juce::AudioParameterChoice> (
            juce::ParameterID { params::seqPolarity[i], 1 },
            juce::String ("Sequencer ") + juce::String (i + 1) + " Polarity",
            juce::StringArray { "Unipolar", "Bipolar" }, 1));
    }
    layout.add (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { params::envPolarity, 1 }, "Envelope Polarity",
        juce::StringArray { "Unipolar", "Bipolar" }, 0));

    for (int i = 0; i < 2; ++i)
    {
        addOnOff (params::lfoOn[i], juce::String ("LFO ") + juce::String (i + 1) + " On", false);
        layout.add (std::make_unique<juce::AudioParameterChoice> (
            juce::ParameterID { params::lfoRate[i], 1 }, juce::String ("LFO ") + juce::String (i + 1) + " Rate",
            juce::StringArray { "1/1", "1/2", "1/4", "1/8", "1/16", "1/32" }, i == 0 ? 2 : 3));
        layout.add (std::make_unique<juce::AudioParameterChoice> (
            juce::ParameterID { params::lfoShape[i], 1 }, juce::String ("LFO ") + juce::String (i + 1) + " Shape",
            juce::StringArray { "Sine", "Triangle", "Saw", "Square" }, 0));
        layout.add (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { params::lfoDepth[i], 1 }, juce::String ("LFO ") + juce::String (i + 1) + " Depth",
            juce::NormalisableRange<float> (0.0f, 1.0f, 0.001f), 0.0f, percentAttributes()));
        layout.add (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { params::lfoPhase[i], 1 }, juce::String ("LFO ") + juce::String (i + 1) + " Phase",
            juce::NormalisableRange<float> (0.0f, 1.0f, 0.001f), i == 0 ? 0.0f : 0.5f, percentAttributes()));

        addOnOff (params::seqOn[i], juce::String ("Sequencer ") + juce::String (i + 1) + " On", false);
        layout.add (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { params::seqDepth[i], 1 }, juce::String ("Sequencer ") + juce::String (i + 1) + " Depth",
            juce::NormalisableRange<float> (0.0f, 1.0f, 0.001f), 0.0f, percentAttributes()));
        layout.add (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { params::seqSwing[i], 1 }, juce::String ("Sequencer ") + juce::String (i + 1) + " Swing",
            juce::NormalisableRange<float> (0.0f, 1.0f, 0.001f), 0.0f, percentAttributes()));
    }

    addOnOff (params::envOn, "Envelope Follow", false);
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { params::envAttack, 1 }, "Envelope Attack", juce::NormalisableRange<float> (1.0f, 600.0f, 1.0f), 12.0f,
        msAttributes()));
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { params::envRelease, 1 }, "Envelope Release", juce::NormalisableRange<float> (20.0f, 3000.0f, 1.0f), 240.0f,
        msAttributes()));
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { params::envAmount, 1 }, "Envelope Amount", juce::NormalisableRange<float> (0.0f, 1.0f, 0.001f), 0.0f,
        percentAttributes()));

    for (int i = 0; i < 32; ++i)
        layout.add (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { params::band (i), 1 }, "Band " + juce::String (i + 1) + " Gain",
            juce::NormalisableRange<float> (-12.0f, 12.0f, 0.01f), 0.0f, dbAttributes()));

    return layout;
}

void HydraAudioProcessor::prepareToPlay (double newSampleRate, int samplesPerBlock)
{
    sampleRate = std::max (8000.0, newSampleRate);
    spectral.prepare (sampleRate, samplesPerBlock, getTotalNumOutputChannels());
    setLatencySamples (0);
    internalBeat = 0.0;
    envelopeSmoothed = 0.0f;
    envelopeValue.store (0.0f);
    lastSequencerStep[0] = -1;
    lastSequencerStep[1] = -1;
    sequencerStep[0].store (0);
    sequencerStep[1].store (0);
    std::fill (std::begin (lastFluidModulation), std::end (lastFluidModulation), 0.0f);
}

void HydraAudioProcessor::releaseResources()
{
    spectral.reset();
}

bool HydraAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto output = layouts.getMainOutputChannelSet();
    if (output != juce::AudioChannelSet::mono() && output != juce::AudioChannelSet::stereo())
        return false;
    return layouts.getMainInputChannelSet() == output;
}

void HydraAudioProcessor::FluidThread::run()
{
    double lastTime = juce::Time::getMillisecondCounterHiRes();
    int snapshotDivider = 0;

    while (! threadShouldExit())
    {
        wait (7);
        if (threadShouldExit())
            break;

        const double now = juce::Time::getMillisecondCounterHiRes();
        const float dt = clampf ((float) ((now - lastTime) / 1000.0), 0.004f, 0.030f);
        lastTime = now;

        if (owner.resetRequested.exchange (false))
            owner.fluid.reset (owner.seedRequested.load());

        auto drainEvents = [this] (juce::AbstractFifo& fifo, std::array<FluidEvent, 64>& data)
        {
            const int ready = fifo.getNumReady();
            if (ready <= 0)
                return;

            int s1 = 0, n1 = 0, s2 = 0, n2 = 0;
            fifo.prepareToRead (ready, s1, n1, s2, n2);
            for (int i = 0; i < n1; ++i)
                owner.fluid.triggerRing (data[(size_t) (s1 + i)].x, data[(size_t) (s1 + i)].y, data[(size_t) (s1 + i)].strength);
            for (int i = 0; i < n2; ++i)
                owner.fluid.triggerRing (data[(size_t) (s2 + i)].x, data[(size_t) (s2 + i)].y, data[(size_t) (s2 + i)].strength);
            fifo.finishedRead (n1 + n2);
        };

        drainEvents (owner.uiEventFifo, owner.uiEvents);
        drainEvents (owner.audioEventFifo, owner.audioEvents);

        FluidParams fp;
        fp.flow = clampf (owner.pFlow->load() + owner.fluidModOffsets[0].load(), 0.0f, 1.0f);
        fp.ripple = clampf (owner.pRipple->load() + owner.fluidModOffsets[1].load(), 0.0f, 1.0f);
        fp.turbulence = clampf (owner.pTurbulence->load() + owner.fluidModOffsets[2].load(), 0.0f, 1.0f);
        fp.viscosity = clampf (owner.pViscosity->load() + owner.fluidModOffsets[3].load(), 0.0f, 1.0f);
        fp.pressure = clampf (owner.pPressure->load() + owner.fluidModOffsets[4].load(), 0.0f, 1.0f);
        fp.gravity = clampf (owner.pGravity->load() + owner.fluidModOffsets[5].load(), -1.0f, 1.0f);
        fp.depth = clampf (owner.pDepth->load() + owner.fluidModOffsets[6].load(), 0.0f, 1.0f);
        fp.diffusion = clampf (owner.pDiffusion->load() + owner.fluidModOffsets[7].load(), 0.0f, 1.0f);
        fp.tension = clampf (owner.pTension->load() + owner.fluidModOffsets[8].load(), 0.0f, 1.0f);
        fp.enabled = owner.pFluidOn->load() > 0.5f;

        owner.fluid.step (dt, fp);

        const int bands = bandCountFromParameter (owner.pBands->load());
        std::array<float, 32> modulation {};
        owner.fluid.getModulation (bands, fp, modulation.data());

        {
            const juce::SpinLock::ScopedLockType lock (owner.modLock);
            owner.sharedModulation = modulation;
        }

        owner.fluidEnergy.store (owner.fluid.getEnergy());

        if (++snapshotDivider >= 3)
        {
            snapshotDivider = 0;
            FluidSnapshot snapshot;
            owner.fluid.getSnapshot (snapshot);
            const juce::SpinLock::ScopedLockType lock (owner.snapshotLock);
            owner.sharedSnapshot = snapshot;
        }
    }
}

void HydraAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    juce::ignoreUnused (midiMessages);
    juce::ScopedNoDenormals noDenormals;

    if (pPower->load() < 0.5f)
    {
        for (auto& offset : fluidModOffsets)
            offset.store (0.0f);
        audioProcessed.store (false);
        return;
    }

    audioProcessed.store (true);

    const int numSamples = buffer.getNumSamples();
    if (numSamples <= 0)
        return;

    const int numBands = bandCountFromParameter (pBands->load());
    const double blockSeconds = (double) numSamples / sampleRate;

    double bpm = pTempo->load();
    bool hostRunning = false;
    double hostPpq = 0.0;
    if (auto* transport = getPlayHead())
    {
        if (const auto position = transport->getPosition())
        {
            if (const auto hostBpm = position->getBpm())
                if (*hostBpm > 1.0)
                    bpm = *hostBpm;
            if (const auto ppq = position->getPpqPosition())
            {
                hostPpq = *ppq;
                hostRunning = position->getIsPlaying();
            }
        }
    }

    if (! hostRunning)
        internalBeat += bpm / 60.0 * blockSeconds;

    const double beatPosition = hostRunning ? hostPpq : internalBeat;

    // Input envelope follower uses the unprocessed signal.
    float inputSum = 0.0f;
    for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
    {
        const float* data = buffer.getReadPointer (ch);
        for (int i = 0; i < numSamples; ++i)
            inputSum += data[i] * data[i];
    }
    const float inputRms = std::sqrt (inputSum / (float) std::max (1, numSamples * buffer.getNumChannels()));
    const float inputDb = juce::Decibels::gainToDecibels (inputRms, -100.0f);
    const float envTarget = pEnvOn->load() > 0.5f
                                ? clampf ((inputDb + 58.0f) / 58.0f, 0.0f, 1.0f)
                                : 0.0f;
    const float envMs = envTarget > envelopeSmoothed ? pEnvAttack->load() : pEnvRelease->load();
    const float envCoefficient = 1.0f - std::exp (-1000.0f * (float) blockSeconds / std::max (1.0f, envMs));
    envelopeSmoothed += (envTarget - envelopeSmoothed) * envCoefficient;
    envelopeValue.store (envelopeSmoothed);

    // LFOs
    float lfoValues[2] { 0.0f, 0.0f };
    for (int i = 0; i < 2; ++i)
    {
        const bool on = pLfoOn[(size_t) i]->load() > 0.5f;
        const float beatsPerCycle = beatsPerCycleForRate (juce::roundToInt (pLfoRate[(size_t) i]->load()));
        const float phase = (float) std::fmod (beatPosition / (double) std::max (0.01f, beatsPerCycle)
                                                   + (double) pLfoPhase[(size_t) i]->load(),
                                               1.0);
        lfoPhaseState[i] = phase;
        lfoValues[i] = on ? lfoShapeValue (juce::roundToInt (pLfoShape[(size_t) i]->load()), phase)
                          : 0.0f;
    }

    // Sequencers (sixteenth-note grid).
    int seqSteps[2] { 0, 0 };
    float seqValues[2] { 0.0f, 0.0f };
    for (int i = 0; i < 2; ++i)
    {
        const int step = (int) std::floor (beatPosition * 4.0);
        const int wrapped = ((step % 16) + 16) % 16;
        seqSteps[i] = wrapped;
        sequencerStep[(size_t) i].store (wrapped);
        seqValues[i] = sequencerPatterns[(size_t) i][(size_t) wrapped].load();

        const bool on = pSeqOn[(size_t) i]->load() > 0.5f;
        if (on && wrapped != lastSequencerStep[i] && wrapped % 4 == 0)
        {
            const float depth = pSeqDepth[(size_t) i]->load();
            if (depth > 0.001f)
                pushAudioDisturbance (0.1f + (float) wrapped / 16.0f * 0.8f,
                                      0.34f + 0.28f * (float) i,
                                      (0.22f + seqValues[i] * 0.6f) * depth);
        }
        lastSequencerStep[i] = wrapped;
    }

    const bool seqOn[2] = {
        pSeqOn[0]->load() > 0.5f,
        pSeqOn[1]->load() > 0.5f
    };
    const bool envOn = pEnvOn->load() > 0.5f;

    float sourceValues[params::numModSources] {};
    float sourceMinValues[params::numModSources] {};
    float sourceMaxValues[params::numModSources] {};

    const auto mapSource = [&] (params::ModSource source, float raw, float depth, bool enabled,
                                bool sourceIsUnipolar)
    {
        const int index = (int) source;
        if (! enabled || depth <= 0.0001f)
        {
            sourceValues[index] = 0.0f;
            sourceMinValues[index] = 0.0f;
            sourceMaxValues[index] = 0.0f;
            return;
        }

        const bool bipolar = pSourcePolarity[(size_t) index]->load() > 0.5f;
        const float mapped = sourceIsUnipolar
            ? (bipolar ? raw * 2.0f - 1.0f : raw)
            : (bipolar ? raw : raw * 0.5f + 0.5f);
        sourceValues[index] = mapped * depth;
        sourceMinValues[index] = bipolar ? -depth : 0.0f;
        sourceMaxValues[index] = depth;
    };

    mapSource (params::ModSource::lfo1, lfoValues[0], pLfoDepth[0]->load(), pLfoOn[0]->load() > 0.5f, false);
    mapSource (params::ModSource::lfo2, lfoValues[1], pLfoDepth[1]->load(), pLfoOn[1]->load() > 0.5f, false);
    mapSource (params::ModSource::seq1, (seqValues[0] - 0.5f) * 2.0f, pSeqDepth[0]->load(), seqOn[0], false);
    mapSource (params::ModSource::seq2, (seqValues[1] - 0.5f) * 2.0f, pSeqDepth[1]->load(), seqOn[1], false);
    mapSource (params::ModSource::env, envelopeSmoothed, pEnvAmount->load(), envOn, true);

    for (int source = 0; source < params::numModSources; ++source)
    {
        sourceCurrent[(size_t) source].store (sourceValues[source]);
        sourceMinimum[(size_t) source].store (sourceMinValues[source]);
        sourceMaximum[(size_t) source].store (sourceMaxValues[source]);
    }

    const auto routeAmount = [this] (params::ModDest destination, params::ModSource source)
    {
        return modulationRoutes[(size_t) destination][(size_t) source].load();
    };
    const auto destinationOffset = [&] (params::ModDest destination)
    {
        float sum = 0.0f;
        for (int source = 0; source < params::numModSources; ++source)
            sum += sourceValues[source] * routeAmount (destination, (params::ModSource) source);
        return clampf (sum, -1.0f, 1.0f);
    };

    const float fluidOffsets[9] = {
        destinationOffset (params::ModDest::flow),
        destinationOffset (params::ModDest::ripple),
        destinationOffset (params::ModDest::turbulence),
        destinationOffset (params::ModDest::viscosity),
        destinationOffset (params::ModDest::pressure),
        destinationOffset (params::ModDest::gravity),
        destinationOffset (params::ModDest::depth),
        destinationOffset (params::ModDest::diffusion),
        destinationOffset (params::ModDest::tension)
    };
    for (int i = 0; i < 9; ++i)
        fluidModOffsets[(size_t) i].store (fluidOffsets[i]);

    const float effectiveMix = clampf (pMix->load() + destinationOffset (params::ModDest::mix), 0.0f, 1.0f);
    const float effectiveResonance = clampf (pResonance->load()
        + destinationOffset (params::ModDest::resonance), 0.0f, 1.0f);
    const float effectiveAmount = clampf (pBandAmount->load()
        + destinationOffset (params::ModDest::bandAmount), 0.0f, 1.0f);
    const float filterOctaves = destinationOffset (params::ModDest::filterFreq) * 2.0f;
    const float effectiveFilterFrequency = clampf (pFilterFreq->load() * std::pow (2.0f, filterOctaves),
                                                   20.0f, 20000.0f);
    currentFilterFrequency.store (effectiveFilterFrequency);
    currentFilterResonance.store (effectiveResonance);

    float bandGainRoutes[params::numModSources] {};
    for (int source = 0; source < params::numModSources; ++source)
        bandGainRoutes[source] = routeAmount (params::ModDest::bandGain, (params::ModSource) source);

    // Fluid modulation snapshot (never waits for the simulation thread).
    float fluidMods[32] {};
    bool gotModulation = false;
    {
        const juce::SpinLock::ScopedTryLockType lock (modLock);
        if (lock.isLocked())
        {
            std::copy (sharedModulation.begin(), sharedModulation.end(), std::begin (fluidMods));
            gotModulation = true;
        }
    }
    if (! gotModulation)
        std::copy (std::begin (lastFluidModulation), std::end (lastFluidModulation), std::begin (fluidMods));
    else
        std::copy (std::begin (fluidMods), std::end (fluidMods), std::begin (lastFluidModulation));

    const float amount = effectiveAmount;
    const float fluidDepth = pFluidOn->load() > 0.5f ? 1.0f : 0.0f;
    float targets[32] {};

    for (int b = 0; b < numBands; ++b)
    {
        const float x = numBands == 1 ? 0.5f : (float) b / (float) (numBands - 1);
        float gain = bandParams[(size_t) b]->load();
        gain += fluidMods[b] * 10.5f * amount * fluidDepth;

        const float lfo1Route = bandGainRoutes[(size_t) params::ModSource::lfo1];
        if (std::abs (lfo1Route) > 0.0001f)
            gain += sourceValues[(size_t) params::ModSource::lfo1] * lfo1Route * 3.4f * amount
                    * std::sin (x * pi * 2.2f + lfoPhaseState[0] * twoPi);

        const float lfo2Route = bandGainRoutes[(size_t) params::ModSource::lfo2];
        if (std::abs (lfo2Route) > 0.0001f)
            gain += sourceValues[(size_t) params::ModSource::lfo2] * lfo2Route * 3.1f * amount
                    * std::cos (x * pi * 3.1f - lfoPhaseState[1] * twoPi);

        const float seq1Route = bandGainRoutes[(size_t) params::ModSource::seq1];
        if (seqOn[0] && std::abs (seq1Route) > 0.0001f)
        {
            const float position = (float) seqSteps[0] / 15.0f;
            const float d = (x - position) / 0.075f;
            gain += sourceValues[(size_t) params::ModSource::seq1] * seq1Route * 2.8f * amount
                    * std::exp (-0.5f * d * d);
        }

        const float seq2Route = bandGainRoutes[(size_t) params::ModSource::seq2];
        if (seqOn[1] && std::abs (seq2Route) > 0.0001f)
        {
            const float position = (float) seqSteps[1] / 15.0f;
            const float d = (x - position) / 0.11f;
            gain += sourceValues[(size_t) params::ModSource::seq2] * seq2Route * 2.4f * amount
                    * std::exp (-0.5f * d * d);
        }

        const float envRoute = bandGainRoutes[(size_t) params::ModSource::env];
        if (envOn && std::abs (envRoute) > 0.0001f)
            gain += sourceValues[(size_t) params::ModSource::env] * envRoute * 2.8f * amount
                    * (x - 0.5f) * 2.0f;

        targets[b] = clampf (gain, -36.0f, 20.0f);
        currentBandModulation[(size_t) b].store (clampf (targets[b] - bandParams[(size_t) b]->load(), -36.0f, 24.0f));
    }

    const float resonance = clampf (effectiveResonance + fluidEnergy.load() * 0.05f, 0.0f, 1.0f);
    spectral.process (buffer, targets, numBands, resonance, effectiveMix,
                      getFilterMode(), pOutput->load(), effectiveFilterFrequency);

    if (onRealtimeStateChanged)
        onRealtimeStateChanged();
}

juce::AudioProcessorEditor* HydraAudioProcessor::createEditor()
{
    return new HydraAudioProcessorEditor (*this);
}

juce::AudioProcessorParameter* HydraAudioProcessor::getBypassParameter() const
{
    return apvts.getParameter (params::power);
}

void HydraAudioProcessor::setCurrentProgram (int index)
{
    if (index >= 0 && index < factoryPresetCount)
        loadFactoryPreset (index);
}

const juce::String HydraAudioProcessor::getProgramName (int index)
{
    return getPresetName (index);
}

void HydraAudioProcessor::changeProgramName (int, const juce::String&)
{
}

juce::String HydraAudioProcessor::getPresetName (int index) const
{
    if (index >= 0 && index < factoryPresetCount)
        return factoryPresets()[(size_t) index].name;
    return "Init Fluid";
}

juce::String HydraAudioProcessor::getPresetFamily (int index) const
{
    if (index >= 0 && index < factoryPresetCount)
        return factoryPresets()[(size_t) index].family;
    return "init";
}

int HydraAudioProcessor::getPresetIndexForName (const juce::String& name) const
{
    const auto& presets = factoryPresets();
    for (int i = 0; i < factoryPresetCount; ++i)
        if (name == presets[(size_t) i].name)
            return i;
    return 0;
}

void HydraAudioProcessor::setParameterValue (const juce::String& id, float value)
{
    if (auto* parameter = apvts.getParameter (id))
    {
        if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (parameter))
            ranged->setValueNotifyingHost (ranged->convertTo0to1 (value));
    }
}

void HydraAudioProcessor::setChoiceParameter (const juce::String& id, int index)
{
    if (auto* parameter = dynamic_cast<juce::AudioParameterChoice*> (apvts.getParameter (id)))
        parameter->setValueNotifyingHost (parameter->convertTo0to1 ((float) index));
}

void HydraAudioProcessor::setBandGainParameter (int index, float db)
{
    if (index >= 0 && index < 32)
        setParameterValue (params::band (index), db);
}

void HydraAudioProcessor::loadFactoryPreset (int index)
{
    if (index < 0 || index >= factoryPresetCount)
        return;

    const auto& preset = factoryPresets()[(size_t) index];

    setParameterValue (params::flow, preset.flow);
    setParameterValue (params::ripple, preset.ripple);
    setParameterValue (params::turbulence, preset.turbulence);
    setParameterValue (params::viscosity, preset.viscosity);
    setParameterValue (params::pressure, preset.pressure);
    setParameterValue (params::gravity, preset.gravity);
    setParameterValue (params::depth, preset.depth);
    setParameterValue (params::diffusion, preset.diffusion);
    setParameterValue (params::tension, preset.tension);
    setParameterValue (params::mix, preset.mix);
    setParameterValue (params::resonance, preset.resonance);
    setParameterValue (params::bandAmount, preset.bandAmount);
    setChoiceParameter (params::mode, preset.mode);

    const float cutoff = preset.mode == 0 ? 12000.0f
                       : preset.mode == 1 ? 60.0f
                       : preset.mode == 2 ? 1250.0f
                       : preset.mode == 4 ? 1350.0f
                       : preset.mode == 5 ? 1000.0f
                       : preset.mode == 6 ? 1200.0f
                                           : 4000.0f;
    setParameterValue (params::filterFreq, cutoff);
    setParameterValue (params::fluidOn, 1.0f);
    setParameterValue (params::power, 1.0f);
    resetModulationToDefaults();

    for (int i = 0; i < 2; ++i)
    {
        setParameterValue (params::lfoDepth[i], i == 0 ? preset.lfoDepth1 : preset.lfoDepth2);
        setParameterValue (params::lfoOn[i], (i == 0 ? preset.lfoDepth1 : preset.lfoDepth2) > 0.001f ? 1.0f : 0.0f);
        setParameterValue (params::seqDepth[i], i == 0 ? preset.seqDepth1 : preset.seqDepth2);
        setParameterValue (params::seqOn[i], (i == 0 ? preset.seqDepth1 : preset.seqDepth2) > 0.001f ? 1.0f : 0.0f);
    }

    setParameterValue (params::envAmount, preset.envAmount);
    setParameterValue (params::envOn, preset.envAmount > 0.001f ? 1.0f : 0.0f);

    for (int i = 0; i < 32; ++i)
        setBandGainParameter (i, preset.gains[(size_t) i]);

    currentProgram.store (index);
    requestFluidReset (preset.seed);
    updateHostDisplay();

    if (onPresetChanged)
        onPresetChanged();
}

void HydraAudioProcessor::injectDisturbance (float x, float y, float strength)
{
    pushUiDisturbance (x, y, strength);
}

void HydraAudioProcessor::requestFluidReset (std::uint32_t seed)
{
    seedRequested.store (seed == 0 ? 1u : seed);
    resetRequested.store (true);
}

bool HydraAudioProcessor::getFluidSnapshot (FluidSnapshot& destination) const
{
    const juce::SpinLock::ScopedTryLockType lock (snapshotLock);
    if (! lock.isLocked())
        return false;
    destination = sharedSnapshot;
    return true;
}

void HydraAudioProcessor::getModulationSnapshot (float* destination, int numBands) const
{
    const int n = juce::jlimit (0, 32, numBands);
    const juce::SpinLock::ScopedTryLockType lock (modLock);
    if (! lock.isLocked())
    {
        std::fill (destination, destination + n, 0.0f);
        return;
    }
    for (int i = 0; i < n; ++i)
        destination[i] = sharedModulation[(size_t) i];
}

void HydraAudioProcessor::getEffectiveGains (float* destination, int numBands) const
{
    const int n = juce::jlimit (0, 32, numBands);
    if (audioProcessed.load())
    {
        for (int i = 0; i < n; ++i)
            destination[i] = clampf (bandParams[(size_t) i]->load()
                                     + currentBandModulation[(size_t) i].load(), -36.0f, 24.0f);
        return;
    }

    float mods[32] {};
    getModulationSnapshot (mods, n);
    const float amount = pBandAmount->load();
    for (int i = 0; i < n; ++i)
        destination[i] = clampf (bandParams[(size_t) i]->load() + mods[i] * 10.5f * amount, -24.0f, 24.0f);
}

int HydraAudioProcessor::getBandCount() const noexcept
{
    return bandCountFromParameter (pBands->load());
}

float HydraAudioProcessor::getBandGainDb (int index) const noexcept
{
    if (index < 0 || index >= 32)
        return 0.0f;
    return bandParams[(size_t) index]->load();
}

void HydraAudioProcessor::setBandGainDb (int index, float db)
{
    setBandGainParameter (index, clampf (db, -12.0f, 12.0f));
}

int HydraAudioProcessor::getFilterMode() const noexcept
{
    return juce::jlimit (0, 6, juce::roundToInt (pMode->load()));
}

float HydraAudioProcessor::getFilterFrequency() const noexcept
{
    return pFilterFreq->load();
}

float HydraAudioProcessor::getModulationAmount (params::ModDest destination, params::ModSource source) const noexcept
{
    const int d = (int) destination;
    const int s = (int) source;
    if (d < 0 || d >= params::numModDestinations || s < 0 || s >= params::numModSources)
        return 0.0f;
    return modulationRoutes[(size_t) d][(size_t) s].load();
}

void HydraAudioProcessor::setModulationAmount (params::ModDest destination, params::ModSource source, float amount)
{
    const int d = (int) destination;
    const int s = (int) source;
    if (d < 0 || d >= params::numModDestinations || s < 0 || s >= params::numModSources)
        return;
    modulationRoutes[(size_t) d][(size_t) s].store (clampf (amount, -1.0f, 1.0f));
}

void HydraAudioProcessor::clearModulation (params::ModDest destination)
{
    const int d = (int) destination;
    if (d < 0 || d >= params::numModDestinations)
        return;
    for (auto& amount : modulationRoutes[(size_t) d])
        amount.store (0.0f);
}

void HydraAudioProcessor::clearAllModulation()
{
    for (auto& destination : modulationRoutes)
        for (auto& amount : destination)
            amount.store (0.0f);
}

void HydraAudioProcessor::resetModulationToDefaults()
{
    clearAllModulation();
    for (int source = 0; source < params::numModSources; ++source)
        modulationRoutes[(size_t) params::ModDest::bandGain][(size_t) source].store (1.0f);
}

int HydraAudioProcessor::getSequencerStep (int index) const noexcept
{
    return index >= 0 && index < 2 ? sequencerStep[(size_t) index].load() : 0;
}

float HydraAudioProcessor::getSequencerValue (int sequencer, int step) const
{
    if (sequencer < 0 || sequencer >= 2 || step < 0 || step >= 16)
        return 0.0f;
    return sequencerPatterns[(size_t) sequencer][(size_t) step].load();
}

void HydraAudioProcessor::setSequencerValue (int sequencer, int step, float value)
{
    if (sequencer < 0 || sequencer >= 2 || step < 0 || step >= 16)
        return;
    sequencerPatterns[(size_t) sequencer][(size_t) step].store (clampf (value, 0.0f, 1.0f));
}

std::array<float, 16> HydraAudioProcessor::getSequencerPattern (int sequencer) const
{
    std::array<float, 16> out {};
    if (sequencer >= 0 && sequencer < 2)
        for (int i = 0; i < 16; ++i)
            out[(size_t) i] = sequencerPatterns[(size_t) sequencer][(size_t) i].load();
    return out;
}

void HydraAudioProcessor::randomiseSequencers()
{
    auto& random = juce::Random::getSystemRandom();
    for (int s = 0; s < 2; ++s)
        for (int i = 0; i < 16; ++i)
            sequencerPatterns[(size_t) s][(size_t) i].store (0.08f + random.nextFloat() * 0.9f);
}

void HydraAudioProcessor::randomiseFluid()
{
    const auto seed = (std::uint32_t) juce::Random::getSystemRandom().nextInt();
    requestFluidReset (seed);
    pushUiDisturbance (0.25f, 0.4f, 0.75f);
    pushUiDisturbance (0.62f, 0.58f, 0.65f);
}

bool HydraAudioProcessor::isAnimated() const
{
    return pAnimate->load() > 0.5f;
}

void HydraAudioProcessor::setAnimated (bool shouldAnimate)
{
    setParameterValue (params::animate, shouldAnimate ? 1.0f : 0.0f);
}

bool HydraAudioProcessor::isModAnimated() const
{
    return pModAnim->load() > 0.5f;
}

void HydraAudioProcessor::setModAnimated (bool shouldAnimate)
{
    setParameterValue (params::modAnim, shouldAnimate ? 1.0f : 0.0f);
}

float HydraAudioProcessor::getSourceCurrent (params::ModSource source) const noexcept
{
    const int s = (int) source;
    return s >= 0 && s < params::numModSources ? sourceCurrent[(size_t) s].load() : 0.0f;
}

float HydraAudioProcessor::getSourceMinimum (params::ModSource source) const noexcept
{
    const int s = (int) source;
    return s >= 0 && s < params::numModSources ? sourceMinimum[(size_t) s].load() : 0.0f;
}

float HydraAudioProcessor::getSourceMaximum (params::ModSource source) const noexcept
{
    const int s = (int) source;
    return s >= 0 && s < params::numModSources ? sourceMaximum[(size_t) s].load() : 0.0f;
}

float HydraAudioProcessor::getEffectiveFilterFrequency() const noexcept
{
    return audioProcessed.load() ? currentFilterFrequency.load() : pFilterFreq->load();
}

float HydraAudioProcessor::getEffectiveFilterResonance() const noexcept
{
    return audioProcessed.load() ? currentFilterResonance.load() : pResonance->load();
}

void HydraAudioProcessor::pushUiDisturbance (float x, float y, float strength)
{
    if (uiEventFifo.getFreeSpace() <= 0)
        return;

    int s1 = 0, n1 = 0, s2 = 0, n2 = 0;
    uiEventFifo.prepareToWrite (1, s1, n1, s2, n2);
    if (n1 > 0)
        uiEvents[(size_t) s1] = { clampf (x, 0.02f, 0.98f), clampf (y, 0.02f, 0.98f), 0.0f, clampf (strength, 0.1f, 1.5f) };
    else if (n2 > 0)
        uiEvents[(size_t) s2] = { clampf (x, 0.02f, 0.98f), clampf (y, 0.02f, 0.98f), 0.0f, clampf (strength, 0.1f, 1.5f) };
    uiEventFifo.finishedWrite (1);
}

void HydraAudioProcessor::pushAudioDisturbance (float x, float y, float strength)
{
    if (audioEventFifo.getFreeSpace() <= 0)
        return;

    int s1 = 0, n1 = 0, s2 = 0, n2 = 0;
    audioEventFifo.prepareToWrite (1, s1, n1, s2, n2);
    if (n1 > 0)
        audioEvents[(size_t) s1] = { clampf (x, 0.02f, 0.98f), clampf (y, 0.02f, 0.98f), 0.0f, clampf (strength, 0.1f, 1.5f) };
    else if (n2 > 0)
        audioEvents[(size_t) s2] = { clampf (x, 0.02f, 0.98f), clampf (y, 0.02f, 0.98f), 0.0f, clampf (strength, 0.1f, 1.5f) };
    audioEventFifo.finishedWrite (1);
}

void HydraAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("presetIndex", currentProgram.load(), nullptr);
    state.setProperty ("seed", (int) seedRequested.load(), nullptr);
    // Store patterns as compact strings.
    juce::String s1, s2;
    for (int i = 0; i < 16; ++i)
    {
        s1 << juce::String (getSequencerPattern (0)[(size_t) i], 4) << (i < 15 ? "," : "");
        s2 << juce::String (getSequencerPattern (1)[(size_t) i], 4) << (i < 15 ? "," : "");
    }
    state.setProperty ("seq1Pattern", s1, nullptr);
    state.setProperty ("seq2Pattern", s2, nullptr);

    juce::String routes;
    for (int d = 0; d < params::numModDestinations; ++d)
        for (int s = 0; s < params::numModSources; ++s)
            routes << juce::String (modulationRoutes[(size_t) d][(size_t) s].load(), 3)
                   << (d == params::numModDestinations - 1 && s == params::numModSources - 1 ? "" : ",");
    state.setProperty ("modRoutes", routes, nullptr);

    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void HydraAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
    {
        auto state = juce::ValueTree::fromXml (*xml);
        if (state.isValid())
        {
            apvts.replaceState (state);
            currentProgram.store ((int) state.getProperty ("presetIndex", 37));
            requestFluidReset ((std::uint32_t) (int) state.getProperty ("seed", 1));

            auto parsePattern = [] (const juce::String& text, std::array<std::atomic<float>, 16>& destination)
            {
                auto tokens = juce::StringArray::fromTokens (text, ",", "");
                if (tokens.size() < 16)
                    return;
                for (int i = 0; i < 16; ++i)
                    destination[(size_t) i].store (juce::jlimit (0.0f, 1.0f, (float) tokens[i].getDoubleValue()));
            };

            parsePattern (state.getProperty ("seq1Pattern", "").toString(), sequencerPatterns[0]);
            parsePattern (state.getProperty ("seq2Pattern", "").toString(), sequencerPatterns[1]);

            const auto routeTokens = juce::StringArray::fromTokens (
                state.getProperty ("modRoutes", "").toString(), ",", "");
            if (routeTokens.size() >= params::numModDestinations * params::numModSources)
            {
                int index = 0;
                for (int d = 0; d < params::numModDestinations; ++d)
                    for (int s = 0; s < params::numModSources; ++s)
                        modulationRoutes[(size_t) d][(size_t) s].store (
                            clampf ((float) routeTokens[index++].getDoubleValue(), -1.0f, 1.0f));
            }
            else
            {
                resetModulationToDefaults();
            }

            // Some VST3 hosts cache a parameter's value independently of the
            // processor. Re-publish every restored value so the host's cache is
            // refreshed even when the plugin-side value did not visibly change.
            for (auto* parameter : getParameters())
                if (parameter != nullptr)
                    parameter->setValueNotifyingHost (parameter->getValue());

            updateHostDisplay();

            if (onPresetChanged)
                onPresetChanged();
        }
    }
}
} // namespace hydra

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new hydra::HydraAudioProcessor();
}
