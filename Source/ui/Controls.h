#pragma once

#include "../PluginProcessor.h"
#include "LookAndFeel.h"

#include <juce_gui_basics/juce_gui_basics.h>

namespace hydra::ui
{
class ModulationOverlay final : public juce::Component
{
public:
    ModulationOverlay()
    {
        setInterceptsMouseClicks (false, false);
    }

    std::function<void (juce::Graphics&)> onPaint;

    void paint (juce::Graphics& g) override
    {
        if (onPaint)
            onPaint (g);
    }
};

class ParameterKnob final : public juce::Component,
                            public juce::SettableTooltipClient,
                            public juce::DragAndDropTarget
{
public:
    ParameterKnob (juce::AudioProcessorValueTreeState& state, const juce::String& parameterID,
                   const juce::String& displayName, bool compact = false,
                   params::ModDest modDestination = params::ModDest::count,
                   const juce::String& tooltip = {});

    juce::Slider& getSlider() noexcept { return slider; }

    std::function<void (params::ModDest)> onModulationMenu;
    std::function<void (params::ModDest, params::ModSource)> onModulationDrop;
    std::function<void (params::ModDest, params::ModSource, float)> onModulationAmount;
    std::function<float (params::ModDest, params::ModSource)> getRouteAmount;
    std::function<params::ModulationVisual (params::ModDest)> getModulationVisual;

    void resized() override;
    void paint (juce::Graphics&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void updateRoutingLayout();
    void refreshModulationVisuals();

    bool isInterestedInDragSource (const SourceDetails&) override;
    void itemDragEnter (const SourceDetails&) override;
    void itemDragExit (const SourceDetails&) override;
    void itemDropped (const SourceDetails&) override;

private:
    void updateValueText();
    void drawRoutingBadges (juce::Graphics&) const;
    void paintModulationOverlay (juce::Graphics&);
    int modulationHandleAt (juce::Point<float>) const;
    bool hasAssignments() const;
    void mouseDown (const juce::MouseEvent&) override;

    juce::Slider slider;
    juce::Label nameLabel;
    juce::Label valueLabel;
    ModulationOverlay overlay;
    juce::RangedAudioParameter* parameter = nullptr;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    bool compactMode = false;
    bool dragHover = false;
    params::ModDest destination = params::ModDest::count;
    int draggingModSource = -1;
    float modulationDragStartY = 0.0f;
    float modulationDragStartAmount = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ParameterKnob)
};

class ParameterSlider final : public juce::Component,
                              public juce::SettableTooltipClient,
                              public juce::DragAndDropTarget
{
public:
    ParameterSlider (juce::AudioProcessorValueTreeState& state, const juce::String& parameterID,
                     const juce::String& displayName,
                     params::ModDest modDestination = params::ModDest::count,
                     const juce::String& tooltip = {});

    std::function<void (params::ModDest)> onModulationMenu;
    std::function<void (params::ModDest, params::ModSource)> onModulationDrop;
    std::function<void (params::ModDest, params::ModSource, float)> onModulationAmount;
    std::function<float (params::ModDest, params::ModSource)> getRouteAmount;
    std::function<params::ModulationVisual (params::ModDest)> getModulationVisual;

    void resized() override;
    void paint (juce::Graphics&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void updateRoutingLayout();
    void refreshModulationVisuals();

    bool isInterestedInDragSource (const SourceDetails&) override;
    void itemDragEnter (const SourceDetails&) override;
    void itemDragExit (const SourceDetails&) override;
    void itemDropped (const SourceDetails&) override;

private:
    void updateValueText();
    void drawRoutingBadges (juce::Graphics&) const;
    void paintModulationOverlay (juce::Graphics&);
    int modulationHandleAt (juce::Point<float>) const;
    bool hasAssignments() const;
    void mouseDown (const juce::MouseEvent&) override;

    juce::Slider slider;
    juce::Label nameLabel;
    juce::Label valueLabel;
    ModulationOverlay overlay;
    juce::RangedAudioParameter* parameter = nullptr;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    bool dragHover = false;
    params::ModDest destination = params::ModDest::count;
    int draggingModSource = -1;
    float modulationDragStartY = 0.0f;
    float modulationDragStartAmount = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ParameterSlider)
};

juce::Colour modulationSourceColour (params::ModSource source);

class ModSourceBadge final : public juce::Component,
                             public juce::SettableTooltipClient
{
public:
    ModSourceBadge (params::ModSource sourceToUse, const juce::String& textToUse);

    params::ModSource getSource() const noexcept { return source; }

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

private:
    params::ModSource source;
    juce::String text;
    bool dragStarted = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ModSourceBadge)
};

class LfoWave final : public juce::Component,
                      public juce::SettableTooltipClient
{
public:
    LfoWave (juce::AudioProcessorValueTreeState& state, int lfoIndex);
    void refresh();
    void paint (juce::Graphics&) override;

private:
    juce::AudioProcessorValueTreeState& apvts;
    int index = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LfoWave)
};

class SequenceBars final : public juce::Component,
                           public juce::SettableTooltipClient
{
public:
    SequenceBars (HydraAudioProcessor& processorToUse, int sequencerIndex);
    void refresh();
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;

private:
    HydraAudioProcessor& processor;
    int index = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SequenceBars)
};

class EnvMeter final : public juce::Component,
                       public juce::SettableTooltipClient
{
public:
    explicit EnvMeter (HydraAudioProcessor& processorToUse);
    void refresh();
    void paint (juce::Graphics&) override;

private:
    HydraAudioProcessor& processor;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (EnvMeter)
};
} // namespace hydra::ui
