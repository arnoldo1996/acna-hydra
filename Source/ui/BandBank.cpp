#include "BandBank.h"

#include <algorithm>
#include <cmath>

namespace hydra::ui
{
BandBank::BandBank (HydraAudioProcessor& processorToUse)
    : processor (processorToUse)
{
    setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
    setTooltip ("Per-band gain. Drag a modulation source here to route it to band gain. "
                "Right-click to add/remove sources; drag the coloured depth handles at the top to dial amount. "
                "Double-click a band to zero it.");
}

void BandBank::refreshFromProcessor()
{
    bandCount = processor.getBandCount();
    for (int i = 0; i < 32; ++i)
        gains[(size_t) i] = processor.getBandGainDb (i);
    processor.getEffectiveGains (modulatedGains.data(), bandCount);
    selectedBand = juce::jlimit (0, bandCount - 1, selectedBand);
    repaint();
}

void BandBank::setSelectedBand (int band)
{
    selectedBand = juce::jlimit (0, bandCount - 1, band);
    repaint();
}

float BandBank::bandTop() const
{
    return 15.0f;
}

int BandBank::modulationHandleAt (juce::Point<float> point) const
{
    if (! getRouteAmount)
        return -1;

    int visible = 0;
    for (int source = 0; source < params::numModSources; ++source)
    {
        if (std::abs (getRouteAmount (params::ModDest::bandGain, (params::ModSource) source)) < 0.001f)
            continue;
        const juce::Rectangle<float> area (getWidth() - 105.0f + (float) visible * 18.0f, 1.0f, 16.0f, 12.0f);
        if (area.contains (point))
            return source;
        ++visible;
    }
    return -1;
}

float BandBank::bandBottom() const
{
    return (float) getHeight() - 20.0f;
}

int BandBank::bandAtX (float x) const
{
    const float width = (float) getWidth();
    return juce::jlimit (0, bandCount - 1, (int) (x / std::max (1.0f, width) * (float) bandCount));
}

void BandBank::paint (juce::Graphics& g)
{
    const float top = bandTop();
    const float bottom = bandBottom();
    const float centre = (top + bottom) * 0.5f;
    const float width = (float) getWidth();
    const float slot = width / (float) std::max (1, bandCount);

    g.setFont (monoFont (6.2f));
    for (int i = 0; i < bandCount; ++i)
    {
        const float x = slot * ((float) i + 0.5f);
        const float gain = juce::jlimit (-12.0f, 12.0f, gains[(size_t) i]);
        const float y = top + (12.0f - gain) / 24.0f * (bottom - top);
        const bool selected = i == selectedBand;

        g.setColour (selected ? colours::cyan.withAlpha (0.55f) : colours::line.withAlpha (0.75f));
        g.drawVerticalLine ((int) x, top, bottom);
        g.setColour (colours::line.withAlpha (0.4f));
        g.drawHorizontalLine ((int) centre, x - 2.0f, x + 2.0f);

        const float fillTop = std::min (centre, y);
        const float fillBottom = std::max (centre, y);
        g.setColour (selected ? colours::cyan.withAlpha (0.75f)
                              : (gain >= 0.0f ? colours::cyan.withAlpha (0.26f) : colours::blueGrey.withAlpha (0.2f)));
        g.fillRect (x - 1.0f, fillTop, 2.0f, std::max (1.0f, fillBottom - fillTop));

        g.setColour (selected ? colours::cyan : colours::silver);
        g.fillRect (x - 3.6f, y - 3.6f, 7.2f, 7.2f);
        g.setColour (colours::panelDeep);
        g.drawRect (x - 3.6f, y - 3.6f, 7.2f, 7.2f, 0.6f);

        const bool showNumber = bandCount <= 8 || i == 0 || i == 7 || i == 15 || i == 23 || i == 31;
        if (showNumber)
        {
            g.setColour (selected ? colours::cyan : colours::muted.withAlpha (0.72f));
            g.drawText (juce::String (i + 1), (int) x - 8, (int) bottom + 1, 16, 12,
                        juce::Justification::centred, false);
        }
    }

    // Current modulated gain: the moving dots show how far modulation is pushing each band.
    for (int i = 0; i < bandCount; ++i)
    {
        const float base = gains[(size_t) i];
        const float modulated = juce::jlimit (-12.0f, 12.0f, modulatedGains[(size_t) i]);
        if (std::abs (modulated - base) < 0.02f)
            continue;

        const float x = slot * ((float) i + 0.5f);
        const float y = top + (12.0f - modulated) / 24.0f * (bottom - top);
        g.setColour (colours::cyan.withAlpha (0.22f));
        g.fillEllipse (x - 4.4f, y - 4.4f, 8.8f, 8.8f);
        g.setColour (colours::cyan.withAlpha (0.92f));
        g.fillEllipse (x - 2.0f, y - 2.0f, 4.0f, 4.0f);
    }

    if (getRouteAmount)
    {
        int visible = 0;
        for (int source = 0; source < params::numModSources; ++source)
        {
            const float amount = getRouteAmount (params::ModDest::bandGain, (params::ModSource) source);
            if (std::abs (amount) < 0.001f)
                continue;
            const auto colour = modulationSourceColour (source);
            const float x = width - 103.0f + (float) visible * 18.0f;
            const float y = 2.0f;
            g.setColour (colour.withAlpha (draggingModSource == source ? 1.0f : 0.55f + 0.4f * std::abs (amount)));
            g.fillEllipse (x, y, 4.2f, 4.2f);
            g.setColour (colour.withAlpha (0.3f + 0.5f * std::abs (amount)));
            g.fillRect (x + 6.0f, y + 1.2f, 8.0f * std::abs (amount), 1.7f);
            ++visible;
        }
        if (visible > 0)
        {
            g.setColour (colours::muted.withAlpha (0.65f));
            g.setFont (monoFont (5.8f));
            g.drawText ("MOD", (int) width - 132, 0, 26, 9, juce::Justification::centredRight, false);
        }
    }

    if (dragHover)
    {
        g.setColour (colours::cyan.withAlpha (0.85f));
        g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (1.0f), 3.0f, 1.5f);
        g.setColour (colours::cyan.withAlpha (0.06f));
        g.fillRoundedRectangle (getLocalBounds().toFloat().reduced (2.0f), 2.0f);
    }
}

void BandBank::applyMouse (const juce::MouseEvent& event)
{
    const int band = bandAtX (event.position.x);
    if (band != selectedBand)
    {
        selectedBand = band;
        if (onBandSelected)
            onBandSelected (selectedBand);
    }

    const float rel = juce::jlimit (0.0f, 1.0f, (event.position.y - bandTop()) / std::max (1.0f, bandBottom() - bandTop()));
    const float db = (0.5f - rel) * 24.0f;
    processor.setBandGainDb (band, db);
    gains[(size_t) band] = juce::jlimit (-12.0f, 12.0f, db);
    repaint();
}

void BandBank::mouseDown (const juce::MouseEvent& event)
{
    if (event.mods.isPopupMenu())
    {
        if (onModulationMenu)
            onModulationMenu();
        return;
    }

    const int source = modulationHandleAt (event.position);
    if (source >= 0 && getRouteAmount)
    {
        draggingModSource = source;
        modulationDragStartY = event.position.y;
        modulationDragStartAmount = getRouteAmount (params::ModDest::bandGain, (params::ModSource) source);
        repaint();
        return;
    }

    if (event.position.y < bandTop())
        return;

    applyMouse (event);
}

void BandBank::mouseDrag (const juce::MouseEvent& event)
{
    if (draggingModSource >= 0 && onModulationAmount)
    {
        const float scale = event.mods.isShiftDown() ? 0.15f : 1.0f;
        const float delta = (modulationDragStartY - event.position.y) / 90.0f * scale;
        const float next = juce::jlimit (-1.0f, 1.0f, modulationDragStartAmount + delta);
        onModulationAmount (params::ModDest::bandGain, (params::ModSource) draggingModSource, next);
        repaint();
        return;
    }

    applyMouse (event);
}

void BandBank::mouseUp (const juce::MouseEvent&)
{
    draggingModSource = -1;
}

void BandBank::mouseDoubleClick (const juce::MouseEvent& event)
{
    const int band = bandAtX (event.position.x);
    processor.setBandGainDb (band, 0.0f);
    gains[(size_t) band] = 0.0f;
    repaint();
}

void BandBank::mouseWheelMove (const juce::MouseEvent& event, const juce::MouseWheelDetails& wheel)
{
    const int band = bandAtX (event.position.x);
    const float next = juce::jlimit (-12.0f, 12.0f, gains[(size_t) band] + (wheel.deltaY > 0.0f ? 0.2f : -0.2f));
    processor.setBandGainDb (band, next);
    gains[(size_t) band] = next;
    selectedBand = band;
    if (onBandSelected)
        onBandSelected (selectedBand);
    repaint();
}

void BandBank::mouseMove (const juce::MouseEvent& event)
{
    setMouseCursor (modulationHandleAt (event.position) >= 0 ? juce::MouseCursor::UpDownResizeCursor
                                                             : juce::MouseCursor::UpDownResizeCursor);
}

bool BandBank::isInterestedInDragSource (const SourceDetails& details)
{
    if (! details.description.isInt())
        return false;
    const int source = (int) details.description;
    return source >= 0 && source < params::numModSources;
}

void BandBank::itemDragEnter (const SourceDetails&)
{
    dragHover = true;
    repaint();
}

void BandBank::itemDragExit (const SourceDetails&)
{
    dragHover = false;
    repaint();
}

void BandBank::itemDropped (const SourceDetails& details)
{
    dragHover = false;
    if (onModulationDrop)
        onModulationDrop ((params::ModSource) (int) details.description);
    repaint();
}
} // namespace hydra::ui
