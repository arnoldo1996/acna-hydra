#pragma once

#include "dsp/FluidEngine.h"
#include "dsp/SpectralEngine.h"
#include "Parameters.h"
#include "Presets.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <array>
#include <atomic>
#include <functional>

namespace hydra
{
class HydraAudioProcessor : public juce::AudioProcessor
{
public:
    HydraAudioProcessor();
    ~HydraAudioProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "ACNA HYDRA"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 1.0; }

    int getNumPrograms() override { return factoryPresetCount; }
    int getCurrentProgram() override { return currentProgram.load(); }
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int index, const juce::String& newName) override;

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorParameter* getBypassParameter() const override;

    juce::AudioProcessorValueTreeState& getValueTreeState() noexcept { return apvts; }
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    /* UI / message-thread API */
    void loadFactoryPreset (int index);
    int getPresetCount() const noexcept { return factoryPresetCount; }
    juce::String getPresetName (int index) const;
    juce::String getPresetFamily (int index) const;
    int getPresetIndexForName (const juce::String& name) const;

    bool getFluidSnapshot (FluidSnapshot& destination) const;
    void getModulationSnapshot (float* destination, int numBands) const;
    void getEffectiveGains (float* destination, int numBands) const;
    int getBandCount() const noexcept;
    float getBandGainDb (int index) const noexcept;
    void setBandGainDb (int index, float db);
    int getFilterMode() const noexcept;
    float getFilterFrequency() const noexcept;
    float getFluidEnergy() const noexcept { return fluidEnergy.load(); }
    float getEnvelopeValue() const noexcept { return envelopeValue.load(); }
    float getSourceCurrent (params::ModSource source) const noexcept;
    float getSourceMinimum (params::ModSource source) const noexcept;
    float getSourceMaximum (params::ModSource source) const noexcept;
    float getEffectiveFilterFrequency() const noexcept;
    float getEffectiveFilterResonance() const noexcept;
    bool isModAnimated() const;
    void setModAnimated (bool shouldAnimate);

    float getModulationAmount (params::ModDest destination, params::ModSource source) const noexcept;
    void setModulationAmount (params::ModDest destination, params::ModSource source, float amount);
    void clearModulation (params::ModDest destination);
    void clearAllModulation();
    void resetModulationToDefaults();
    int getSequencerStep (int index) const noexcept;
    float getSequencerValue (int sequencer, int step) const;
    void setSequencerValue (int sequencer, int step, float value);
    std::array<float, 16> getSequencerPattern (int sequencer) const;
    void randomiseSequencers();
    void randomiseFluid();

    void injectDisturbance (float x, float y, float strength);
    void requestFluidReset (std::uint32_t seed = 0);

    bool isAnimated() const;
    void setAnimated (bool shouldAnimate);

    std::function<void()> onPresetChanged;
    std::function<void()> onRealtimeStateChanged;

private:
    struct FluidThread final : public juce::Thread
    {
        explicit FluidThread (HydraAudioProcessor& ownerToUse)
            : juce::Thread ("HYDRA fluid engine"), owner (ownerToUse) {}

        void run() override;

        HydraAudioProcessor& owner;
    };

    void pushUiDisturbance (float x, float y, float strength);
    void pushAudioDisturbance (float x, float y, float strength);
    void setParameterValue (const juce::String& id, float value);
    void setChoiceParameter (const juce::String& id, int index);
    void setBandGainParameter (int index, float db);
    void updateSequencerClock (double beatPosition, bool hostRunning);

    FluidEngine fluid;
    SpectralEngine spectral;
    FluidThread fluidThread { *this };

    juce::AudioProcessorValueTreeState apvts;
    std::atomic<int> currentProgram { 37 }; // Init Fluid

    std::array<std::atomic<float>*, 32> bandParams {};
    std::atomic<float>* pFlow = nullptr;
    std::atomic<float>* pRipple = nullptr;
    std::atomic<float>* pTurbulence = nullptr;
    std::atomic<float>* pViscosity = nullptr;
    std::atomic<float>* pPressure = nullptr;
    std::atomic<float>* pGravity = nullptr;
    std::atomic<float>* pDepth = nullptr;
    std::atomic<float>* pDiffusion = nullptr;
    std::atomic<float>* pTension = nullptr;
    std::atomic<float>* pMix = nullptr;
    std::atomic<float>* pBands = nullptr;
    std::atomic<float>* pMode = nullptr;
    std::atomic<float>* pResonance = nullptr;
    std::atomic<float>* pBandAmount = nullptr;
    std::atomic<float>* pFilterFreq = nullptr;
    std::atomic<float>* pOutput = nullptr;
    std::atomic<float>* pFluidOn = nullptr;
    std::atomic<float>* pPower = nullptr;
    std::atomic<float>* pAnimate = nullptr;
    std::atomic<float>* pModAnim = nullptr;
    std::atomic<float>* pTempo = nullptr;

    std::array<std::atomic<float>*, 2> pLfoOn {};
    std::array<std::atomic<float>*, 2> pLfoRate {};
    std::array<std::atomic<float>*, 2> pLfoShape {};
    std::array<std::atomic<float>*, 2> pLfoDepth {};
    std::array<std::atomic<float>*, 2> pLfoPhase {};

    std::array<std::atomic<float>*, 2> pSeqOn {};
    std::array<std::atomic<float>*, 2> pSeqDepth {};
    std::array<std::atomic<float>*, 2> pSeqSwing {};

    std::array<std::atomic<float>*, params::numModSources> pSourcePolarity {};

    std::atomic<float>* pEnvOn = nullptr;
    std::atomic<float>* pEnvAttack = nullptr;
    std::atomic<float>* pEnvRelease = nullptr;
    std::atomic<float>* pEnvAmount = nullptr;

    mutable juce::SpinLock modLock;
    mutable juce::SpinLock snapshotLock;
    std::array<float, 32> sharedModulation {};
    FluidSnapshot sharedSnapshot {};

    juce::AbstractFifo uiEventFifo { 64 };
    std::array<FluidEvent, 64> uiEvents {};
    juce::AbstractFifo audioEventFifo { 64 };
    std::array<FluidEvent, 64> audioEvents {};

    std::atomic<bool> resetRequested { true };
    std::atomic<std::uint32_t> seedRequested { 1u };
    std::atomic<float> fluidEnergy { 0.0f };
    std::atomic<float> envelopeValue { 0.0f };
    std::atomic<float> currentFilterFrequency { 4000.0f };
    std::atomic<float> currentFilterResonance { 0.3f };
    std::atomic<bool> audioProcessed { false };

    std::array<std::array<std::atomic<float>, params::numModSources>, params::numModDestinations> modulationRoutes {};
    std::array<std::atomic<float>, 9> fluidModOffsets {};
    std::array<std::atomic<float>, params::numModSources> sourceCurrent {};
    std::array<std::atomic<float>, params::numModSources> sourceMinimum {};
    std::array<std::atomic<float>, params::numModSources> sourceMaximum {};
    std::array<std::atomic<float>, 32> currentBandModulation {};

    std::array<std::atomic<int>, 2> sequencerStep { 0, 0 };
    std::array<std::array<std::atomic<float>, 16>, 2> sequencerPatterns {};

    double internalBeat = 0.0;
    double lastBeat = 0.0;
    double sampleRate = 44100.0;
    float lfoPhaseState[2] { 0.0f, 0.0f };
    float envelopeSmoothed = 0.0f;
    int lastSequencerStep[2] { -1, -1 };
    float lastFluidModulation[32] {};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (HydraAudioProcessor)
};
} // namespace hydra
