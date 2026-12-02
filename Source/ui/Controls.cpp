#include "Controls.h"

#include <cmath>

namespace hydra::ui
{
namespace
{
float clampf (float v, float lo, float hi) noexcept
{
    return std::min (hi, std::max (lo, v));
}

float lfoShapeValue (int shape, float phase) noexcept
{
    const float p = phase - std::floor (phase);
    switch (shape)
    {
        case 1: return 1.0f - 4.0f * std::abs (p - 0.5f);
        case 2: return p * 2.0f - 1.0f;
        case 3: return p < 0.5f ? 1.0f : -1.0f;
        case 0:
        default: return std::sin (p * juce::MathConstants<float>::twoPi);
    }
}
} // namespace

ParameterKnob::ParameterKnob (juce::AudioProcessorValueTreeState& state, const juce::String& parameterID,
                              const juce::String& displayName, bool compact,
                              params::ModDest modDestination, const juce::String& tooltip)
    : compactMode (compact), destination (modDestination)
{
    parameter = dynamic_cast<juce::RangedAudioParameter*> (state.getParameter (parameterID));

    slider.setSliderStyle (juce::Slider::RotaryVerticalDrag);
    slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    slider.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f,
                                juce::MathConstants<float>::pi * 2.75f, true);
    slider.setMouseDragSensitivity (180);
    slider.setName (parameterID);
    slider.setWantsKeyboardFocus (true);
    addAndMakeVisible (slider);

    overlay.onPaint = [this] (juce::Graphics& g) { paintModulationOverlay (g); };
    addAndMakeVisible (overlay);

    nameLabel.setText (displayName.toUpperCase(), juce::dontSendNotification);
    nameLabel.setJustificationType (juce::Justification::centred);
    nameLabel.setInterceptsMouseClicks (false, false);
    nameLabel.setColour (juce::Label::textColourId, colours::muted);
    nameLabel.setFont (uiFont (compact ? 6.6f : 9.0f));
    addAndMakeVisible (nameLabel);

    valueLabel.setJustificationType (juce::Justification::centred);
    valueLabel.setInterceptsMouseClicks (false, false);
    valueLabel.setColour (juce::Label::textColourId, colours::text);
    valueLabel.setFont (monoFont (compact ? 7.4f : 10.5f));
    addAndMakeVisible (valueLabel);

    attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (state, parameterID, slider);

    if (parameter != nullptr)
    {
        const float defaultPlain = parameter->convertFrom0to1 (parameter->getDefaultValue());
        slider.setDoubleClickReturnValue (true, defaultPlain);
        updateValueText();
    }

    slider.onValueChange = [this] { updateValueText(); };

    if (tooltip.isNotEmpty())
    {
        auto fullTooltip = tooltip;
        if (destination != params::ModDest::count)
            fullTooltip << "\n\nRight-click to assign/remove modulation, or drop a source badge here. "
                           "Drag the coloured depth handles to dial the amount.";
        setTooltip (fullTooltip);
        slider.setTooltip (fullTooltip);
    }

    slider.addMouseListener (this, true);
}

void ParameterKnob::updateValueText()
{
    if (parameter != nullptr)
        valueLabel.setText (parameter->getCurrentValueAsText(), juce::dontSendNotification);
}

void ParameterKnob::resized()
{
    auto bounds = getLocalBounds();
    const int nameHeight = compactMode ? 9 : 13;
    const int valueHeight = compactMode ? 10 : 15;
    nameLabel.setBounds (bounds.removeFromTop (nameHeight));
    valueLabel.setBounds (bounds.removeFromBottom (valueHeight));

    if (destination != params::ModDest::count && hasAssignments())
        bounds.removeFromLeft (24);

    const int side = juce::jmin (bounds.getWidth(), bounds.getHeight());
    slider.setBounds (juce::Rectangle<int> (side, side).withCentre (bounds.getCentre()));
    overlay.setBounds (slider.getBounds());
}

void ParameterKnob::updateRoutingLayout()
{
    resized();
    overlay.repaint();
    repaint();
}

void ParameterKnob::refreshModulationVisuals()
{
    overlay.repaint();
}

void ParameterKnob::paintModulationOverlay (juce::Graphics& g)
{
    if (! getModulationVisual || destination == params::ModDest::count)
        return;

    const auto visual = getModulationVisual (destination);
    if (! visual.active || visual.maximum - visual.minimum < 0.0001f)
        return;

    auto bounds = overlay.getLocalBounds().toFloat();
    const float size = juce::jmin (bounds.getWidth(), bounds.getHeight());
    if (size < 8.0f)
        return;

    const auto centre = bounds.getCentre();
    const float radius = size * 0.452f;
    const float startAngle = juce::MathConstants<float>::pi * 1.25f;
    const float sweep = juce::MathConstants<float>::pi * 1.5f;
    const float base = juce::jlimit (0.0f, 1.0f, visual.base);
    const float current = juce::jlimit (0.0f, 1.0f, base + visual.current);
    const float minimum = juce::jlimit (0.0f, 1.0f, base + visual.minimum);
    const float maximum = juce::jlimit (0.0f, 1.0f, base + visual.maximum);

    const bool negativeOnly = visual.maximum <= 0.001f;
    const auto rangeColour = negativeOnly ? colours::warning : colours::cyan;

    const auto pointFor = [&] (float normalized)
    {
        const float angle = startAngle + normalized * sweep;
        return juce::Point<float> (centre.x + std::sin (angle) * radius,
                                   centre.y - std::cos (angle) * radius);
    };

    juce::Path range;
    const int steps = 36;
    for (int i = 0; i <= steps; ++i)
    {
        const float n = minimum + (maximum - minimum) * (float) i / (float) steps;
        const auto p = pointFor (n);
        if (i == 0)
            range.startNewSubPath (p);
        else
            range.lineTo (p);
    }
    g.setColour (rangeColour.withAlpha (0.45f));
    g.strokePath (range, juce::PathStrokeType (2.4f, juce::PathStrokeType::curved,
                                              juce::PathStrokeType::rounded));

    const auto basePoint = pointFor (base);
    auto baseDir = basePoint - centre;
    const float baseLength = baseDir.getDistanceFromOrigin();
    baseDir = baseLength > 0.0001f ? baseDir / baseLength : juce::Point<float> (0.0f, -1.0f);
    g.setColour (colours::text.withAlpha (0.75f));
    g.drawLine (basePoint.x - baseDir.x * 4.0f, basePoint.y - baseDir.y * 4.0f,
                basePoint.x + baseDir.x * 4.0f, basePoint.y + baseDir.y * 4.0f, 1.0f);

    const auto dot = pointFor (current);
    g.setColour (rangeColour.withAlpha (0.2f));
    g.fillEllipse (dot.x - 5.0f, dot.y - 5.0f, 10.0f, 10.0f);
    g.setColour (rangeColour);
    g.fillEllipse (dot.x - 2.4f, dot.y - 2.4f, 4.8f, 4.8f);
}

bool ParameterKnob::hasAssignments() const
{
    if (! getRouteAmount)
        return false;
    for (int s = 0; s < params::numModSources; ++s)
        if (std::abs (getRouteAmount (destination, (params::ModSource) s)) > 0.001f)
            return true;
    return false;
}

void ParameterKnob::paint (juce::Graphics& g)
{
    drawRoutingBadges (g);
    if (dragHover)
    {
        g.setColour (colours::cyan.withAlpha (0.8f));
        g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (1.0f), 4.0f, 1.5f);
        g.setColour (colours::cyan.withAlpha (0.08f));
        g.fillRoundedRectangle (getLocalBounds().toFloat().reduced (2.0f), 3.0f);
    }
}

void ParameterKnob::drawRoutingBadges (juce::Graphics& g) const
{
    if (destination == params::ModDest::count || ! getRouteAmount)
        return;

    int visible = 0;
    for (int s = 0; s < params::numModSources; ++s)
    {
        const float amount = getRouteAmount (destination, (params::ModSource) s);
        if (std::abs (amount) < 0.001f)
            continue;

        const auto colour = modulationSourceColour (s);
        const float x = 4.0f;
        const float y = 18.0f + (float) visible * 9.0f;
        const bool active = draggingModSource == s;
        g.setColour (colour.withAlpha (active ? 1.0f : 0.55f + 0.4f * std::abs (amount)));
        g.fillEllipse (x, y, active ? 7.0f : 6.0f, active ? 7.0f : 6.0f);
        if (amount < 0.0f)
        {
            g.setColour (colours::warning.withAlpha (0.25f + 0.55f * std::abs (amount)));
            g.drawEllipse (x - 1.0f, y - 1.0f, 8.0f, 8.0f, 0.7f);
        }

        g.setColour (colour.withAlpha (0.3f + 0.45f * std::abs (amount)));
        g.fillRect (13.0f, y + 2.0f, 10.0f * std::abs (amount), 2.4f);
        ++visible;
    }

    if (visible > 0)
    {
        g.setColour (colours::muted.withAlpha (0.65f));
        g.setFont (monoFont (6.0f));
        g.drawText ("MOD", 2, 11, 22, 7, juce::Justification::centredLeft, false);
    }
}

int ParameterKnob::modulationHandleAt (juce::Point<float> point) const
{
    if (destination == params::ModDest::count || ! getRouteAmount)
        return -1;

    int visible = 0;
    for (int s = 0; s < params::numModSources; ++s)
    {
        if (std::abs (getRouteAmount (destination, (params::ModSource) s)) < 0.001f)
            continue;
        const juce::Rectangle<float> area (1.0f, 16.0f + (float) visible * 9.0f, 23.0f, 10.0f);
        if (area.contains (point))
            return s;
        ++visible;
    }
    return -1;
}

void ParameterKnob::mouseMove (const juce::MouseEvent& event)
{
    if (event.eventComponent == this)
        setMouseCursor (modulationHandleAt (event.position) >= 0 ? juce::MouseCursor::UpDownResizeCursor
                                                                 : juce::MouseCursor::NormalCursor);
}

void ParameterKnob::mouseDrag (const juce::MouseEvent& event)
{
    if (draggingModSource < 0 || ! onModulationAmount)
        return;

    const float scale = event.mods.isShiftDown() ? 0.15f : 1.0f;
    const float delta = (modulationDragStartY - event.position.y) / 90.0f * scale;
    const float next = juce::jlimit (-1.0f, 1.0f, modulationDragStartAmount + delta);
    onModulationAmount (destination, (params::ModSource) draggingModSource, next);
    repaint();
}

void ParameterKnob::mouseUp (const juce::MouseEvent&)
{
    draggingModSource = -1;
    updateRoutingLayout();
}

bool ParameterKnob::isInterestedInDragSource (const SourceDetails& details)
{
    if (destination == params::ModDest::count || ! details.description.isInt())
        return false;
    const int source = (int) details.description;
    return source >= 0 && source < params::numModSources;
}

void ParameterKnob::itemDragEnter (const SourceDetails&)
{
    dragHover = true;
    repaint();
}

void ParameterKnob::itemDragExit (const SourceDetails&)
{
    dragHover = false;
    repaint();
}

void ParameterKnob::itemDropped (const SourceDetails& details)
{
    dragHover = false;
    if (onModulationDrop && destination != params::ModDest::count)
        onModulationDrop (destination, (params::ModSource) (int) details.description);
    repaint();
}

void ParameterKnob::mouseDown (const juce::MouseEvent& event)
{
    if (event.mods.isPopupMenu() && destination != params::ModDest::count)
    {
        if (onModulationMenu)
            onModulationMenu (destination);
        return;
    }

    if (event.eventComponent == this)
    {
        const int source = modulationHandleAt (event.position);
        if (source >= 0 && getRouteAmount)
        {
            draggingModSource = source;
            modulationDragStartY = event.position.y;
            modulationDragStartAmount = getRouteAmount (destination, (params::ModSource) source);
            repaint();
        }
    }
}

ParameterSlider::ParameterSlider (juce::AudioProcessorValueTreeState& state, const juce::String& parameterID,
                                  const juce::String& displayName,
                                  params::ModDest modDestination, const juce::String& tooltip)
    : destination (modDestination)
{
    parameter = dynamic_cast<juce::RangedAudioParameter*> (state.getParameter (parameterID));

    slider.setSliderStyle (juce::Slider::LinearHorizontal);
    slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    slider.setName (parameterID);
    addAndMakeVisible (slider);

    overlay.onPaint = [this] (juce::Graphics& g) { paintModulationOverlay (g); };
    addAndMakeVisible (overlay);

    nameLabel.setText (displayName.toUpperCase(), juce::dontSendNotification);
    nameLabel.setJustificationType (juce::Justification::centredLeft);
    nameLabel.setInterceptsMouseClicks (false, false);
    nameLabel.setColour (juce::Label::textColourId, colours::muted);
    nameLabel.setFont (uiFont (8.0f));
    addAndMakeVisible (nameLabel);

    valueLabel.setJustificationType (juce::Justification::centredRight);
    valueLabel.setInterceptsMouseClicks (false, false);
    valueLabel.setColour (juce::Label::textColourId, colours::text);
    valueLabel.setFont (monoFont (9.0f));
    addAndMakeVisible (valueLabel);

    attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (state, parameterID, slider);
    if (parameter != nullptr)
    {
        slider.setDoubleClickReturnValue (true, parameter->convertFrom0to1 (parameter->getDefaultValue()));
        updateValueText();
    }
    slider.onValueChange = [this] { updateValueText(); };

    if (tooltip.isNotEmpty())
    {
        auto fullTooltip = tooltip;
        if (destination != params::ModDest::count)
            fullTooltip << "\n\nRight-click to assign/remove modulation, or drop a source badge here. "
                           "Drag the coloured depth handles to dial the amount.";
        setTooltip (fullTooltip);
        slider.setTooltip (fullTooltip);
    }

    slider.addMouseListener (this, true);
}

void ParameterSlider::updateValueText()
{
    if (parameter != nullptr)
        valueLabel.setText (parameter->getCurrentValueAsText(), juce::dontSendNotification);
}

void ParameterSlider::resized()
{
    auto bounds = getLocalBounds();
    if (destination != params::ModDest::count && hasAssignments())
        bounds.removeFromLeft (24);
    nameLabel.setBounds (bounds.removeFromLeft (juce::jmin (100, bounds.getWidth() / 3)));
    valueLabel.setBounds (bounds.removeFromRight (52));
    slider.setBounds (bounds.reduced (2, 2));
    overlay.setBounds (slider.getBounds());
}

void ParameterSlider::updateRoutingLayout()
{
    resized();
    overlay.repaint();
    repaint();
}

void ParameterSlider::refreshModulationVisuals()
{
    overlay.repaint();
}

void ParameterSlider::paintModulationOverlay (juce::Graphics& g)
{
    if (! getModulationVisual || destination == params::ModDest::count)
        return;

    const auto visual = getModulationVisual (destination);
    if (! visual.active || visual.maximum - visual.minimum < 0.0001f)
        return;

    auto bounds = overlay.getLocalBounds().toFloat();
    if (bounds.getWidth() < 8.0f)
        return;

    const auto xFor = [&] (float n)
    {
        return bounds.getX() + 4.0f + juce::jlimit (0.0f, 1.0f, n) * (bounds.getWidth() - 8.0f);
    };
    const float centreY = bounds.getCentreY();
    const float base = juce::jlimit (0.0f, 1.0f, visual.base);
    const float current = juce::jlimit (0.0f, 1.0f, base + visual.current);
    const float minimum = juce::jlimit (0.0f, 1.0f, base + visual.minimum);
    const float maximum = juce::jlimit (0.0f, 1.0f, base + visual.maximum);
    const bool negativeOnly = visual.maximum <= 0.001f;
    const auto rangeColour = negativeOnly ? colours::warning : colours::cyan;

    const float minX = xFor (minimum);
    const float maxX = xFor (maximum);
    g.setColour (rangeColour.withAlpha (0.35f));
    g.fillRoundedRectangle (minX, centreY - 2.5f, juce::jmax (1.0f, maxX - minX), 5.0f, 2.0f);

    const float baseX = xFor (base);
    g.setColour (colours::text.withAlpha (0.8f));
    g.drawLine (baseX, centreY - 5.0f, baseX, centreY + 5.0f, 1.0f);

    const float currentX = xFor (current);
    g.setColour (rangeColour.withAlpha (0.22f));
    g.fillEllipse (currentX - 6.0f, centreY - 6.0f, 12.0f, 12.0f);
    g.setColour (rangeColour);
    g.fillEllipse (currentX - 3.0f, centreY - 3.0f, 6.0f, 6.0f);
}

bool ParameterSlider::hasAssignments() const
{
    if (! getRouteAmount)
        return false;
    for (int s = 0; s < params::numModSources; ++s)
        if (std::abs (getRouteAmount (destination, (params::ModSource) s)) > 0.001f)
            return true;
    return false;
}

void ParameterSlider::paint (juce::Graphics& g)
{
    drawRoutingBadges (g);
    if (dragHover)
    {
        g.setColour (colours::cyan.withAlpha (0.8f));
        g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (1.0f), 4.0f, 1.5f);
    }
}

void ParameterSlider::drawRoutingBadges (juce::Graphics& g) const
{
    if (destination == params::ModDest::count || ! getRouteAmount)
        return;

    int visible = 0;
    for (int s = 0; s < params::numModSources; ++s)
    {
        const float amount = getRouteAmount (destination, (params::ModSource) s);
        if (std::abs (amount) < 0.001f)
            continue;

        const auto colour = modulationSourceColour (s);
        const float x = 4.0f;
        const float y = 2.5f + (float) visible * 4.7f;
        const bool active = draggingModSource == s;
        g.setColour (colour.withAlpha (active ? 1.0f : 0.55f + 0.4f * std::abs (amount)));
        g.fillEllipse (x, y, active ? 5.6f : 5.0f, active ? 5.6f : 5.0f);
        g.setColour (colour.withAlpha (0.25f + 0.45f * std::abs (amount)));
        g.fillRect (11.0f, y + 1.2f, 10.0f * std::abs (amount), 1.8f);
        ++visible;
    }
}

int ParameterSlider::modulationHandleAt (juce::Point<float> point) const
{
    if (destination == params::ModDest::count || ! getRouteAmount)
        return -1;

    int visible = 0;
    for (int s = 0; s < params::numModSources; ++s)
    {
        if (std::abs (getRouteAmount (destination, (params::ModSource) s)) < 0.001f)
            continue;
        const juce::Rectangle<float> area (1.0f, 1.0f + (float) visible * 4.7f, 22.0f, 7.0f);
        if (area.contains (point))
            return s;
        ++visible;
    }
    return -1;
}

void ParameterSlider::mouseMove (const juce::MouseEvent& event)
{
    if (event.eventComponent == this)
        setMouseCursor (modulationHandleAt (event.position) >= 0 ? juce::MouseCursor::UpDownResizeCursor
                                                                 : juce::MouseCursor::NormalCursor);
}

void ParameterSlider::mouseDrag (const juce::MouseEvent& event)
{
    if (draggingModSource < 0 || ! onModulationAmount)
        return;

    const float scale = event.mods.isShiftDown() ? 0.15f : 1.0f;
    const float delta = (modulationDragStartY - event.position.y) / 90.0f * scale;
    const float next = juce::jlimit (-1.0f, 1.0f, modulationDragStartAmount + delta);
    onModulationAmount (destination, (params::ModSource) draggingModSource, next);
    repaint();
}

void ParameterSlider::mouseUp (const juce::MouseEvent&)
{
    draggingModSource = -1;
    updateRoutingLayout();
}

bool ParameterSlider::isInterestedInDragSource (const SourceDetails& details)
{
    if (destination == params::ModDest::count || ! details.description.isInt())
        return false;
    const int source = (int) details.description;
    return source >= 0 && source < params::numModSources;
}

void ParameterSlider::itemDragEnter (const SourceDetails&)
{
    dragHover = true;
    repaint();
}

void ParameterSlider::itemDragExit (const SourceDetails&)
{
    dragHover = false;
    repaint();
}

void ParameterSlider::itemDropped (const SourceDetails& details)
{
    dragHover = false;
    if (onModulationDrop && destination != params::ModDest::count)
        onModulationDrop (destination, (params::ModSource) (int) details.description);
    repaint();
}

void ParameterSlider::mouseDown (const juce::MouseEvent& event)
{
    if (event.mods.isPopupMenu() && destination != params::ModDest::count)
    {
        if (onModulationMenu)
            onModulationMenu (destination);
        return;
    }

    if (event.eventComponent == this)
    {
        const int source = modulationHandleAt (event.position);
        if (source >= 0 && getRouteAmount)
        {
            draggingModSource = source;
            modulationDragStartY = event.position.y;
            modulationDragStartAmount = getRouteAmount (destination, (params::ModSource) source);
            repaint();
        }
    }
}

LfoWave::LfoWave (juce::AudioProcessorValueTreeState& state, int lfoIndex)
    : apvts (state), index (lfoIndex)
{
    setInterceptsMouseClicks (false, false);
    setTooltip ("LFO waveform preview. Use RATE, SHAPE, DEPTH and PHASE; drag the source badge to route it.");
}

void LfoWave::refresh()
{
    repaint();
}

void LfoWave::paint (juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat().reduced (1.0f);
    g.setColour (colours::panelDeep.withAlpha (0.65f));
    g.fillRoundedRectangle (bounds, 2.0f);

    const float onRaw = apvts.getRawParameterValue (params::lfoOn[index])->load();
    const int shape = juce::roundToInt (apvts.getRawParameterValue (params::lfoShape[index])->load());
    const float depth = apvts.getRawParameterValue (params::lfoDepth[index])->load();
    const bool on = onRaw > 0.5f;

    g.setColour (colours::line.withAlpha (0.45f));
    g.drawHorizontalLine ((int) bounds.getCentreY(), bounds.getX(), bounds.getRight());
    for (int i = 1; i < 4; ++i)
        g.drawVerticalLine ((int) (bounds.getX() + bounds.getWidth() * (float) i / 4.0f),
                            bounds.getY(), bounds.getBottom());

    juce::Path path;
    for (int x = 0; x <= (int) bounds.getWidth(); ++x)
    {
        const float p = (float) x / std::max (1.0f, bounds.getWidth()) * 2.0f;
        const float value = lfoShapeValue (shape, p) * depth;
        const float y = bounds.getCentreY() - value * bounds.getHeight() * 0.34f;
        if (x == 0)
            path.startNewSubPath (bounds.getX() + (float) x, y);
        else
            path.lineTo (bounds.getX() + (float) x, y);
    }

    g.setColour (on ? colours::cyan.withAlpha (0.9f) : colours::muted.withAlpha (0.35f));
    g.strokePath (path, juce::PathStrokeType (1.15f, juce::PathStrokeType::curved));
}

SequenceBars::SequenceBars (HydraAudioProcessor& processorToUse, int sequencerIndex)
    : processor (processorToUse), index (sequencerIndex)
{
    setTooltip ("Click a step to toggle it. Drag the SEQ badge onto a control to route the sequencer.");
}

void SequenceBars::refresh()
{
    repaint();
}

void SequenceBars::paint (juce::Graphics& g)
{
    const int step = processor.getSequencerStep (index);
    const bool on = processor.getValueTreeState().getRawParameterValue (params::seqOn[index])->load() > 0.5f;
    auto bounds = getLocalBounds().toFloat();

    g.setColour (colours::panelDeep.withAlpha (0.55f));
    g.fillRoundedRectangle (bounds, 2.0f);

    const float gap = 2.0f;
    const float barWidth = (bounds.getWidth() - gap * 15.0f) / 16.0f;
    for (int i = 0; i < 16; ++i)
    {
        const float value = processor.getSequencerValue (index, i);
        const float h = 2.0f + value * (bounds.getHeight() - 4.0f);
        const float x = bounds.getX() + (float) i * (barWidth + gap);
        const float y = bounds.getBottom() - h - 1.0f;
        const bool current = i == step && on;
        g.setColour (current ? colours::cyan : colours::cyanDim.withAlpha (0.5f));
        g.fillRoundedRectangle (x, y, barWidth, h, 1.0f);
        if (current)
        {
            g.setColour (juce::Colours::white.withAlpha (0.35f));
            g.drawRoundedRectangle (x, y, barWidth, h, 1.0f, 0.7f);
        }
    }
}

void SequenceBars::mouseDown (const juce::MouseEvent& event)
{
    const int step = juce::jlimit (0, 15, (int) ((float) event.position.x / std::max (1.0f, (float) getWidth()) * 16.0f));
    const float current = processor.getSequencerValue (index, step);
    processor.setSequencerValue (index, step, current > 0.1f ? 0.04f : 0.7f);
    repaint();
}

ModSourceBadge::ModSourceBadge (params::ModSource sourceToUse, const juce::String& textToUse)
    : source (sourceToUse), text (textToUse)
{
    setMouseCursor (juce::MouseCursor::DraggingHandCursor);
    setTooltip ("Drag this source onto any macro control, resonance, band amount, master frequency or the band bank. "
                "Right-click a target to add/remove sources; drag the coloured depth handles on the target to dial amount.");
}

void ModSourceBadge::paint (juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (colours::panelDeep.brighter (0.03f));
    g.fillRoundedRectangle (bounds, 3.0f);
    g.setColour (modulationSourceColour ((int) source).withAlpha (0.55f));
    g.drawRoundedRectangle (bounds, 3.0f, 0.8f);

    g.setColour (modulationSourceColour ((int) source));
    g.fillEllipse (5.0f, bounds.getCentreY() - 1.6f, 3.2f, 3.2f);

    g.setColour (colours::mutedDark);
    for (int i = 0; i < 3; ++i)
    {
        const float y = 4.0f + (float) i * 3.4f;
        g.fillRect (11.0f, y, 1.0f, 1.0f);
        g.fillRect (13.5f, y, 1.0f, 1.0f);
    }

    g.setColour (colours::text.withAlpha (0.9f));
    g.setFont (uiFont (7.4f));
    g.drawText (text, 20, 0, getWidth() - 22, getHeight(), juce::Justification::centredLeft, false);
}

void ModSourceBadge::mouseDown (const juce::MouseEvent&)
{
    dragStarted = false;
}

void ModSourceBadge::mouseDrag (const juce::MouseEvent& event)
{
    if (dragStarted || event.getDistanceFromDragStart() < 4)
        return;

    if (auto* container = juce::DragAndDropContainer::findParentDragContainerFor (this))
    {
        dragStarted = true;
        container->startDragging (juce::var ((int) source), this);
    }
}

void ModSourceBadge::mouseUp (const juce::MouseEvent&)
{
    dragStarted = false;
}

EnvMeter::EnvMeter (HydraAudioProcessor& processorToUse)
    : processor (processorToUse)
{
    setInterceptsMouseClicks (false, false);
    setTooltip ("Envelope follower level. Drag the ENV badge onto a control to route it.");
}

void EnvMeter::refresh()
{
    repaint();
}

void EnvMeter::paint (juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat().reduced (1.0f);
    g.setColour (colours::panelDeep);
    g.fillRoundedRectangle (bounds, 2.0f);
    g.setColour (colours::line);
    g.drawRoundedRectangle (bounds, 2.0f, 0.8f);

    const float value = clampf (processor.getEnvelopeValue(), 0.0f, 1.0f);
    const auto fill = bounds.reduced (2.0f).withWidth (juce::jmax (1.0f, (bounds.getWidth() - 4.0f) * value));
    juce::ColourGradient gradient (colours::cyanDim, fill.getX(), fill.getY(),
                                   colours::cyan, fill.getRight(), fill.getY(), false);
    g.setGradientFill (gradient);
    g.fillRoundedRectangle (fill, 1.0f);

    for (int i = 1; i < 8; ++i)
    {
        const float x = bounds.getX() + bounds.getWidth() * (float) i / 8.0f;
        g.setColour (colours::panelDeep.withAlpha (0.5f));
        g.drawVerticalLine ((int) x, bounds.getY() + 1.0f, bounds.getBottom() - 1.0f);
    }
}
} // namespace hydra::ui
