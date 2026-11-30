#include "LookAndFeel.h"

#include <cmath>

namespace hydra::ui
{
namespace
{
constexpr float pi = 3.14159265358979323846f;
constexpr float startAngle = -pi * 0.75f;
constexpr float endAngle = pi * 0.75f;

juce::Colour blend (juce::Colour a, juce::Colour b, float t)
{
    return a.interpolatedWith (b, juce::jlimit (0.0f, 1.0f, t));
}
} // namespace

juce::Font uiFont (float height, int style)
{
    return juce::Font (juce::FontOptions ("Bahnschrift", height, style));
}

juce::Font monoFont (float height, int style)
{
    return juce::Font (juce::FontOptions ("Cascadia Mono", height, style));
}

juce::Colour modulationSourceColour (int sourceIndex)
{
    switch (sourceIndex)
    {
        case 0: return colours::cyan;
        case 1: return juce::Colour (0xff80b8ff);
        case 2: return juce::Colour (0xff8fe4b0);
        case 3: return juce::Colour (0xff74d2cf);
        case 4: return colours::silver;
        default: return colours::muted;
    }
}

void drawPanel (juce::Graphics& g, juce::Rectangle<float> bounds, float radius)
{
    juce::ColourGradient gradient (colours::panel.brighter (0.025f), bounds.getX(), bounds.getY(),
                                   colours::panelDeep, bounds.getX(), bounds.getBottom(), false);
    g.setGradientFill (gradient);
    g.fillRoundedRectangle (bounds, radius);

    g.setColour (colours::line.withAlpha (0.95f));
    g.drawRoundedRectangle (bounds.reduced (0.5f), radius, 1.0f);

    g.setColour (juce::Colours::white.withAlpha (0.035f));
    g.drawHorizontalLine ((int) bounds.getY() + 1, bounds.getX() + 2.0f, bounds.getRight() - 2.0f);
}

void drawMicroLabel (juce::Graphics& g, juce::Rectangle<int> bounds, const juce::String& text, juce::Justification justification)
{
    g.setColour (colours::muted);
    g.setFont (uiFont (8.0f));
    g.drawText (text.toUpperCase(), bounds, justification, false);
}

HydraLookAndFeel::HydraLookAndFeel()
{
    setColour (juce::ResizableWindow::backgroundColourId, colours::bg);
    setColour (juce::Label::textColourId, colours::text);
    setColour (juce::Label::textWhenEditingColourId, colours::text);
    setColour (juce::TextButton::buttonColourId, colours::panelAlt);
    setColour (juce::TextButton::buttonOnColourId, colours::cyan.withAlpha (0.16f));
    setColour (juce::TextButton::textColourOffId, colours::muted);
    setColour (juce::TextButton::textColourOnId, colours::cyan);
    setColour (juce::ComboBox::backgroundColourId, colours::panelAlt);
    setColour (juce::ComboBox::textColourId, colours::text);
    setColour (juce::ComboBox::outlineColourId, colours::line);
    setColour (juce::ComboBox::arrowColourId, colours::muted);
    setColour (juce::ComboBox::focusedOutlineColourId, colours::cyan.withAlpha (0.55f));
    setColour (juce::PopupMenu::backgroundColourId, colours::panel);
    setColour (juce::PopupMenu::textColourId, colours::text);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, colours::cyan.withAlpha (0.16f));
    setColour (juce::PopupMenu::highlightedTextColourId, colours::cyan);
    setColour (juce::Slider::thumbColourId, colours::cyan);
    setColour (juce::Slider::trackColourId, colours::cyan.withAlpha (0.4f));
    setColour (juce::Slider::backgroundColourId, colours::line);
    setColour (juce::Slider::textBoxTextColourId, colours::text);
    setColour (juce::Slider::textBoxBackgroundColourId, colours::panelAlt);
    setColour (juce::Slider::textBoxOutlineColourId, colours::line);
    setColour (juce::TooltipWindow::backgroundColourId, colours::panel);
    setColour (juce::TooltipWindow::textColourId, colours::text);
    setColour (juce::TooltipWindow::outlineColourId, colours::line);
}

void HydraLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height,
                                         float sliderPos, float rotaryStartAngle, float rotaryEndAngle,
                                         juce::Slider& slider)
{
    auto bounds = juce::Rectangle<int> (x, y, width, height).toFloat().reduced (4.0f);
    const float size = juce::jmin (bounds.getWidth(), bounds.getHeight());
    const auto centre = bounds.getCentre();
    const float radius = size * 0.475f;
    const float angle = rotaryStartAngle + sliderPos * (rotaryEndAngle - rotaryStartAngle);

    const float hash = (float) (std::abs (slider.getName().hashCode()) % 1000) / 1000.0f;
    const bool hover = slider.isMouseOverOrDragging();

    // Outer metal ring.
    juce::ColourGradient ring (colours::silver.darker (0.46f), bounds.getX(), bounds.getY(),
                               colours::panelDeep, bounds.getRight(), bounds.getBottom(), false);
    ring.addColour (0.28, colours::lineBright.brighter (0.25f));
    ring.addColour (0.55, colours::panelDeep.brighter (0.1f));
    ring.addColour (0.82, colours::lineBright);
    g.setGradientFill (ring);
    g.fillEllipse (centre.x - radius, centre.y - radius, radius * 2.0f, radius * 2.0f);

    g.setColour (juce::Colours::white.withAlpha (0.1f));
    g.drawEllipse (centre.x - radius * 0.96f, centre.y - radius * 0.96f, radius * 1.92f, radius * 1.92f, 1.0f);
    g.setColour (juce::Colours::black.withAlpha (0.6f));
    g.drawEllipse (centre.x - radius * 0.9f, centre.y - radius * 0.9f, radius * 1.8f, radius * 1.8f, size * 0.018f);

    // Ticks.
    for (int i = 0; i <= 28; ++i)
    {
        const float a = startAngle + (float) i / 28.0f * (endAngle - startAngle);
        const bool active = (float) i / 28.0f <= sliderPos;
        const float r1 = radius * 0.84f;
        const float r2 = radius * 0.89f;
        g.setColour (active ? colours::cyan.withAlpha (0.65f) : colours::mutedDark.withAlpha (0.42f));
        g.drawLine (centre.x + std::cos (a) * r1, centre.y + std::sin (a) * r1,
                    centre.x + std::cos (a) * r2, centre.y + std::sin (a) * r2,
                    i % 7 == 0 ? 1.4f : 0.65f);
    }

    // Value arc.
    juce::Path arc;
    arc.addCentredArc (centre.x, centre.y, radius * 0.9f, radius * 0.9f, 0.0f,
                       rotaryStartAngle, angle, true);
    g.setColour (hover ? colours::cyan : colours::cyan.withAlpha (0.88f));
    g.strokePath (arc, juce::PathStrokeType (juce::jmax (1.2f, size * 0.012f),
                                            juce::PathStrokeType::curved,
                                            juce::PathStrokeType::rounded));

    // Inner disc.
    const float discR = radius * 0.75f;
    juce::ColourGradient disc (colours::panelAlt.brighter (0.25f), centre.x - discR * 0.35f, centre.y - discR * 0.4f,
                               juce::Colour (0xff020507), centre.x, centre.y, true);
    disc.addColour (0.38, juce::Colour (0xff0c1b22));
    disc.addColour (0.8, juce::Colour (0xff071116));
    g.setGradientFill (disc);
    g.fillEllipse (centre.x - discR, centre.y - discR, discR * 2.0f, discR * 2.0f);

    // Static water filaments inside the disc. Their phase is derived from the value
    // and component name, so the display is stable when UI animation is off.
    {
        juce::Graphics::ScopedSaveState state (g);
        juce::Path clip;
        clip.addEllipse (centre.x - discR * 0.985f, centre.y - discR * 0.985f, discR * 1.97f, discR * 1.97f);
        g.reduceClipRegion (clip);

        for (int i = 0; i < 9; ++i)
        {
            const float phase = (sliderPos * 2.2f + hash * 3.0f + (float) i * 0.77f);
            const float rr = discR * (0.12f + 0.085f * (float) i) + std::sin (phase * 2.0f) * 1.6f;
            g.setColour (colours::cyan.withAlpha (0.09f + 0.025f * (float) (i % 3)));
            g.drawEllipse (centre.x - rr, centre.y - rr, rr * 2.0f, rr * 2.0f, 0.8f);
        }

        for (int i = 0; i < 7; ++i)
        {
            juce::Path current;
            const float off = ((float) i - 3.0f) * discR * 0.12f;
            const float phase = hash * 6.0f + (float) i * 0.8f + sliderPos * 2.0f;
            current.startNewSubPath (centre.x - discR * 0.72f, centre.y + off + std::sin (phase) * 2.0f);
            current.cubicTo (centre.x - discR * 0.2f, centre.y + off - 7.0f,
                             centre.x + discR * 0.2f, centre.y + off + 7.0f,
                             centre.x + discR * 0.72f, centre.y + off);
            g.setColour (colours::blueGrey.withAlpha (0.08f + (float) (i % 3) * 0.025f));
            g.strokePath (current, juce::PathStrokeType (i % 3 == 0 ? 1.0f : 0.55f));
        }
    }

    g.setColour (juce::Colours::white.withAlpha (0.08f));
    g.drawEllipse (centre.x - discR, centre.y - discR, discR * 2.0f, discR * 2.0f, 0.8f);

    // Specular highlight.
    juce::Path highlight;
    highlight.addCentredArc (centre.x, centre.y, discR * 0.97f, discR * 0.97f, 0.0f,
                             pi * 1.08f, pi * 1.68f, true);
    g.setColour (juce::Colours::white.withAlpha (0.2f));
    g.strokePath (highlight, juce::PathStrokeType (0.9f));

    // Pointer and pivot.
    const float ptrA = startAngle + sliderPos * (endAngle - startAngle);
    const float p1 = discR * 0.2f;
    const float p2 = discR * 0.86f;
    g.setColour (colours::textBright);
    g.drawLine (centre.x + std::cos (ptrA) * p1, centre.y + std::sin (ptrA) * p1,
                centre.x + std::cos (ptrA) * p2, centre.y + std::sin (ptrA) * p2,
                juce::jmax (1.2f, size * 0.012f));
    g.setColour (colours::cyan.withAlpha (0.45f));
    g.fillEllipse (centre.x - size * 0.018f, centre.y - size * 0.018f, size * 0.036f, size * 0.036f);
    g.setColour (colours::panelDeep);
    g.fillEllipse (centre.x - size * 0.011f, centre.y - size * 0.011f, size * 0.022f, size * 0.022f);
    g.setColour (colours::textBright.withAlpha (0.65f));
    g.drawEllipse (centre.x - size * 0.011f, centre.y - size * 0.011f, size * 0.022f, size * 0.022f, 0.6f);
}

void HydraLookAndFeel::drawLinearSlider (juce::Graphics& g, int x, int y, int width, int height,
                                         float sliderPos, float minSliderPos, float maxSliderPos,
                                         juce::Slider::SliderStyle style, juce::Slider& slider)
{
    const bool vertical = style == juce::Slider::LinearVertical;
    auto area = juce::Rectangle<int> (x, y, width, height).toFloat();
    const float thickness = vertical ? 3.0f : 3.0f;

    auto track = vertical
        ? juce::Rectangle<float> (area.getCentreX() - thickness * 0.5f, area.getY() + 5.0f,
                                  thickness, area.getHeight() - 10.0f)
        : juce::Rectangle<float> (area.getX() + 4.0f, area.getCentreY() - thickness * 0.5f,
                                  area.getWidth() - 8.0f, thickness);

    g.setColour (colours::line);
    g.fillRoundedRectangle (track, 1.5f);

    auto fill = track;
    if (vertical)
        fill = fill.withTop (sliderPos).withBottom (track.getBottom());
    else
        fill = fill.withRight (sliderPos);
    g.setColour (colours::cyan.withAlpha (slider.isMouseOverOrDragging() ? 0.95f : 0.7f));
    g.fillRoundedRectangle (fill, 1.5f);

    const juce::Point<float> thumb = vertical ? juce::Point<float> (area.getCentreX(), sliderPos)
                                              : juce::Point<float> (sliderPos, area.getCentreY());
    g.setColour (colours::cyan.withAlpha (0.22f));
    g.fillEllipse (thumb.x - 7.0f, thumb.y - 7.0f, 14.0f, 14.0f);
    g.setColour (colours::textBright);
    g.fillRoundedRectangle (thumb.x - 3.5f, thumb.y - 3.5f, 7.0f, 7.0f, 1.0f);
    g.setColour (colours::panelDeep.withAlpha (0.7f));
    g.drawRoundedRectangle (thumb.x - 3.5f, thumb.y - 3.5f, 7.0f, 7.0f, 1.0f, 0.6f);
    juce::ignoreUnused (minSliderPos, maxSliderPos);
}

void HydraLookAndFeel::drawComboBox (juce::Graphics& g, int width, int height, bool, int, int, int, int,
                                     juce::ComboBox& box)
{
    auto bounds = juce::Rectangle<int> (0, 0, width, height).toFloat().reduced (0.5f);
    g.setColour (colours::panelAlt);
    g.fillRoundedRectangle (bounds, 2.5f);
    g.setColour (box.hasKeyboardFocus (true) ? colours::cyan.withAlpha (0.55f) : colours::line);
    g.drawRoundedRectangle (bounds, 2.5f, 1.0f);
    g.setColour (colours::muted);
    g.setFont (uiFont (9.0f));
    g.drawText (box.getText(), bounds.reduced (8.0f, 0.0f), juce::Justification::centredLeft, true);

    juce::Path arrow;
    const float cx = bounds.getRight() - 13.0f;
    const float cy = bounds.getCentreY();
    arrow.startNewSubPath (cx - 3.5f, cy - 2.0f);
    arrow.lineTo (cx, cy + 2.0f);
    arrow.lineTo (cx + 3.5f, cy - 2.0f);
    g.setColour (colours::muted);
    g.strokePath (arrow, juce::PathStrokeType (1.0f));
}

void HydraLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& button,
                                             const juce::Colour&, bool highlighted, bool down)
{
    auto bounds = button.getLocalBounds().toFloat().reduced (0.5f);
    const bool on = button.getToggleState();
    auto top = on ? colours::panelAlt.brighter (0.08f) : colours::panelAlt;
    if (highlighted || down)
        top = top.brighter (0.06f);
    if (down)
        top = top.darker (0.08f);

    juce::ColourGradient gradient (top, bounds.getX(), bounds.getY(),
                                   colours::panelDeep, bounds.getX(), bounds.getBottom(), false);
    g.setGradientFill (gradient);
    g.fillRoundedRectangle (bounds, 3.0f);

    g.setColour (on ? colours::cyan.withAlpha (0.55f) : colours::line);
    g.drawRoundedRectangle (bounds, 3.0f, 1.0f);

    if (on)
    {
        g.setColour (colours::cyan.withAlpha (0.08f));
        g.fillRoundedRectangle (bounds.reduced (1.0f), 2.0f);
    }
}

void HydraLookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& button,
                                         bool highlighted, bool)
{
    auto bounds = button.getLocalBounds().toFloat().reduced (0.5f);
    const bool on = button.getToggleState();
    g.setColour (on ? colours::cyan.withAlpha (0.7f) : colours::line);
    g.drawRoundedRectangle (bounds, 3.0f, 1.0f);
    g.setColour (on ? colours::cyan : colours::muted);
    g.fillEllipse (bounds.getX() + 5.0f, bounds.getCentreY() - 3.0f, 6.0f, 6.0f);
    g.setColour (on ? colours::textBright : colours::muted);
    g.setFont (uiFont (8.0f));
    g.drawText (button.getButtonText(), bounds.withTrimmedLeft (14.0f).reduced (3, 0),
                juce::Justification::centredLeft, false);
    juce::ignoreUnused (highlighted);
}

juce::Font HydraLookAndFeel::getLabelFont (juce::Label&)
{
    return uiFont (11.0f);
}

juce::Font HydraLookAndFeel::getComboBoxFont (juce::ComboBox&)
{
    return uiFont (9.0f);
}

juce::Font HydraLookAndFeel::getTextButtonFont (juce::TextButton&, int buttonHeight)
{
    return uiFont (juce::jmin (10.0f, (float) buttonHeight * 0.4f));
}

juce::Font HydraLookAndFeel::getPopupMenuFont()
{
    return uiFont (11.0f);
}
} // namespace hydra::ui
