#pragma once

#include "../PluginProcessor.h"
#include "LookAndFeel.h"

#include <juce_gui_basics/juce_gui_basics.h>

namespace hydra::ui
{
class FluidDisplay final : public juce::Component
{
public:
    explicit FluidDisplay (HydraAudioProcessor& processorToUse);

    void refreshFromProcessor();
    void refreshModulationOnly();
    void setSelectedBand (int band);
    int getSelectedBand() const noexcept { return selectedBand; }
    void setLayer (int newLayer);

    std::function<void (int)> onBandSelected;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;

private:
    struct Handle
    {
        int band = 0;
        juce::Point<float> position;
    };

    struct Geometry
    {
        float left = 118.0f;
        float right = 100.0f;
        float top = 30.0f;
        float bottom = 300.0f;
        float baseY = 160.0f;
        float horizon = 42.0f;
        float waterBottom = 280.0f;
        float plotWidth = 100.0f;
        float centre = 400.0f;
        float dbScale = 4.0f;
    };

    Geometry geometry() const;
    float freqToX (float frequency, const Geometry&) const;
    float evaluateBandResponse (float frequency) const;
    float masterResponseDb (float frequency) const;
    float evaluateResponse (float frequency) const;
    float responseY (float frequency, const Geometry&) const;
    void updateHandles();
    int handleAt (juce::Point<float>) const;
    void selectBand (int band);
    void injectAt (juce::Point<float>, float strength);
    void paintLayerButtons (juce::Graphics&);
    void paintWater (juce::Graphics&, const Geometry&);
    void paintCurve (juce::Graphics&, const Geometry&);
    void paintBands (juce::Graphics&, const Geometry&);
    void paintFlow (juce::Graphics&, const Geometry&);

    HydraAudioProcessor& processor;
    FluidSnapshot snapshot;
    bool hasSnapshot = false;
    int bandCount = 32;
    int selectedBand = 16;
    int layer = 0;
    int filterMode = 3;
    float filterFrequency = 4000.0f;
    float filterResonance = 0.3f;
    std::array<float, 32> gains {};
    std::array<Handle, 8> handles {};

    bool draggingHandle = false;
    int dragHandle = -1;
    float dragStartY = 0.0f;
    float dragStartGain = 0.0f;
    bool draggingSurface = false;
    double lastInjectionMs = 0.0;
    juce::Point<float> lastTouch { -100.0f, -100.0f };

    std::array<juce::Rectangle<int>, 4> layerButtons {};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FluidDisplay)
};
} // namespace hydra::ui
