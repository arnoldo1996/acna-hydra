#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "AcnaBrandTheme.h"

namespace hydra::ui
{
namespace colours
{
inline juce::Colour bg         { 0xff04070a };
inline juce::Colour panel      { 0xff080d12 };
inline juce::Colour panelAlt   { 0xff0b1117 };
inline juce::Colour panelDeep  { 0xff05090c };
inline juce::Colour line       { 0xff1f2a33 };
inline juce::Colour lineBright { 0xff34434f };
inline juce::Colour text       { 0xffd7e3e9 };
inline juce::Colour textBright { 0xfff0f7fa };
inline juce::Colour muted      { 0xff7a8992 };
inline juce::Colour mutedDark  { 0xff4d5c65 };
inline juce::Colour cyan       { 0xff7fe7ff };
inline juce::Colour cyanDim    { 0xff48b9d5 };
inline juce::Colour silver     { 0xffc7d3d9 };
inline juce::Colour blueGrey   { 0xff9dbccb };
inline juce::Colour warning    { 0xffd4a6a6 };
} // namespace colours

juce::Font uiFont (float height, int style = juce::Font::plain);
juce::Font monoFont (float height, int style = juce::Font::plain);
juce::Colour modulationSourceColour (int sourceIndex);
void drawPanel (juce::Graphics&, juce::Rectangle<float> bounds, float radius = 4.0f);
void drawMicroLabel (juce::Graphics&, juce::Rectangle<int> bounds, const juce::String& text,
                     juce::Justification = juce::Justification::centredLeft);

class HydraLookAndFeel final : public juce::LookAndFeel_V4
{
public:
    HydraLookAndFeel();

    void drawRotarySlider (juce::Graphics&, int x, int y, int width, int height,
                           float sliderPos, float rotaryStartAngle, float rotaryEndAngle,
                           juce::Slider&) override;

    void drawLinearSlider (juce::Graphics&, int x, int y, int width, int height,
                           float sliderPos, float minSliderPos, float maxSliderPos,
                           juce::Slider::SliderStyle, juce::Slider&) override;

    void drawComboBox (juce::Graphics&, int width, int height, bool isButtonDown,
                       int buttonX, int buttonY, int buttonW, int buttonH,
                       juce::ComboBox&) override;

    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour& backgroundColour,
                               bool shouldDrawButtonAsHighlighted, bool shouldDrawButtonAsDown) override;

    void drawToggleButton (juce::Graphics&, juce::ToggleButton&,
                           bool shouldDrawButtonAsHighlighted, bool shouldDrawButtonAsDown) override;

    juce::Font getLabelFont (juce::Label&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override;
    juce::Font getTextButtonFont (juce::TextButton&, int buttonHeight) override;
    juce::Font getPopupMenuFont() override;
};

inline void refreshBrandPalette()
{
    const auto& p = acna::brandtheme::palette();
    colours::bg = p.background;
    colours::panel = p.surface;
    colours::panelAlt = p.surfaceAlt;
    colours::panelDeep = p.backgroundAlt;
    colours::line = p.border;
    colours::lineBright = p.borderStrong;
    colours::text = p.text;
    colours::textBright = p.text;
    colours::muted = p.textMuted;
    colours::mutedDark = p.textFaint;
}

inline struct BrandThemeInit
{
    BrandThemeInit()
    {
        acna::brandtheme::initProduct (acna::brandtheme::Product::Hydra);
        refreshBrandPalette();
        acna::brandtheme::addListener ([] { refreshBrandPalette(); });
    }
} brandThemeInit;
} // namespace hydra::ui

