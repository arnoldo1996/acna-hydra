#pragma once

#include "PluginProcessor.h"
#include "ui/BandBank.h"
#include "ui/Controls.h"
#include "ui/FluidDisplay.h"
#include "ui/LookAndFeel.h"

#include <juce_gui_basics/juce_gui_basics.h>

namespace hydra
{
class HydraAudioProcessorEditor final : public juce::AudioProcessorEditor,
                                        public juce::DragAndDropContainer,
                                        private juce::Timer,
                                        private juce::AsyncUpdater,
                                        private juce::AudioProcessorValueTreeState::Listener
{
public:
    explicit HydraAudioProcessorEditor (HydraAudioProcessor&);
    ~HydraAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;

private:
    void timerCallback() override;
    void handleAsyncUpdate() override;
    void parameterChanged (const juce::String& parameterID, float newValue) override;

    void registerParameterListeners();
    void removeParameterListeners();
    void refreshStaticUI();
    void syncPresetBox();
    void syncBandButtons();
    void syncModeButtons();
    void updateAnimationState();
    void updateStatusText();
    void setBandChoice (int index);
    void setModeChoice (int index);
    void selectBand (int band);
    void stepPreset (int direction);
    void showModulationMenu (params::ModDest destination);
    void assignModulation (params::ModDest destination, params::ModSource source, float amount);
    void refreshModulationTargets();
    void showTransientStatus (const juce::String& message);
    void updateModeHelp();
    void configureModulationTargets();
    void refreshModulationVisuals();
    void syncPolarityButtons();
    params::ModulationVisual getModulationVisual (params::ModDest destination) const;

    void layoutHeader (juce::Rectangle<int> bounds);
    void layoutDock (juce::Rectangle<int> bounds);
    void paintHeader (juce::Graphics&, juce::Rectangle<int> bounds);
    void paintFilterPanel (juce::Graphics&);
    void paintDock (juce::Graphics&);

    HydraAudioProcessor& processor;
    ui::HydraLookAndFeel lookAndFeel;

    std::unique_ptr<ui::FluidDisplay> fluidDisplay;
    std::unique_ptr<ui::BandBank> bandBank;

    std::array<std::unique_ptr<ui::ParameterKnob>, 10> macroKnobs;
    std::unique_ptr<ui::ParameterSlider> resonanceSlider;
    std::unique_ptr<ui::ParameterSlider> amountSlider;
    std::unique_ptr<ui::ParameterSlider> masterFreqSlider;
    juce::Label modeHelp;

    std::array<std::unique_ptr<juce::TextButton>, 7> modeButtons;
    std::array<std::unique_ptr<juce::TextButton>, 3> bandButtons;

    juce::ComboBox presetBox;
    juce::TextButton presetPrev { "<" };
    juce::TextButton presetNext { ">" };
    juce::TextButton disturbButton { "DISTURB" };
    juce::TextButton powerButton { "POWER" };
    juce::TextButton animateButton { "ANIMATE" };
    juce::ComboBox modeBox;
    juce::Label bandsLabel;
    juce::Label modeLabel;
    juce::Label statusLabel;
    juce::Label infoLabel;

    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> powerAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> animateAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> modAnimAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> modeBoxAttachment;

    std::array<std::unique_ptr<juce::TextButton>, 5> polarityButtons;
    std::unique_ptr<juce::TextButton> modAnimButton;
    std::array<std::unique_ptr<ui::ModSourceBadge>, 5> sourceBadges;
    std::unique_ptr<juce::TooltipWindow> tooltipWindow;

    std::array<std::unique_ptr<ui::LfoWave>, 2> lfoWaves;
    std::array<std::unique_ptr<juce::TextButton>, 2> lfoOnButtons;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>, 2> lfoOnAttachments;
    std::array<std::unique_ptr<juce::ComboBox>, 2> lfoRateBoxes;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment>, 2> lfoRateAttachments;
    std::array<std::unique_ptr<juce::ComboBox>, 2> lfoShapeBoxes;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment>, 2> lfoShapeAttachments;
    std::array<std::unique_ptr<ui::ParameterKnob>, 2> lfoDepthKnobs;
    std::array<std::unique_ptr<ui::ParameterKnob>, 2> lfoPhaseKnobs;

    std::array<std::unique_ptr<ui::SequenceBars>, 2> sequenceBars;
    std::array<std::unique_ptr<juce::TextButton>, 2> seqOnButtons;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>, 2> seqOnAttachments;
    std::array<std::unique_ptr<ui::ParameterKnob>, 2> seqDepthKnobs;
    std::array<std::unique_ptr<ui::ParameterKnob>, 2> seqSwingKnobs;

    std::unique_ptr<ui::EnvMeter> envMeter;
    std::unique_ptr<juce::TextButton> envOnButton;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> envOnAttachment;
    std::unique_ptr<ui::ParameterKnob> envAttackKnob;
    std::unique_ptr<ui::ParameterKnob> envReleaseKnob;
    std::unique_ptr<ui::ParameterKnob> envAmountKnob;

    std::unique_ptr<juce::TextButton> fluidOnButton;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> fluidOnAttachment;
    std::unique_ptr<juce::TextButton> fluidDisturbButton;

    juce::Rectangle<int> headerBounds;
    juce::Rectangle<int> visualBounds;
    juce::Rectangle<int> knobBounds;
    juce::Rectangle<int> filterBounds;
    juce::Rectangle<int> dockBounds;
    juce::Rectangle<int> statusBounds;
    std::array<juce::Rectangle<int>, 6> cardBounds {};

    juce::StringArray listenerIDs;
    bool updatingPresetBox = false;
    int selectedBand = 16;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (HydraAudioProcessorEditor)
};
} // namespace hydra
