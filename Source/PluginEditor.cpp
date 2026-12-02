#include "PluginEditor.h"
#include "AcnaBrand.h"
#include "AcnaBrandTheme.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace hydra
{
namespace
{
struct MacroDefinition
{
    const char* id;
    const char* label;
    const char* tooltip;
};

const MacroDefinition macroDefinitions[] = {
    { params::flow, "FLOW", "Global directional velocity of the fluid field. Moves disturbances across the spectrum." },
    { params::ripple, "RIPPLE", "Rate of circular wave disturbances entering the field. Creates travelling spectral peaks." },
    { params::turbulence, "TURBULENCE", "Irregular disturbance energy. Higher values create less predictable spectral movement." },
    { params::viscosity, "VISCOSITY", "Damping and inertia. Higher values make spectral motion slower and smoother." },
    { params::pressure, "PRESSURE", "Disturbance intensity and resonant emphasis. Higher values push the field harder." },
    { params::gravity, "GRAVITY", "Directional bias. Negative favours low frequencies, positive favours high frequencies." },
    { params::depth, "DEPTH", "Field damping and propagation depth. Lower values make movement more restrained." },
    { params::diffusion, "DIFFUSION", "Spreads disturbance energy into neighbouring bands. Higher values widen spectral movement." },
    { params::tension, "SURFACE TENSION", "Resistance to rapid deformation. Higher values smooth abrupt spectral changes." },
    { params::mix, "MIX", "Dry/wet balance. 0% is exact dry; 100% is fully processed." }
};

const char* modeLabels[] = { "LP", "HP", "BP", "FLAT", "NOTCH", "COMB", "BELL" };
const char* modeLongNames[] = { "LOW-PASS", "HIGH-PASS", "BAND-PASS", "FLAT", "NOTCH", "COMB", "BELL" };
const char* modeTooltips[] = {
    "Master low-pass after the spectral band bank. MASTER FREQ sets the cutoff.",
    "Master high-pass after the spectral band bank. MASTER FREQ sets the cutoff.",
    "Master band-pass after the spectral band bank. MASTER FREQ sets the centre; RESONANCE sets Q.",
    "Flat/neutral master stage. The spectral band bank is passed through unchanged.",
    "Master notch after the spectral band bank. MASTER FREQ sets the notch; RESONANCE sets Q.",
    "Feedback comb after the spectral band bank. MASTER FREQ sets the comb pitch.",
    "Resonant +6 dB bell after the spectral band bank. MASTER FREQ sets the centre."
};
const char* cardTitles[] = { "FLUID", "LFO 1", "LFO 2", "SEQ 1", "SEQ 2", "ENV FOLLOW" };
} // namespace

HydraAudioProcessorEditor::HydraAudioProcessorEditor (HydraAudioProcessor& processorToUse)
    : AudioProcessorEditor (&processorToUse),
      processor (processorToUse)
{
    setLookAndFeel (&lookAndFeel);
    setOpaque (true);
    tooltipWindow = std::make_unique<juce::TooltipWindow> (this, 650);

    fluidDisplay = std::make_unique<ui::FluidDisplay> (processor);
    fluidDisplay->onBandSelected = [this] (int band) { selectBand (band); };
    addAndMakeVisible (*fluidDisplay);

    bandBank = std::make_unique<ui::BandBank> (processor);
    bandBank->onBandSelected = [this] (int band) { selectBand (band); };
    addAndMakeVisible (*bandBank);

    for (int i = 0; i < 10; ++i)
    {
        const auto destination = params::modDestForParameterID (macroDefinitions[i].id);
        macroKnobs[(size_t) i] = std::make_unique<ui::ParameterKnob> (
            processor.getValueTreeState(), macroDefinitions[i].id, macroDefinitions[i].label, false,
            destination, macroDefinitions[i].tooltip);
        addAndMakeVisible (*macroKnobs[(size_t) i]);
    }

    resonanceSlider = std::make_unique<ui::ParameterSlider> (
        processor.getValueTreeState(), params::resonance, "RESONANCE",
        params::ModDest::resonance,
        "Global band resonance. Higher values make each band narrower and more ringing. Modulatable.");
    amountSlider = std::make_unique<ui::ParameterSlider> (
        processor.getValueTreeState(), params::bandAmount, "BAND AMOUNT",
        params::ModDest::bandAmount,
        "Scales fluid and source modulation of the band bank. 0% leaves the static band curve unchanged. Modulatable.");
    masterFreqSlider = std::make_unique<ui::ParameterSlider> (
        processor.getValueTreeState(), params::filterFreq, "MASTER FREQ",
        params::ModDest::filterFreq,
        "Cutoff, centre or comb pitch for the post-band master filter. Modulatable.");
    addAndMakeVisible (*resonanceSlider);
    addAndMakeVisible (*amountSlider);
    addAndMakeVisible (*masterFreqSlider);

    for (int i = 0; i < 7; ++i)
    {
        auto button = std::make_unique<juce::TextButton> (modeLabels[i]);
        button->setClickingTogglesState (true);
        button->setRadioGroupId (0x1001);
        button->setConnectedEdges (
            (i > 0 ? juce::Button::ConnectedOnLeft : 0)
            | (i < 6 ? juce::Button::ConnectedOnRight : 0));
        button->setTooltip (modeTooltips[i]);
        button->onClick = [this, i] { setModeChoice (i); };
        addAndMakeVisible (*button);
        modeButtons[(size_t) i] = std::move (button);
    }

    modeHelp.setFont (ui::uiFont (7.0f));
    modeHelp.setColour (juce::Label::textColourId, ui::colours::muted);
    modeHelp.setInterceptsMouseClicks (false, false);
    addAndMakeVisible (modeHelp);

    for (int i = 0; i < 3; ++i)
    {
        const int count = i == 0 ? 8 : i == 1 ? 16 : 32;
        auto button = std::make_unique<juce::TextButton> (juce::String (count));
        button->setClickingTogglesState (true);
        button->setRadioGroupId (0x1002);
        button->setConnectedEdges (
            (i > 0 ? juce::Button::ConnectedOnLeft : 0)
            | (i < 2 ? juce::Button::ConnectedOnRight : 0));
        button->onClick = [this, i] { setBandChoice (i); };
        button->setTooltip (i == 0 ? "8 broad spectral bands" : i == 1 ? "16 general-purpose bands"
                                                                       : "32 detailed spectral bands");
        addAndMakeVisible (*button);
        bandButtons[(size_t) i] = std::move (button);
    }

    presetBox.addItemList ([] {
        juce::StringArray names;
        for (int i = 0; i < factoryPresetCount; ++i)
            names.add (factoryPresets()[(size_t) i].name);
        return names;
    }(), 1);
    presetBox.setTooltip ("Factory program. 40 presets across six fluid families plus Init Fluid.");
    presetBox.setSelectedId (processor.getCurrentProgram() + 1, juce::dontSendNotification);
    presetBox.onChange = [this] {
        if (updatingPresetBox)
            return;
        const int index = presetBox.getSelectedId() - 1;
        if (index >= 0 && index < factoryPresetCount)
            processor.setCurrentProgram (index);
    };
    addAndMakeVisible (presetBox);

    presetPrev.setConnectedEdges (juce::Button::ConnectedOnRight);
    presetNext.setConnectedEdges (juce::Button::ConnectedOnLeft);
    presetPrev.setTooltip ("Previous preset");
    presetNext.setTooltip ("Next preset");
    presetPrev.onClick = [this] { stepPreset (-1); };
    presetNext.onClick = [this] { stepPreset (1); };
    addAndMakeVisible (presetPrev);
    addAndMakeVisible (presetNext);

    disturbButton.setTooltip ("Re-seed the fluid field, randomise the two sequencers, and inject two disturbances.");
    disturbButton.onClick = [this] {
        processor.randomiseFluid();
        processor.randomiseSequencers();
        refreshStaticUI();
    };
    addAndMakeVisible (disturbButton);

    for (int i = 0; i < 7; ++i)
        modeBox.addItem (modeLongNames[i], i + 1);
    modeBox.setTooltip ("Master filter topology applied after the spectral band bank. "
                        "Use MASTER FREQ and RESONANCE to hear and see its effect.");
    modeBoxAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (
        processor.getValueTreeState(), params::mode, modeBox);
    addAndMakeVisible (modeBox);

    bandsLabel.setText ("BANDS", juce::dontSendNotification);
    bandsLabel.setJustificationType (juce::Justification::centredRight);
    bandsLabel.setFont (ui::uiFont (7.6f));
    bandsLabel.setColour (juce::Label::textColourId, ui::colours::muted);
    bandsLabel.setInterceptsMouseClicks (false, false);
    addAndMakeVisible (bandsLabel);

    modeLabel.setText ("MODE", juce::dontSendNotification);
    modeLabel.setJustificationType (juce::Justification::centredRight);
    modeLabel.setFont (ui::uiFont (7.6f));
    modeLabel.setColour (juce::Label::textColourId, ui::colours::muted);
    modeLabel.setInterceptsMouseClicks (false, false);
    addAndMakeVisible (modeLabel);

    powerButton.setClickingTogglesState (true);
    powerButton.setTooltip ("Bypass the whole effect");
    addAndMakeVisible (powerButton);
    powerAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
        processor.getValueTreeState(), params::power, powerButton);

    animateButton.setClickingTogglesState (true);
    animateButton.setTooltip ("Animate the water surface. Off by default to keep the display static.");
    addAndMakeVisible (animateButton);
    animateAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
        processor.getValueTreeState(), params::animate, animateButton);

    modAnimButton = std::make_unique<juce::TextButton> ("MOD ANIM");
    modAnimButton->setClickingTogglesState (true);
    modAnimButton->setTooltip ("Animate modulation ranges and current-value markers. Independent of water animation.");
    addAndMakeVisible (*modAnimButton);
    modAnimAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
        processor.getValueTreeState(), params::modAnim, *modAnimButton);

    statusLabel.setFont (ui::monoFont (7.4f));
    statusLabel.setColour (juce::Label::textColourId, ui::colours::muted);
    statusLabel.setInterceptsMouseClicks (false, false);
    addAndMakeVisible (statusLabel);

    infoLabel.setFont (ui::monoFont (7.0f));
    infoLabel.setColour (juce::Label::textColourId, ui::colours::mutedDark);
    infoLabel.setJustificationType (juce::Justification::centredRight);
    infoLabel.setInterceptsMouseClicks (false, false);
    addAndMakeVisible (infoLabel);

    const params::ModSource sourceOrder[] = {
        params::ModSource::lfo1, params::ModSource::lfo2,
        params::ModSource::seq1, params::ModSource::seq2, params::ModSource::env
    };
    const juce::String sourceText[] = { "LFO 1", "LFO 2", "SEQ 1", "SEQ 2", "ENV" };
    const char* polarityIDs[] = {
        params::lfoPolarity[0], params::lfoPolarity[1],
        params::seqPolarity[0], params::seqPolarity[1], params::envPolarity
    };
    for (int i = 0; i < 5; ++i)
    {
        sourceBadges[(size_t) i] = std::make_unique<ui::ModSourceBadge> (sourceOrder[i], sourceText[i]);
        addAndMakeVisible (*sourceBadges[(size_t) i]);

        auto polarity = std::make_unique<juce::TextButton> ("BIP");
        polarity->setTooltip ("Bipolar moves positive and negative around the target. Unipolar moves only positive.");
        const juce::String polarityID (polarityIDs[i]);
        const juce::String sourceName (sourceText[i]);
        polarity->onClick = [this, polarityID, sourceName]
        {
            auto* parameter = dynamic_cast<juce::AudioParameterChoice*> (
                processor.getValueTreeState().getParameter (polarityID));
            if (parameter == nullptr)
                return;
            const int current = parameter->getIndex();
            parameter->setValueNotifyingHost (parameter->convertTo0to1 (current == 1 ? 0.0f : 1.0f));
            syncPolarityButtons();
            showTransientStatus (sourceName + (current == 1 ? "  >  unipolar" : "  >  bipolar"));
        };
        addAndMakeVisible (*polarity);
        polarityButtons[(size_t) i] = std::move (polarity);
    }

    for (int i = 0; i < 2; ++i)
    {
        lfoWaves[(size_t) i] = std::make_unique<ui::LfoWave> (processor.getValueTreeState(), i);
        addAndMakeVisible (*lfoWaves[(size_t) i]);

        auto onButton = std::make_unique<juce::TextButton> ("ON");
        onButton->setClickingTogglesState (true);
        onButton->setTooltip (juce::String ("Enable LFO ") + juce::String (i + 1) + " as a modulation source.");
        addAndMakeVisible (*onButton);
        lfoOnAttachments[(size_t) i] = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
            processor.getValueTreeState(), params::lfoOn[i], *onButton);
        lfoOnButtons[(size_t) i] = std::move (onButton);

        auto rate = std::make_unique<juce::ComboBox>();
        rate->addItemList ({ "1/1", "1/2", "1/4", "1/8", "1/16", "1/32" }, 1);
        rate->setTooltip ("Tempo-synced LFO rate.");
        lfoRateAttachments[(size_t) i] = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (
            processor.getValueTreeState(), params::lfoRate[i], *rate);
        addAndMakeVisible (*rate);
        lfoRateBoxes[(size_t) i] = std::move (rate);

        auto shape = std::make_unique<juce::ComboBox>();
        shape->addItemList ({ "SINE", "TRI", "SAW", "SQR" }, 1);
        shape->setTooltip ("LFO waveform.");
        lfoShapeAttachments[(size_t) i] = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (
            processor.getValueTreeState(), params::lfoShape[i], *shape);
        addAndMakeVisible (*shape);
        lfoShapeBoxes[(size_t) i] = std::move (shape);

        lfoDepthKnobs[(size_t) i] = std::make_unique<ui::ParameterKnob> (
            processor.getValueTreeState(), params::lfoDepth[i], "DEPTH", true,
            params::ModDest::count, "Source depth. Drag the LFO badge onto a control to route it.");
        lfoPhaseKnobs[(size_t) i] = std::make_unique<ui::ParameterKnob> (
            processor.getValueTreeState(), params::lfoPhase[i], "PHASE", true,
            params::ModDest::count, "LFO phase offset.");
        addAndMakeVisible (*lfoDepthKnobs[(size_t) i]);
        addAndMakeVisible (*lfoPhaseKnobs[(size_t) i]);

        sequenceBars[(size_t) i] = std::make_unique<ui::SequenceBars> (processor, i);
        addAndMakeVisible (*sequenceBars[(size_t) i]);

        auto seqOn = std::make_unique<juce::TextButton> ("ON");
        seqOn->setClickingTogglesState (true);
        seqOn->setTooltip (juce::String ("Enable sequencer ") + juce::String (i + 1)
                           + " as a modulation source and field trigger.");
        addAndMakeVisible (*seqOn);
        seqOnAttachments[(size_t) i] = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
            processor.getValueTreeState(), params::seqOn[i], *seqOn);
        seqOnButtons[(size_t) i] = std::move (seqOn);

        seqDepthKnobs[(size_t) i] = std::make_unique<ui::ParameterKnob> (
            processor.getValueTreeState(), params::seqDepth[i], "DEPTH", true,
            params::ModDest::count, "Source depth. Drag the SEQ badge onto a control to route it.");
        seqSwingKnobs[(size_t) i] = std::make_unique<ui::ParameterKnob> (
            processor.getValueTreeState(), params::seqSwing[i], "SWING", true,
            params::ModDest::count, "Sequencer swing amount.");
        addAndMakeVisible (*seqDepthKnobs[(size_t) i]);
        addAndMakeVisible (*seqSwingKnobs[(size_t) i]);
    }

    envMeter = std::make_unique<ui::EnvMeter> (processor);
    addAndMakeVisible (*envMeter);

    envOnButton = std::make_unique<juce::TextButton> ("ON");
    envOnButton->setClickingTogglesState (true);
    envOnButton->setTooltip ("Enable the envelope follower as a modulation source.");
    addAndMakeVisible (*envOnButton);
    envOnAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
        processor.getValueTreeState(), params::envOn, *envOnButton);

    envAttackKnob = std::make_unique<ui::ParameterKnob> (
        processor.getValueTreeState(), params::envAttack, "ATTACK", true,
        params::ModDest::count, "Envelope follower attack time.");
    envReleaseKnob = std::make_unique<ui::ParameterKnob> (
        processor.getValueTreeState(), params::envRelease, "RELEASE", true,
        params::ModDest::count, "Envelope follower release time.");
    envAmountKnob = std::make_unique<ui::ParameterKnob> (
        processor.getValueTreeState(), params::envAmount, "AMOUNT", true,
        params::ModDest::count, "Envelope source depth. Drag the ENV badge onto a control to route it.");
    addAndMakeVisible (*envAttackKnob);
    addAndMakeVisible (*envReleaseKnob);
    addAndMakeVisible (*envAmountKnob);

    fluidOnButton = std::make_unique<juce::TextButton> ("ON");
    fluidOnButton->setClickingTogglesState (true);
    fluidOnButton->setTooltip ("Enable the hydrodynamic engine. Audio modulation continues whenever the engine is running, even with UI animation off.");
    addAndMakeVisible (*fluidOnButton);
    fluidOnAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
        processor.getValueTreeState(), params::fluidOn, *fluidOnButton);

    fluidDisturbButton = std::make_unique<juce::TextButton> ("DISTURB FIELD");
    fluidDisturbButton->setTooltip ("Inject two new disturbances into the native fluid engine");
    fluidDisturbButton->onClick = [this] {
        processor.randomiseFluid();
        fluidDisplay->refreshFromProcessor();
        fluidDisplay->repaint();
    };
    addAndMakeVisible (*fluidDisturbButton);

    registerParameterListeners();
    configureModulationTargets();

    processor.onPresetChanged = [this] {
        syncPresetBox();
        triggerAsyncUpdate();
    };

    setResizable (true, true);
    setResizeLimits (1200, 800, 2200, 1467);
    if (auto* boundsConstrainer = getConstrainer())
        boundsConstrainer->setFixedAspectRatio (1.5f);

    setSize (1440, 960);
    selectBand (16);
    syncPresetBox();
    syncBandButtons();
    syncModeButtons();
    syncPolarityButtons();
    updateAnimationState();
    updateStatusText();

    juce::Component::SafePointer<HydraAudioProcessorEditor> safeThis (this);
    juce::Timer::callAfterDelay (260, [safeThis] {
        if (safeThis != nullptr)
            safeThis->refreshStaticUI();
    });

    const auto presetOverride = juce::SystemStats::getEnvironmentVariable ("HYDRA_PRESET", {});
    if (presetOverride.isNotEmpty())
        processor.setCurrentProgram (juce::jlimit (0, factoryPresetCount - 1, presetOverride.getIntValue()));

    if (juce::SystemStats::getEnvironmentVariable ("HYDRA_ANIMATE", {}) == "1")
        processor.setAnimated (true);

    if (juce::SystemStats::getEnvironmentVariable ("HYDRA_DEMO_ROUTES", {}) == "1")
    {
        processor.setModulationAmount (params::ModDest::flow, params::ModSource::lfo1, 0.55f);
        processor.setModulationAmount (params::ModDest::viscosity, params::ModSource::lfo2, -0.35f);
        processor.setModulationAmount (params::ModDest::mix, params::ModSource::env, -0.6f);
        processor.setModulationAmount (params::ModDest::filterFreq, params::ModSource::seq1, 0.4f);
        processor.setModulationAmount (params::ModDest::bandGain, params::ModSource::seq2, 0.8f);
        refreshModulationTargets();
    }

    const auto snapshotPath = juce::SystemStats::getEnvironmentVariable ("HYDRA_SNAPSHOT", {});
    if (snapshotPath.isNotEmpty())
    {
        juce::Timer::callAfterDelay (1400, [safeThis, snapshotPath] {
            if (safeThis == nullptr)
                return;
            const auto image = safeThis->createComponentSnapshot (safeThis->getLocalBounds(), true, 1.0f);
            juce::File file (snapshotPath);
            file.deleteFile();
            if (auto stream = file.createOutputStream())
            {
                juce::PNGImageFormat png;
                png.writeImageToStream (image, *stream);
            }
        });
    }
}

HydraAudioProcessorEditor::~HydraAudioProcessorEditor()
{
    stopTimer();
    cancelPendingUpdate();
    processor.onPresetChanged = nullptr;
    removeParameterListeners();
    setLookAndFeel (nullptr);
}

void HydraAudioProcessorEditor::registerParameterListeners()
{
    listenerIDs.clear();
    const char* simpleIDs[] = {
        params::flow, params::ripple, params::turbulence, params::viscosity, params::pressure,
        params::gravity, params::depth, params::diffusion, params::tension, params::mix,
        params::bands, params::mode, params::resonance, params::bandAmount, params::filterFreq,
        params::output, params::fluidOn, params::power, params::animate, params::tempo,
        params::envOn, params::envAttack, params::envRelease, params::envAmount,
        params::modAnim
    };
    for (auto* id : simpleIDs)
        listenerIDs.add (id);

    for (int i = 0; i < 5; ++i)
    {
        const char* ids[] = {
            params::lfoPolarity[0], params::lfoPolarity[1],
            params::seqPolarity[0], params::seqPolarity[1], params::envPolarity
        };
        listenerIDs.add (ids[i]);
    }

    for (int i = 0; i < 2; ++i)
    {
        listenerIDs.add (params::lfoOn[i]);
        listenerIDs.add (params::lfoRate[i]);
        listenerIDs.add (params::lfoShape[i]);
        listenerIDs.add (params::lfoDepth[i]);
        listenerIDs.add (params::lfoPhase[i]);
        listenerIDs.add (params::seqOn[i]);
        listenerIDs.add (params::seqDepth[i]);
        listenerIDs.add (params::seqSwing[i]);
    }

    for (int i = 0; i < 32; ++i)
        listenerIDs.add (params::band (i));

    for (const auto& id : listenerIDs)
        processor.getValueTreeState().addParameterListener (id, this);
}

void HydraAudioProcessorEditor::removeParameterListeners()
{
    for (const auto& id : listenerIDs)
        processor.getValueTreeState().removeParameterListener (id, this);
    listenerIDs.clear();
}

void HydraAudioProcessorEditor::parameterChanged (const juce::String&, float)
{
    triggerAsyncUpdate();
}

void HydraAudioProcessorEditor::handleAsyncUpdate()
{
    refreshStaticUI();
    updateAnimationState();
}

void HydraAudioProcessorEditor::refreshStaticUI()
{
    if (fluidDisplay != nullptr)
        fluidDisplay->refreshFromProcessor();
    if (bandBank != nullptr)
        bandBank->refreshFromProcessor();

    syncPresetBox();
    syncBandButtons();
    syncModeButtons();
    syncPolarityButtons();
    updateModeHelp();

    for (auto& wave : lfoWaves)
        if (wave != nullptr)
            wave->refresh();
    for (auto& bars : sequenceBars)
        if (bars != nullptr)
            bars->refresh();
    if (envMeter != nullptr)
        envMeter->refresh();

    updateStatusText();
    refreshModulationTargets();
    refreshModulationVisuals();
    repaint();
}

void HydraAudioProcessorEditor::syncPresetBox()
{
    const int index = juce::jlimit (0, factoryPresetCount - 1, processor.getCurrentProgram());
    if (presetBox.getSelectedId() != index + 1)
    {
        updatingPresetBox = true;
        presetBox.setSelectedId (index + 1, juce::dontSendNotification);
        updatingPresetBox = false;
    }
}

void HydraAudioProcessorEditor::syncBandButtons()
{
    const int index = juce::jlimit (0, 2, juce::roundToInt (
        processor.getValueTreeState().getRawParameterValue (params::bands)->load()));
    for (int i = 0; i < 3; ++i)
        bandButtons[(size_t) i]->setToggleState (i == index, juce::dontSendNotification);
}

void HydraAudioProcessorEditor::syncModeButtons()
{
    const int index = juce::jlimit (0, 6, juce::roundToInt (
        processor.getValueTreeState().getRawParameterValue (params::mode)->load()));
    for (int i = 0; i < 7; ++i)
        modeButtons[(size_t) i]->setToggleState (i == index, juce::dontSendNotification);
    updateModeHelp();
}

void HydraAudioProcessorEditor::setBandChoice (int index)
{
    if (auto* parameter = dynamic_cast<juce::AudioParameterChoice*> (
            processor.getValueTreeState().getParameter (params::bands)))
        parameter->setValueNotifyingHost (parameter->convertTo0to1 ((float) index));
}

void HydraAudioProcessorEditor::setModeChoice (int index)
{
    if (auto* parameter = dynamic_cast<juce::AudioParameterChoice*> (
            processor.getValueTreeState().getParameter (params::mode)))
        parameter->setValueNotifyingHost (parameter->convertTo0to1 ((float) juce::jlimit (0, 6, index)));
}

void HydraAudioProcessorEditor::selectBand (int band)
{
    selectedBand = juce::jlimit (0, processor.getBandCount() - 1, band);
    if (fluidDisplay != nullptr)
        fluidDisplay->setSelectedBand (selectedBand);
    if (bandBank != nullptr)
        bandBank->setSelectedBand (selectedBand);
    repaint();
}

void HydraAudioProcessorEditor::stepPreset (int direction)
{
    const int count = processor.getPresetCount();
    const int next = (processor.getCurrentProgram() + direction + count) % count;
    processor.setCurrentProgram (next);
}

void HydraAudioProcessorEditor::configureModulationTargets()
{
    const auto setupTarget = [this] (auto& target, params::ModDest)
    {
        target.onModulationMenu = [this] (params::ModDest dest) { showModulationMenu (dest); };
        target.onModulationDrop = [this] (params::ModDest dest, params::ModSource source)
        {
            assignModulation (dest, source, dest == params::ModDest::bandGain ? 1.0f : 0.5f);
        };
        target.onModulationAmount = [this] (params::ModDest dest, params::ModSource source, float amount)
        {
            processor.setModulationAmount (dest, source, amount);
            showTransientStatus (juce::String (params::modSourceName (source)) + "  >  "
                                 + juce::String (params::modDestName (dest)) + "  "
                                 + juce::String (juce::roundToInt (amount * 100.0f)) + "%");
        };
        target.getRouteAmount = [this] (params::ModDest dest, params::ModSource source)
        {
            return processor.getModulationAmount (dest, source);
        };
        target.getModulationVisual = [this] (params::ModDest dest)
        {
            return getModulationVisual (dest);
        };
    };

    for (int i = 0; i < 10; ++i)
        setupTarget (*macroKnobs[(size_t) i], params::modDestForParameterID (macroDefinitions[i].id));

    setupTarget (*resonanceSlider, params::ModDest::resonance);
    setupTarget (*amountSlider, params::ModDest::bandAmount);
    setupTarget (*masterFreqSlider, params::ModDest::filterFreq);

    bandBank->onModulationMenu = [this] { showModulationMenu (params::ModDest::bandGain); };
    bandBank->onModulationDrop = [this] (params::ModSource source)
    {
        assignModulation (params::ModDest::bandGain, source, 1.0f);
    };
    bandBank->onModulationAmount = [this] (params::ModDest destination, params::ModSource source, float amount)
    {
        processor.setModulationAmount (destination, source, amount);
        showTransientStatus (juce::String (params::modSourceName (source)) + "  >  Band Gain  "
                             + juce::String (juce::roundToInt (amount * 100.0f)) + "%");
    };
    bandBank->getRouteAmount = [this] (params::ModDest destination, params::ModSource source)
    {
        return processor.getModulationAmount (destination, source);
    };
}

void HydraAudioProcessorEditor::showModulationMenu (params::ModDest destination)
{
    juce::PopupMenu menu;
    menu.addSectionHeader (juce::String ("MODULATE  ") + params::modDestName (destination));

    bool anyAssigned = false;
    for (int source = 0; source < params::numModSources; ++source)
    {
        const float current = processor.getModulationAmount (destination, (params::ModSource) source);
        const bool assigned = std::abs (current) > 0.001f;
        anyAssigned = anyAssigned || assigned;

        juce::String item (params::modSourceName ((params::ModSource) source));
        if (assigned)
            item << "   " << juce::String (juce::roundToInt (current * 100.0f)) << "%";
        menu.addItem (200 + source, item, true, assigned);
    }

    menu.addSeparator();
    menu.addItem (-1, "Drag coloured depth handles to dial amount", false, false);
    if (anyAssigned)
        menu.addItem (999, "Clear modulation on this control");

    juce::Component::SafePointer<HydraAudioProcessorEditor> safeThis (this);
    menu.showMenuAsync (juce::PopupMenu::Options(), [safeThis, destination] (int result)
    {
        if (safeThis == nullptr || result == 0)
            return;

        if (result == 999)
        {
            safeThis->processor.clearModulation (destination);
            safeThis->refreshModulationTargets();
            safeThis->showTransientStatus ("Modulation cleared on " + juce::String (params::modDestName (destination)));
            return;
        }

        const int source = result - 200;
        if (source < 0 || source >= params::numModSources)
            return;

        const float current = safeThis->processor.getModulationAmount (destination, (params::ModSource) source);
        if (std::abs (current) > 0.001f)
            safeThis->assignModulation (destination, (params::ModSource) source, 0.0f);
        else
            safeThis->assignModulation (destination, (params::ModSource) source,
                                        destination == params::ModDest::bandGain ? 1.0f : 0.5f);
    });
}

void HydraAudioProcessorEditor::assignModulation (params::ModDest destination, params::ModSource source, float amount)
{
    processor.setModulationAmount (destination, source, amount);
    refreshModulationTargets();

    const juce::String sourceName (params::modSourceName (source));
    const juce::String destName (params::modDestName (destination));
    if (std::abs (amount) < 0.001f)
        showTransientStatus (sourceName + " removed from " + destName);
    else
        showTransientStatus (sourceName + "  >  " + destName + "  "
                             + juce::String (juce::roundToInt (amount * 100.0f)) + "%");
}

void HydraAudioProcessorEditor::refreshModulationTargets()
{
    for (auto& knob : macroKnobs)
        if (knob != nullptr)
            knob->updateRoutingLayout();
    if (resonanceSlider != nullptr) resonanceSlider->updateRoutingLayout();
    if (amountSlider != nullptr) amountSlider->updateRoutingLayout();
    if (masterFreqSlider != nullptr) masterFreqSlider->updateRoutingLayout();
    if (bandBank != nullptr) bandBank->repaint();
    repaint();
}

void HydraAudioProcessorEditor::showTransientStatus (const juce::String& message)
{
    statusLabel.setText (message, juce::dontSendNotification);
    juce::Component::SafePointer<HydraAudioProcessorEditor> safeThis (this);
    juce::Timer::callAfterDelay (2200, [safeThis]
    {
        if (safeThis != nullptr)
            safeThis->updateStatusText();
    });
}

void HydraAudioProcessorEditor::syncPolarityButtons()
{
    const char* ids[] = {
        params::lfoPolarity[0], params::lfoPolarity[1],
        params::seqPolarity[0], params::seqPolarity[1], params::envPolarity
    };
    for (int i = 0; i < 5; ++i)
    {
        const bool bipolar = processor.getValueTreeState().getRawParameterValue (ids[i])->load() > 0.5f;
        polarityButtons[(size_t) i]->setButtonText (bipolar ? "BIP" : "UNI");
        polarityButtons[(size_t) i]->setToggleState (bipolar, juce::dontSendNotification);
    }
}

params::ModulationVisual HydraAudioProcessorEditor::getModulationVisual (params::ModDest destination) const
{
    params::ModulationVisual visual;
    float current = 0.0f;
    float minimum = 0.0f;
    float maximum = 0.0f;

    if (const char* parameterID = params::modDestParameterID (destination))
        if (auto* parameter = processor.getValueTreeState().getParameter (parameterID))
            visual.base = parameter->getValue();

    for (int source = 0; source < params::numModSources; ++source)
    {
        const float amount = processor.getModulationAmount (destination, (params::ModSource) source);
        if (std::abs (amount) < 0.001f)
            continue;

        const float srcCurrent = processor.getSourceCurrent ((params::ModSource) source);
        const float srcMin = processor.getSourceMinimum ((params::ModSource) source);
        const float srcMax = processor.getSourceMaximum ((params::ModSource) source);
        current += srcCurrent * amount;
        if (amount >= 0.0f)
        {
            minimum += srcMin * amount;
            maximum += srcMax * amount;
        }
        else
        {
            minimum += srcMax * amount;
            maximum += srcMin * amount;
        }
        visual.active = true;
    }

    float scale = 1.0f;
    if (destination == params::ModDest::gravity)
        scale = 0.5f;
    else if (destination == params::ModDest::filterFreq)
        scale = 0.2f;

    visual.current = current * scale;
    visual.minimum = minimum * scale;
    visual.maximum = maximum * scale;
    return visual;
}

void HydraAudioProcessorEditor::refreshModulationVisuals()
{
    for (auto& knob : macroKnobs)
        if (knob != nullptr)
            knob->refreshModulationVisuals();
    if (resonanceSlider != nullptr) resonanceSlider->refreshModulationVisuals();
    if (amountSlider != nullptr) amountSlider->refreshModulationVisuals();
    if (masterFreqSlider != nullptr) masterFreqSlider->refreshModulationVisuals();
    if (bandBank != nullptr) bandBank->repaint();
}

void HydraAudioProcessorEditor::updateModeHelp()
{
    const int mode = processor.getFilterMode();
    const auto frequency = params::formatFrequency (processor.getFilterFrequency());
    juce::String text;
    switch (mode)
    {
        case 0: text = "Post-band low-pass  /  " + frequency; break;
        case 1: text = "Post-band high-pass  /  " + frequency; break;
        case 2: text = "Post-band band-pass  /  " + frequency; break;
        case 3: text = "Flat master stage  /  band bank passes through"; break;
        case 4: text = "Post-band notch  /  " + frequency; break;
        case 5: text = "Feedback comb  /  pitch " + frequency; break;
        case 6: text = "Post-band bell +6 dB  /  " + frequency; break;
        default: text = "Master filter"; break;
    }
    modeHelp.setText (text, juce::dontSendNotification);
}

void HydraAudioProcessorEditor::updateAnimationState()
{
    const bool animateWater = processor.isAnimated();
    const bool animateModulation = processor.isModAnimated();
    const bool needsTimer = animateWater || animateModulation;

    if (needsTimer && !isTimerRunning())
        startTimerHz (24);
    else if (!needsTimer && isTimerRunning())
        stopTimer();

    if (!animateWater)
    {
        if (fluidDisplay != nullptr)
            fluidDisplay->refreshFromProcessor();
        if (envMeter != nullptr)
            envMeter->refresh();
        repaint();
    }
    updateStatusText();
}

void HydraAudioProcessorEditor::updateStatusText()
{
    const auto& state = processor.getValueTreeState();
    const bool fluidOn = state.getRawParameterValue (params::fluidOn)->load() > 0.5f;
    const bool powerOn = state.getRawParameterValue (params::power)->load() > 0.5f;
    const bool animate = processor.isAnimated();
    const int bands = processor.getBandCount();
    const double sr = processor.getSampleRate() > 0.0 ? processor.getSampleRate() : 44100.0;

    juce::String status;
    if (! powerOn)
        status = "PROCESSING BYPASSED";
    else if (! fluidOn)
        status = "FLUID ENGINE SUSPENDED";
    else
        status = "FLUID ENGINE RUNNING";
    status << "  /  UI " << (animate ? "ANIMATED" : "STATIC")
           << "  /  MOD " << (processor.isModAnimated() ? "ANIMATED" : "STATIC")
           << "  /  RIGHT-CLICK TO ASSIGN  /  DRAG DEPTH HANDLES";
    statusLabel.setText (status, juce::dontSendNotification);
    infoLabel.setText (juce::String (bands) + " BANDS  /  "
                           + juce::String (sr / 1000.0, 1) + " kHz  /  ZERO LATENCY  /  VST3",
                       juce::dontSendNotification);
}

void HydraAudioProcessorEditor::timerCallback()
{
    const bool animateWater = processor.isAnimated();
    const bool animateModulation = processor.isModAnimated();
    if (! animateWater && ! animateModulation)
    {
        stopTimer();
        return;
    }

    if (animateWater)
    {
        if (fluidDisplay != nullptr)
            fluidDisplay->refreshFromProcessor();
        if (envMeter != nullptr)
            envMeter->refresh();
        for (auto& bars : sequenceBars)
            if (bars != nullptr)
                bars->refresh();
    }
    else if (animateModulation)
    {
        if (fluidDisplay != nullptr)
            fluidDisplay->refreshModulationOnly();
        if (bandBank != nullptr)
            bandBank->refreshFromProcessor();
    }

    if (animateModulation)
        refreshModulationVisuals();

    if (fluidDisplay != nullptr)
        fluidDisplay->repaint();
}

bool HydraAudioProcessorEditor::keyPressed (const juce::KeyPress& key)
{
    if (acna::brandtheme::handleThemeKey (key))
    {
        repaint();
        return true;
    }
    return false;
}

void HydraAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (ui::colours::bg);

    juce::ColourGradient glow (juce::Colour (0xff0b1d26), (float) getWidth() * 0.5f, 0.0f,
                               ui::colours::bg, (float) getWidth() * 0.5f, 260.0f, true);
    g.setGradientFill (glow);
    g.fillRect (getLocalBounds());

    paintHeader (g, headerBounds);

    // Knob row dividers.
    g.setColour (ui::colours::line.withAlpha (0.38f));
    const int slot = std::max (1, knobBounds.getWidth() / 10);
    for (int i = 1; i < 10; ++i)
    {
        const int x = knobBounds.getX() + slot * i;
        g.drawVerticalLine (x, (float) knobBounds.getY() + 10.0f, (float) knobBounds.getBottom() - 10.0f);
    }

    paintFilterPanel (g);
    paintDock (g);

    g.setColour (ui::colours::line.withAlpha (0.55f));
    g.drawHorizontalLine (statusBounds.getY(), (float) statusBounds.getX(), (float) statusBounds.getRight());
}

void HydraAudioProcessorEditor::paintHeader (juce::Graphics& g, juce::Rectangle<int> bounds)
{
    const int x = bounds.getX() + 4;
    acna::brand::drawMark (g, juce::Rectangle<int> (x, bounds.getY() + 5, 18, 18).toFloat(),
                           ui::colours::text, ui::colours::textBright);

    g.setColour (ui::colours::textBright);
    g.setFont (ui::uiFont (29.0f));
    g.drawText ("HYDRA", x + 24, bounds.getY() + 20, 240, 32, juce::Justification::centredLeft, false);

    g.setColour (ui::colours::muted);
    g.setFont (ui::uiFont (6.4f));
    g.drawText ("HYDRODYNAMIC SPECTRAL PROCESSOR", x + 26, bounds.getY() + 50, 260, 10,
                juce::Justification::centredLeft, false);

    g.setColour (ui::colours::line.withAlpha (0.7f));
    g.drawVerticalLine (bounds.getX() + 278, (float) bounds.getY() + 8.0f, (float) bounds.getBottom() - 6.0f);
    g.drawHorizontalLine (bounds.getBottom(), (float) bounds.getX(), (float) bounds.getRight());
}

void HydraAudioProcessorEditor::paintFilterPanel (juce::Graphics& g)
{
    ui::drawPanel (g, filterBounds.toFloat(), 4.0f);

    g.setColour (ui::colours::muted);
    g.setFont (ui::uiFont (7.8f));
    const int modeY = modeButtons[0]->getBounds().getY();
    g.drawText ("MASTER FILTER  /  POST-BAND", filterBounds.getX() + 14, modeY - 15, 220, 12,
                juce::Justification::centredLeft, false);
    g.drawText ("SPECTRAL BANK", bandBank->getBounds().getX(), bandBank->getBounds().getY() - 14,
                bandBank->getBounds().getWidth(), 12, juce::Justification::centredLeft, false);

    g.setColour (ui::colours::line.withAlpha (0.55f));
    g.drawVerticalLine (filterBounds.getX() + 266, (float) filterBounds.getY() + 12.0f,
                        (float) filterBounds.getBottom() - 12.0f);
}

void HydraAudioProcessorEditor::paintDock (juce::Graphics& g)
{
    ui::drawPanel (g, dockBounds.toFloat(), 4.0f);

    g.setColour (ui::colours::muted);
    g.setFont (ui::uiFont (7.8f));
    g.drawText ("MODULATION", dockBounds.getX() + 14, dockBounds.getY() + 7, 160, 12,
                juce::Justification::centredLeft, false);

    for (int i = 0; i < 6; ++i)
    {
        const auto c = cardBounds[(size_t) i].toFloat();
        juce::ColourGradient card (ui::colours::panelAlt.brighter (0.035f), c.getX(), c.getY(),
                                   ui::colours::panelDeep, c.getX(), c.getBottom(), false);
        g.setGradientFill (card);
        g.fillRoundedRectangle (c, 3.0f);
        g.setColour (ui::colours::line.withAlpha (0.8f));
        g.drawRoundedRectangle (c.reduced (0.5f), 3.0f, 1.0f);

        if (i == 0)
        {
            g.setColour (ui::colours::text.withAlpha (0.88f));
            g.setFont (ui::uiFont (7.8f));
            g.drawText (cardTitles[0], cardBounds[0].getX() + 9, cardBounds[0].getY() + 5,
                        130, 12, juce::Justification::centredLeft, false);

            g.setColour (ui::colours::mutedDark);
            g.setFont (ui::monoFont (6.4f));
            g.drawText ("(ENGINE)", cardBounds[0].getX() + 52, cardBounds[0].getY() + 6, 60, 10,
                        juce::Justification::centredLeft, false);
            const int tx = cardBounds[0].getX() + 10;
            const int ty = cardBounds[0].getY() + 88;
            g.setColour (ui::colours::muted);
            g.setFont (ui::monoFont (6.4f));
            g.drawText ("FLOW  >  BAND GAIN", tx, ty, 180, 10, juce::Justification::centredLeft, false);
            g.drawText ("RIPPLE  >  FIELD", tx, ty + 14, 180, 10, juce::Justification::centredLeft, false);
            g.drawText ("TURBULENCE  >  FIELD", tx, ty + 28, 180, 10, juce::Justification::centredLeft, false);
        }
    }
}

void HydraAudioProcessorEditor::resized()
{
    auto area = getLocalBounds().reduced (12, 10);

    headerBounds = area.removeFromTop (58);
    area.removeFromTop (8);

    statusBounds = area.removeFromBottom (18);
    area.removeFromBottom (2);

    dockBounds = area.removeFromBottom (178);
    area.removeFromBottom (8);

    filterBounds = area.removeFromBottom (172);
    area.removeFromBottom (8);

    knobBounds = area.removeFromBottom (150);
    area.removeFromBottom (8);

    visualBounds = area;
    fluidDisplay->setBounds (visualBounds);

    layoutHeader (headerBounds);
    layoutDock (dockBounds);

    const int slot = std::max (1, knobBounds.getWidth() / 10);
    auto knobArea = knobBounds;
    for (int i = 0; i < 10; ++i)
    {
        auto b = knobArea.removeFromLeft (slot).reduced (2, 0);
        macroKnobs[(size_t) i]->setBounds (b);
    }

    auto filterContent = filterBounds.reduced (14, 10);
    auto left = filterContent.removeFromLeft (250);
    filterContent.removeFromLeft (8);

    auto bankArea = filterContent;
    bankArea.removeFromTop (14);
    bandBank->setBounds (bankArea);

    auto modeArea = left.removeFromTop (18);
    modeArea = left.removeFromTop (30);
    const int buttonWidth = (modeArea.getWidth() - 6 * 4) / 7;
    for (int i = 0; i < 7; ++i)
    {
        auto b = modeArea.removeFromLeft (buttonWidth);
        if (i < 6)
            modeArea.removeFromLeft (4);
        modeButtons[(size_t) i]->setBounds (b);
    }

    left.removeFromTop (3);
    modeHelp.setBounds (left.removeFromTop (14));
    left.removeFromTop (3);
    resonanceSlider->setBounds (left.removeFromTop (26));
    left.removeFromTop (3);
    amountSlider->setBounds (left.removeFromTop (26));
    left.removeFromTop (3);
    masterFreqSlider->setBounds (left.removeFromTop (26));

    auto dockContent = dockBounds.reduced (12, 10);
    dockContent.removeFromTop (18);
    modAnimButton->setBounds (dockBounds.getRight() - 96, dockBounds.getY() + 3, 84, 16);
    const int gap = 8;
    const int cardWidth = (dockContent.getWidth() - gap * 5) / 6;
    auto row = dockContent;
    for (int i = 0; i < 6; ++i)
    {
        cardBounds[(size_t) i] = row.removeFromLeft (cardWidth);
        if (i < 5)
            row.removeFromLeft (gap);
    }

    for (int i = 0; i < 5; ++i)
    {
        sourceBadges[(size_t) i]->setBounds (cardBounds[(size_t) (i + 1)].getX() + 8,
                                             cardBounds[(size_t) (i + 1)].getY() + 4, 62, 16);
        polarityButtons[(size_t) i]->setBounds (cardBounds[(size_t) (i + 1)].getX() + 74,
                                                cardBounds[(size_t) (i + 1)].getY() + 5, 32, 16);
    }

    for (int i = 0; i < 2; ++i)
    {
        auto card = cardBounds[(size_t) (i + 1)];
        lfoOnButtons[(size_t) i]->setBounds (card.getRight() - 40, card.getY() + 5, 32, 16);
        lfoWaves[(size_t) i]->setBounds (card.getX() + 8, card.getY() + 22, card.getWidth() - 16, 26);
        const int comboWidth = (card.getWidth() - 20) / 2;
        lfoRateBoxes[(size_t) i]->setBounds (card.getX() + 8, card.getY() + 54, comboWidth, 18);
        lfoShapeBoxes[(size_t) i]->setBounds (card.getX() + 12 + comboWidth, card.getY() + 54,
                                             card.getWidth() - 20 - comboWidth, 18);

        const int knobTop = card.getY() + 78;
        const int knobWidth = (card.getWidth() - 16) / 2;
        lfoDepthKnobs[(size_t) i]->setBounds (card.getX() + 5, knobTop, knobWidth, card.getBottom() - knobTop - 4);
        lfoPhaseKnobs[(size_t) i]->setBounds (card.getX() + 11 + knobWidth, knobTop, knobWidth,
                                             card.getBottom() - knobTop - 4);

        auto seqCard = cardBounds[(size_t) (i + 3)];
        seqOnButtons[(size_t) i]->setBounds (seqCard.getRight() - 40, seqCard.getY() + 5, 32, 16);
        sequenceBars[(size_t) i]->setBounds (seqCard.getX() + 8, seqCard.getY() + 22,
                                            seqCard.getWidth() - 16, 27);
        const int seqKnobTop = seqCard.getY() + 58;
        const int seqKnobWidth = (seqCard.getWidth() - 16) / 2;
        seqDepthKnobs[(size_t) i]->setBounds (seqCard.getX() + 5, seqKnobTop, seqKnobWidth,
                                             seqCard.getBottom() - seqKnobTop - 4);
        seqSwingKnobs[(size_t) i]->setBounds (seqCard.getX() + 11 + seqKnobWidth, seqKnobTop, seqKnobWidth,
                                             seqCard.getBottom() - seqKnobTop - 4);
    }

    auto fluidCard = cardBounds[0];
    fluidOnButton->setBounds (fluidCard.getRight() - 40, fluidCard.getY() + 5, 32, 16);
    fluidDisturbButton->setBounds (fluidCard.getX() + 8, fluidCard.getY() + 58, fluidCard.getWidth() - 16, 23);

    auto envCard = cardBounds[5];
    envOnButton->setBounds (envCard.getRight() - 40, envCard.getY() + 5, 32, 16);
    envMeter->setBounds (envCard.getX() + 8, envCard.getY() + 22, envCard.getWidth() - 16, 22);
    const int envKnobTop = envCard.getY() + 56;
    const int envKnobWidth = (envCard.getWidth() - 18) / 3;
    envAttackKnob->setBounds (envCard.getX() + 6, envKnobTop, envKnobWidth, envCard.getBottom() - envKnobTop - 4);
    envReleaseKnob->setBounds (envCard.getX() + 8 + envKnobWidth, envKnobTop, envKnobWidth,
                               envCard.getBottom() - envKnobTop - 4);
    envAmountKnob->setBounds (envCard.getX() + 10 + envKnobWidth * 2, envKnobTop, envKnobWidth,
                              envCard.getBottom() - envKnobTop - 4);

    statusLabel.setBounds (statusBounds.getX() + 4, statusBounds.getY(), statusBounds.getWidth() * 2 / 3, statusBounds.getHeight());
    infoLabel.setBounds (statusBounds.getX() + statusBounds.getWidth() / 2, statusBounds.getY(),
                         statusBounds.getWidth() / 2 - 4, statusBounds.getHeight());
}

void HydraAudioProcessorEditor::layoutHeader (juce::Rectangle<int> bounds)
{
    auto h = bounds;
    h.removeFromLeft (290);

    auto right = h.removeFromRight (470);
    powerButton.setBounds (right.removeFromRight (58).reduced (0, 11));
    animateButton.setBounds (right.removeFromRight (78).reduced (0, 11));
    right.removeFromRight (8);
    modeBox.setBounds (right.removeFromRight (116).reduced (0, 12));
    modeLabel.setBounds (right.removeFromRight (38));
    right.removeFromRight (8);
    bandButtons[2]->setBounds (right.removeFromRight (32).reduced (0, 14));
    bandButtons[1]->setBounds (right.removeFromRight (32).reduced (0, 14));
    bandButtons[0]->setBounds (right.removeFromRight (32).reduced (0, 14));
    bandsLabel.setBounds (right.removeFromRight (38));

    auto centre = h;
    auto presetArea = centre.withSizeKeepingCentre (juce::jmin (centre.getWidth(), 464), 36);
    presetPrev.setBounds (presetArea.removeFromLeft (26));
    presetArea.removeFromLeft (4);
    presetBox.setBounds (presetArea.removeFromLeft (juce::jmax (140, presetArea.getWidth() - 117)).reduced (0, 1));
    presetArea.removeFromLeft (4);
    presetNext.setBounds (presetArea.removeFromLeft (26));
    presetArea.removeFromLeft (7);
    disturbButton.setBounds (presetArea.removeFromLeft (80));
}

void HydraAudioProcessorEditor::layoutDock (juce::Rectangle<int> bounds)
{
    juce::ignoreUnused (bounds);
}
} // namespace hydra

