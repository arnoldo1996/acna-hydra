#pragma once

#include "../PluginProcessor.h"
#include "LookAndFeel.h"

#include <juce_gui_basics/juce_gui_basics.h>

namespace hydra::ui
{
class BandBank final : public juce::Component,
                       public juce::SettableTooltipClient,
                       public juce::DragAndDropTarget
{
public:
    explicit BandBank (HydraAudioProcessor& processorToUse);

    void refreshFromProcessor();
    void setSelectedBand (int band);
    int getSelectedBand() const noexcept { return selectedBand; }

    std::function<void (int)> onBandSelected;
    std::function<void()> onModulationMenu;
    std::function<void (params::ModSource)> onModulationDrop;
    std::function<void (params::ModDest, params::ModSource, float)> onModulationAmount;
    std::function<float (params::ModDest, params::ModSource)> getRouteAmount;

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void mouseMove (const juce::MouseEvent&) override;

    bool isInterestedInDragSource (const SourceDetails&) override;
    void itemDragEnter (const SourceDetails&) override;
    void itemDragExit (const SourceDetails&) override;
    void itemDropped (const SourceDetails&) override;

private:
    void applyMouse (const juce::MouseEvent&);
    int bandAtX (float x) const;
    int modulationHandleAt (juce::Point<float>) const;
    float bandTop() const;
    float bandBottom() const;

    HydraAudioProcessor& processor;
    int bandCount = 32;
    int selectedBand = 16;
    std::array<float, 32> gains {};
    std::array<float, 32> modulatedGains {};
    bool dragHover = false;
    int draggingModSource = -1;
    float modulationDragStartY = 0.0f;
    float modulationDragStartAmount = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BandBank)
};
} // namespace hydra::ui
