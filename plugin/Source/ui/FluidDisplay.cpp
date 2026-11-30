#include "FluidDisplay.h"

#include <algorithm>
#include <cmath>

namespace hydra::ui
{
namespace
{
constexpr float pi = 3.14159265358979323846f;

float clampf (float v, float lo, float hi) noexcept
{
    return std::min (hi, std::max (lo, v));
}

float bandCentre (int index, int count) noexcept
{
    if (count <= 1)
        return 20.0f;
    return 20.0f * std::pow (1000.0f, (float) index / (float) (count - 1));
}
} // namespace

FluidDisplay::FluidDisplay (HydraAudioProcessor& processorToUse)
    : processor (processorToUse)
{
    setOpaque (false);
    setWantsKeyboardFocus (false);
    setMouseCursor (juce::MouseCursor::CrosshairCursor);
}

void FluidDisplay::refreshFromProcessor()
{
    if (processor.getFluidSnapshot (snapshot))
        hasSnapshot = true;
    bandCount = processor.getBandCount();
    filterMode = processor.getFilterMode();
    filterFrequency = processor.getEffectiveFilterFrequency();
    filterResonance = processor.getEffectiveFilterResonance();
    processor.getEffectiveGains (gains.data(), bandCount);
    updateHandles();
}

void FluidDisplay::refreshModulationOnly()
{
    bandCount = processor.getBandCount();
    filterFrequency = processor.getEffectiveFilterFrequency();
    filterResonance = processor.getEffectiveFilterResonance();
    processor.getEffectiveGains (gains.data(), bandCount);
    updateHandles();
    repaint();
}

void FluidDisplay::setSelectedBand (int band)
{
    selectedBand = juce::jlimit (0, bandCount - 1, band);
    repaint();
}

void FluidDisplay::setLayer (int newLayer)
{
    layer = juce::jlimit (0, 3, newLayer);
    repaint();
}

FluidDisplay::Geometry FluidDisplay::geometry() const
{
    Geometry g;
    const float w = (float) getWidth();
    const float h = (float) getHeight();
    g.left = std::max (116.0f, w * 0.083f);
    g.right = w - 24.0f;
    g.top = 30.0f;
    g.bottom = h - 36.0f;
    g.horizon = g.top + 16.0f;
    g.waterBottom = g.bottom - 6.0f;
    g.baseY = g.top + (g.bottom - g.top) * 0.43f;
    g.plotWidth = g.right - g.left;
    g.centre = (g.left + g.right) * 0.5f;
    g.dbScale = (g.bottom - g.top) * 0.019f;
    return g;
}

float FluidDisplay::freqToX (float frequency, const Geometry& g) const
{
    const float t = std::log10 (frequency / 20.0f) / 3.0f;
    return g.left + juce::jlimit (0.0f, 1.0f, t) * g.plotWidth;
}

float FluidDisplay::evaluateBandResponse (float frequency) const
{
    if (bandCount <= 0)
        return 0.0f;

    const float logf = std::log10 (frequency);
    const float spacing = 3.0f / (float) std::max (1, bandCount - 1);
    const float sigma = std::max (0.045f, spacing * 0.53f);
    float sum = 0.0f;
    for (int i = 0; i < bandCount; ++i)
    {
        const float logc = std::log10 (bandCentre (i, bandCount));
        const float d = (logf - logc) / sigma;
        sum += gains[(size_t) i] * std::exp (-0.5f * d * d);
    }
    return clampf (sum, -16.0f, 16.0f);
}

float FluidDisplay::masterResponseDb (float frequency) const
{
    const float cutoff = std::max (20.0f, filterFrequency);
    const float w = frequency / cutoff;
    const float q = 0.7f + clampf (filterResonance, 0.0f, 1.0f) * 4.0f;

    switch (filterMode)
    {
        case 0: // low-pass, 2nd order
            return -10.0f * std::log10 (1.0f + std::pow (w, 4.0f));
        case 1: // high-pass, 2nd order
            return -10.0f * std::log10 (1.0f + std::pow (1.0f / std::max (0.0001f, w), 4.0f));
        case 2: // band-pass
        {
            const float denom = std::sqrt (std::pow (1.0f - w * w, 2.0f)
                                           + std::pow (w / std::max (0.1f, q), 2.0f));
            return juce::Decibels::gainToDecibels (juce::jmax (0.0001f, w * w / std::max (0.0001f, denom)), -36.0f);
        }
        case 4: // notch
        {
            const float num = std::abs (1.0f - w * w);
            const float denom = std::sqrt (std::pow (1.0f - w * w, 2.0f)
                                           + std::pow (w / std::max (0.1f, q), 2.0f));
            return juce::Decibels::gainToDecibels (juce::jmax (0.0001f, num / std::max (0.0001f, denom)), -36.0f);
        }
        case 6: // bell +6 dB
        {
            const float octaves = std::log2 (frequency / cutoff);
            return 6.0f * std::exp (-0.5f * std::pow (octaves / 0.55f, 2.0f));
        }
        case 5: // comb approximation
        {
            const float phase = juce::MathConstants<float>::twoPi * frequency / cutoff;
            return juce::Decibels::gainToDecibels (juce::jmax (0.02f, 1.0f + 0.38f * std::cos (phase)), -36.0f);
        }
        case 3:
        default:
            return 0.0f;
    }
}

float FluidDisplay::evaluateResponse (float frequency) const
{
    return clampf (evaluateBandResponse (frequency) + masterResponseDb (frequency), -24.0f, 24.0f);
}

float FluidDisplay::responseY (float frequency, const Geometry& g) const
{
    return clampf (g.baseY - evaluateResponse (frequency) * g.dbScale, g.top + 8.0f, g.bottom - 18.0f);
}

void FluidDisplay::updateHandles()
{
    const auto g = geometry();
    for (int i = 0; i < 8; ++i)
    {
        const int band = juce::jlimit (0, bandCount - 1, juce::roundToInt ((float) i / 7.0f * (float) (bandCount - 1)));
        const float frequency = bandCentre (band, bandCount);
        handles[(size_t) i] = { band, { freqToX (frequency, g), responseY (frequency, g) } };
    }
}

int FluidDisplay::handleAt (juce::Point<float> point) const
{
    int best = -1;
    float bestDistance = 18.0f;
    for (int i = 0; i < (int) handles.size(); ++i)
    {
        const float d = handles[(size_t) i].position.getDistanceFrom (point);
        if (d < bestDistance)
        {
            bestDistance = d;
            best = i;
        }
    }
    return best;
}

void FluidDisplay::selectBand (int band)
{
    selectedBand = juce::jlimit (0, bandCount - 1, band);
    if (onBandSelected)
        onBandSelected (selectedBand);
    repaint();
}

void FluidDisplay::injectAt (juce::Point<float> point, float strength)
{
    const auto g = geometry();
    const float nx = clampf ((point.x - g.left) / std::max (1.0f, g.plotWidth), 0.02f, 0.98f);
    const float v = clampf ((point.y - g.horizon) / std::max (1.0f, g.waterBottom - g.horizon), 0.0f, 1.0f);
    const float ny = clampf (std::pow (v, 1.0f / 1.48f), 0.02f, 0.98f);
    processor.injectDisturbance (nx, ny, strength);
    lastTouch = point;
    lastInjectionMs = juce::Time::getMillisecondCounterHiRes();
    selectBand (juce::roundToInt (nx * (float) (bandCount - 1)));
    repaint();
}

void FluidDisplay::resized()
{
    layerButtons[0] = { 18, 18, 84, 32 };
    layerButtons[1] = { 18, 55, 84, 32 };
    layerButtons[2] = { 18, 92, 84, 32 };
    layerButtons[3] = { 18, 129, 84, 32 };
    updateHandles();
}

void FluidDisplay::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    const auto geo = geometry();

    juce::ColourGradient background (juce::Colour (0xff0b1b23), bounds.getCentreX(), bounds.getY() * 0.25f,
                                     juce::Colour (0xff050b0e), bounds.getCentreX(), bounds.getBottom(), true);
    background.addColour (0.55, juce::Colour (0xff071116));
    g.setGradientFill (background);
    g.fillRoundedRectangle (bounds, 4.0f);

    // Frequency grid.
    const float frequencies[] = { 20.0f, 50.0f, 100.0f, 250.0f, 500.0f, 1000.0f, 2000.0f, 5000.0f, 10000.0f, 20000.0f };
    g.setColour (colours::cyan.withAlpha (0.13f));
    for (float frequency : frequencies)
    {
        const float x = freqToX (frequency, geo);
        g.drawVerticalLine ((int) x, geo.top + 8.0f, geo.bottom - 4.0f);
    }
    g.setColour (colours::cyan.withAlpha (0.09f));
    g.drawHorizontalLine ((int) geo.baseY, geo.left, geo.right);

    if (layer != 1)
        paintWater (g, geo);
    if (layer == 2)
        paintBands (g, geo);
    if (layer == 3)
        paintFlow (g, geo);

    paintCurve (g, geo);

    // Frequency labels.
    g.setFont (monoFont (8.0f));
    g.setColour (colours::muted.withAlpha (0.92f));
    for (float frequency : frequencies)
    {
        const juce::String label = frequency >= 1000.0f ? juce::String (frequency / 1000.0f, frequency >= 10000.0f ? 0 : 1) + "k"
                                                        : juce::String ((int) frequency);
        g.drawText (label, (int) freqToX (frequency, geo) - 22, (int) geo.bottom + 8, 44, 14,
                    juce::Justification::centred, false);
    }

    // Layer selector.
    paintLayerButtons (g);

    // Status.
    g.setFont (monoFont (7.5f));
    g.setColour (colours::muted.withAlpha (0.75f));
    g.drawText (processor.isAnimated() ? "LIVE SURFACE" : "STATIC SURFACE",
                getWidth() - 118, 18, 102, 16, juce::Justification::centredRight, false);

    if (lastTouch.x > 0.0f && juce::Time::getMillisecondCounterHiRes() - lastInjectionMs < 2200.0)
    {
        const float fade = 1.0f - (float) (juce::Time::getMillisecondCounterHiRes() - lastInjectionMs) / 2200.0f;
        g.setColour (colours::cyan.withAlpha (fade * 0.5f));
        g.drawEllipse (juce::Rectangle<float> (lastTouch.x - 8.0f, lastTouch.y - 8.0f, 16.0f, 16.0f), 1.0f);
    }

    g.setColour (colours::line.withAlpha (0.8f));
    g.drawRoundedRectangle (bounds.reduced (0.5f), 4.0f, 1.0f);
}

void FluidDisplay::paintLayerButtons (juce::Graphics& g)
{
    static const char* labels[] = { "SURFACE", "SPECTRUM", "BANDS", "FLOW" };
    for (int i = 0; i < 4; ++i)
    {
        const auto r = layerButtons[(size_t) i].toFloat();
        const bool active = layer == i;
        g.setColour (active ? colours::panelAlt.brighter (0.13f) : colours::panelDeep.withAlpha (0.8f));
        g.fillRoundedRectangle (r, 3.0f);
        g.setColour (active ? colours::cyan.withAlpha (0.65f) : colours::line.withAlpha (0.8f));
        g.drawRoundedRectangle (r, 3.0f, 1.0f);
        g.setColour (active ? colours::textBright : colours::muted);
        g.setFont (uiFont (8.4f));
        g.drawText (labels[i], (int) r.getX() + 10, (int) r.getY(), (int) r.getWidth() - 12, (int) r.getHeight(),
                    juce::Justification::centredLeft, false);
    }
}

void FluidDisplay::paintWater (juce::Graphics& g, const Geometry& geo)
{
    const float layerAlpha = layer == 0 ? 1.0f : (layer == 2 ? 0.78f : 0.55f);
    const auto body = juce::Rectangle<float> (geo.left - 4.0f, geo.horizon - 4.0f,
                                              geo.plotWidth + 8.0f, geo.waterBottom - geo.horizon + 8.0f);

    juce::ColourGradient water (juce::Colour (0xff0e2b36).withAlpha (0.35f), geo.centre, geo.horizon,
                                juce::Colour (0xff06151b).withAlpha (0.38f), geo.centre, geo.waterBottom, false);
    g.setGradientFill (water);
    g.fillRect (body);

    float maxAbs = 0.0f;
    if (hasSnapshot)
        for (float sample : snapshot.height)
            maxAbs = std::max (maxAbs, std::abs (sample));
    maxAbs = std::max (0.035f, maxAbs);
    const float amplitude = 42.0f;

    g.saveState();
    g.reduceClipRegion (body.toNearestInt());

    const int cols = FluidEngine::cols;
    const int rows = FluidEngine::rows;
    for (int r = 0; r < rows; r += 1)
    {
        const float v = (float) r / (float) (rows - 1);
        const float scale = 0.68f + v * 0.52f;
        const float py = geo.horizon + std::pow (v, 1.48f) * (geo.waterBottom - geo.horizon);

        juce::Path path;
        for (int x = 0; x < cols; ++x)
        {
            const float nx = (float) x / (float) (cols - 1);
            const float sx = geo.centre + (nx - 0.5f) * geo.plotWidth * scale;
            const float height = hasSnapshot ? snapshot.height[(size_t) (r * cols + x)] : 0.0f;
            const float wn = height / maxAbs;
            const float disp = wn >= 0.0f ? std::pow (std::abs (wn), 0.66f) : -std::pow (std::abs (wn), 0.66f);
            const float swell = (std::sin ((float) x * 0.085f + (float) r * 0.024f + (hasSnapshot ? snapshot.time : 0.0f) * 0.00115f) * 9.5f
                                 + std::sin ((float) x * 0.041f - (float) r * 0.018f - (hasSnapshot ? snapshot.time : 0.0f) * 0.00082f) * 6.5f)
                                * (0.32f + v * 0.9f);
            const float sy = py - disp * amplitude * (0.38f + v * 0.96f) - swell;
            if (x == 0)
                path.startNewSubPath (sx, sy);
            else
                path.lineTo (sx, sy);
        }

        const float alpha = (0.055f + v * 0.19f) * layerAlpha * (r % 5 == 0 ? 1.6f : 1.0f);
        g.setColour (juce::Colour (0xff8fd3e7).withAlpha (alpha));
        g.strokePath (path, juce::PathStrokeType (r % 5 == 0 ? 1.0f : 0.55f));

        if (r % 4 == 0)
        {
            g.setColour (juce::Colour (0xffd7f4fb).withAlpha (0.12f * layerAlpha * (0.4f + v)));
            g.strokePath (path, juce::PathStrokeType (1.2f));
        }
    }

    // Disturbance rings.
    if (hasSnapshot)
    {
        for (int i = 0; i < snapshot.numEvents; ++i)
        {
            const auto& event = snapshot.events[(size_t) i];
            const float v = event.y;
            const float scale = 0.68f + v * 0.52f;
            const float x = geo.centre + (event.x - 0.5f) * geo.plotWidth * scale;
            const float y = geo.horizon + std::pow (v, 1.48f) * (geo.waterBottom - geo.horizon);
            const float fade = clampf (1.0f - event.age / 5.8f, 0.0f, 1.0f);
            const float radius = (event.age * (0.018f + event.strength * 0.013f)) * geo.plotWidth * (0.5f + v * 0.7f);
            for (int k = 0; k < 3; ++k)
            {
                const float rr = radius * (1.0f - 0.22f * (float) k);
                if (rr < 1.0f)
                    continue;
                g.setColour (colours::cyan.withAlpha (fade * event.strength * (0.28f - 0.05f * (float) k)));
                g.drawEllipse (x - rr, y - rr * 0.32f, rr * 2.0f, rr * 0.64f, 0.8f);
            }
        }
    }

    // Central field lock.
    g.setColour (colours::cyan.withAlpha (0.32f));
    g.drawEllipse (geo.centre - 18.0f, geo.baseY + 4.0f, 36.0f, 36.0f, 0.7f);
    g.drawLine (geo.centre - 27.0f, geo.baseY + 22.0f, geo.centre - 11.0f, geo.baseY + 22.0f, 0.7f);
    g.drawLine (geo.centre + 11.0f, geo.baseY + 22.0f, geo.centre + 27.0f, geo.baseY + 22.0f, 0.7f);
    g.drawLine (geo.centre, geo.baseY - 5.0f, geo.centre, geo.baseY + 11.0f, 0.7f);
    g.drawLine (geo.centre, geo.baseY + 33.0f, geo.centre, geo.baseY + 49.0f, 0.7f);
    g.setFont (monoFont (6.0f));
    g.drawText ("FIELD LOCK", (int) geo.centre - 34, (int) geo.baseY + 52, 68, 10,
                juce::Justification::centred, false);

    g.restoreState();
}

void FluidDisplay::paintCurve (juce::Graphics& g, const Geometry& geo)
{
    const int points = 200;
    juce::Path line;
    for (int i = 0; i <= points; ++i)
    {
        const float frequency = 20.0f * std::pow (1000.0f, (float) i / (float) points);
        const float x = geo.left + (float) i / (float) points * geo.plotWidth;
        const float y = responseY (frequency, geo);
        if (i == 0)
            line.startNewSubPath (x, y);
        else
            line.lineTo (x, y);
    }

    juce::Path fill = line;
    fill.lineTo (geo.right, geo.bottom - 6.0f);
    fill.lineTo (geo.left, geo.bottom - 6.0f);
    fill.closeSubPath();

    juce::ColourGradient fillGradient (juce::Colour (0xffbfe9f5).withAlpha (0.075f), 0.0f, geo.top,
                                       juce::Colour (0xff6fa4b6).withAlpha (0.0f), 0.0f, geo.bottom, false);
    g.setGradientFill (fillGradient);
    g.fillPath (fill);

    g.setColour (juce::Colour (0xfff2fcff));
    g.strokePath (line, juce::PathStrokeType (1.45f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // Selected band marker.
    const float selectedX = freqToX (bandCentre (selectedBand, bandCount), geo);
    g.setColour (colours::cyan.withAlpha (0.16f));
    g.drawVerticalLine ((int) selectedX, geo.top + 14.0f, geo.bottom - 6.0f);

    // Handles.
    for (const auto& handle : handles)
    {
        const bool selected = handle.band == selectedBand;
        g.setColour (selected ? colours::cyan : juce::Colour (0xffdceff5));
        g.fillEllipse (handle.position.x - (selected ? 4.2f : 3.4f), handle.position.y - (selected ? 4.2f : 3.4f),
                       selected ? 8.4f : 6.8f, selected ? 8.4f : 6.8f);
        g.setColour (colours::panelDeep);
        g.fillEllipse (handle.position.x - 1.5f, handle.position.y - 1.5f, 3.0f, 3.0f);
    }
}

void FluidDisplay::paintBands (juce::Graphics& g, const Geometry& geo)
{
    g.setColour (colours::cyan.withAlpha (0.12f));
    for (int i = 0; i < bandCount; ++i)
    {
        const float x = freqToX (bandCentre (i, bandCount), geo);
        g.drawVerticalLine ((int) x, geo.top + 10.0f, geo.bottom - 6.0f);
    }
}

void FluidDisplay::paintFlow (juce::Graphics& g, const Geometry& geo)
{
    const float t = hasSnapshot ? snapshot.time : 0.0f;
    for (int i = 0; i < 32; ++i)
    {
        const float depth = 0.2f + ((float) i * 0.371f - std::floor ((float) i * 0.371f)) * 0.76f;
        const float scale = 0.68f + depth * 0.52f;
        const float x = geo.centre + (((float) i * 0.618f) - std::floor ((float) i * 0.618f) - 0.5f) * geo.plotWidth * scale
                        + std::sin (t * 0.0002f + (float) i) * 10.0f;
        const float y = geo.horizon + std::pow (depth, 1.48f) * (geo.waterBottom - geo.horizon);
        const float len = 5.0f + 12.0f * (0.4f + depth);
        g.setColour (colours::cyan.withAlpha (0.17f));
        g.drawLine (x - len, y, x + len, y, 0.8f);
    }
}

void FluidDisplay::mouseDown (const juce::MouseEvent& event)
{
    for (int i = 0; i < 4; ++i)
    {
        if (layerButtons[(size_t) i].contains (event.getPosition()))
        {
            setLayer (i);
            return;
        }
    }

    const int hi = handleAt (event.position);
    if (hi >= 0)
    {
        draggingHandle = true;
        dragHandle = hi;
        dragStartY = event.position.y;
        dragStartGain = processor.getBandGainDb (handles[(size_t) hi].band);
        selectBand (handles[(size_t) hi].band);
        return;
    }

    draggingSurface = true;
    lastInjectionMs = 0.0;
    injectAt (event.position, 0.85f);
}

void FluidDisplay::mouseDrag (const juce::MouseEvent& event)
{
    if (draggingHandle && dragHandle >= 0)
    {
        const float db = dragStartGain + (dragStartY - event.position.y) / std::max (60.0f, (float) getHeight() * 0.32f) * 12.0f;
        processor.setBandGainDb (handles[(size_t) dragHandle].band, db);
        refreshFromProcessor();
        repaint();
        return;
    }

    if (draggingSurface)
    {
        const double now = juce::Time::getMillisecondCounterHiRes();
        if (now - lastInjectionMs > 55.0)
        {
            injectAt (event.position, 0.5f);
            lastInjectionMs = now;
        }
    }
}

void FluidDisplay::mouseUp (const juce::MouseEvent&)
{
    draggingHandle = false;
    dragHandle = -1;
    draggingSurface = false;
}

void FluidDisplay::mouseMove (const juce::MouseEvent& event)
{
    setMouseCursor (handleAt (event.position) >= 0 ? juce::MouseCursor::UpDownResizeCursor
                                                   : juce::MouseCursor::CrosshairCursor);
}

void FluidDisplay::mouseExit (const juce::MouseEvent&)
{
    setMouseCursor (juce::MouseCursor::NormalCursor);
}
} // namespace hydra::ui
