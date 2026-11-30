#include "FluidEngine.h"

#include <algorithm>
#include <cmath>

namespace hydra
{
namespace
{
constexpr float pi = 3.14159265358979323846f;

float clampf (float v, float lo, float hi) noexcept
{
    return std::min (hi, std::max (lo, v));
}

float lerpf (float a, float b, float t) noexcept
{
    return a + (b - a) * t;
}
} // namespace

FluidEngine::FluidEngine()
{
    events.reserve (24);
    reset (1u);
}

void FluidEngine::clearEvents()
{
    events.clear();
}

void FluidEngine::reset (std::uint32_t newSeed)
{
    seed = newSeed == 0 ? 1u : newSeed;
    rng = seed;
    h.fill (0.0f);
    v.fill (0.0f);
    tmp.fill (0.0f);
    mod.fill (0.0f);
    clearEvents();
    time = 0.0f;
    nextRipple = 0.18f;
}

float FluidEngine::nextRandom() noexcept
{
    rng += 0x6D2B79F5u;
    std::uint32_t t = rng;
    t = (t ^ (t >> 15)) * (t | 1u);
    t ^= t + (t ^ (t >> 7)) * (t | 61u);
    return (float) ((t ^ (t >> 14)) >> 8) / 16777216.0f;
}

void FluidEngine::addDisturbance (float nx, float ny, float strength, float radius)
{
    const float cx = clampf (nx, 0.03f, 0.97f) * (float) (cols - 1);
    const float cy = clampf (ny, 0.03f, 0.97f) * (float) (rows - 1);
    const float r = std::max (0.8f, radius);
    const float amp = strength * (0.055f + 0.05f * lastPressure);

    const int x0 = std::max (1, (int) std::floor (cx - r * 4.0f));
    const int x1 = std::min (cols - 2, (int) std::ceil (cx + r * 4.0f));
    const int y0 = std::max (1, (int) std::floor (cy - r * 4.0f));
    const int y1 = std::min (rows - 2, (int) std::ceil (cy + r * 4.0f));

    for (int y = y0; y <= y1; ++y)
    {
        for (int x = x0; x <= x1; ++x)
        {
            const float dx = (float) x - cx;
            const float dy = (float) y - cy;
            const float fall = std::exp (-(dx * dx + dy * dy) / (2.0f * r * r));
            const int i = indexOf (x, y);
            h[(size_t) i] += amp * fall;
            v[(size_t) i] += amp * fall * 0.6f;
        }
    }

    events.push_back ({ clampf (nx, 0.02f, 0.98f), clampf (ny, 0.02f, 0.98f), 0.0f,
                        clampf (strength, 0.1f, 1.5f) });
    if (events.size() > 18u)
        events.erase (events.begin());
}

void FluidEngine::triggerRing (float nx, float ny, float strength)
{
    addDisturbance (nx, ny, strength, 0.55f + nextRandom() * 0.7f);
}

void FluidEngine::step (float dt, const FluidParams& p)
{
    if (! p.enabled)
        return;

    lastPressure = p.pressure;
    time += dt;

    if (p.ripple > 0.02f)
    {
        const float rate = 0.32f + p.ripple * 4.5f;
        if (time > nextRipple)
        {
            const float x = 0.12f + nextRandom() * 0.76f;
            const float y = 0.2f + nextRandom() * 0.65f;
            const float strength = (0.18f + p.ripple * 0.55f) * (0.7f + nextRandom() * 0.6f);
            triggerRing (x, y, strength);
            nextRipple = time + (1.0f / rate) * (0.58f + nextRandom() * 0.85f);
        }
    }

    substep (dt * 0.5f, p);
    substep (dt * 0.5f, p);
}

void FluidEngine::substep (float dt, const FluidParams& p)
{
    const float c2 = clampf (0.036f + p.pressure * 0.052f, 0.018f, 0.115f);
    const float damping = clampf (1.0f - (0.0018f + p.viscosity * 0.0135f + p.depth * 0.006f),
                                  0.97f, 0.9994f);

    const int injections = 1 + (int) std::floor (p.turbulence * 10.0f);
    for (int n = 0; n < injections; ++n)
    {
        const int x = 2 + (int) (nextRandom() * (float) (cols - 4));
        const int y = 2 + (int) (nextRandom() * (float) (rows - 4));
        const int i = indexOf (x, y);
        const float force = (nextRandom() * 2.0f - 1.0f) * p.turbulence * 0.002f;
        v[(size_t) i] += force;
        h[(size_t) i] += force * 0.3f;
    }

    const float windPhase = time * (0.55f + p.flow * 1.9f);
    const float windDrive = p.flow * (0.00055f + p.pressure * 0.0007f);

    for (int y = 1; y < rows - 1; ++y)
    {
        for (int x = 1; x < cols - 1; ++x)
        {
            const int i = indexOf (x, y);
            const float lap = h[(size_t) (i - 1)] + h[(size_t) (i + 1)]
                            + h[(size_t) (i - cols)] + h[(size_t) (i + cols)]
                            - 4.0f * h[(size_t) i];
            v[(size_t) i] += lap * c2;

            if (windDrive > 0.00001f)
            {
                const float wind = std::sin ((float) x * 0.19f + (float) y * 0.062f - windPhase) * 0.64f
                                 + std::sin ((float) x * 0.083f - (float) y * 0.104f + windPhase * 0.63f) * 0.36f;
                v[(size_t) i] += wind * windDrive;
            }

            v[(size_t) i] *= damping;
            h[(size_t) i] += v[(size_t) i];
            h[(size_t) i] = clampf (h[(size_t) i], -1.2f, 1.2f);
            v[(size_t) i] = clampf (v[(size_t) i], -0.45f, 0.45f);
        }
    }

    const float smooth = clampf (p.tension * 0.012f + p.diffusion * 0.014f, 0.0f, 0.026f);
    if (smooth > 0.001f)
    {
        for (int y = 1; y < rows - 1; ++y)
        {
            for (int x = 1; x < cols - 1; ++x)
            {
                const int i = indexOf (x, y);
                tmp[(size_t) i] = h[(size_t) i] * (1.0f - smooth)
                                + (h[(size_t) (i - 1)] + h[(size_t) (i + 1)]
                                   + h[(size_t) (i - cols)] + h[(size_t) (i + cols)]) * (smooth * 0.25f);
            }
        }

        for (int y = 1; y < rows - 1; ++y)
            for (int x = 1; x < cols - 1; ++x)
            {
                const int i = indexOf (x, y);
                h[(size_t) i] = tmp[(size_t) i];
            }
    }

    // Remove the DC component so the field is displacement around rest.
    float mean = 0.0f;
    for (float sample : h)
        mean += sample;
    mean /= (float) cells;
    for (float& sample : h)
        sample -= mean;

    // Stable musical energy envelope. Scaling the whole surface preserves nodes.
    float sum = 0.0f;
    for (float sample : h)
        sum += sample * sample;
    const float rms = std::sqrt (sum / (float) cells);
    const float target = 0.085f + p.pressure * 0.052f;
    if (rms > target && rms > 0.00001f)
    {
        const float scale = target / rms;
        for (int i = 0; i < cells; ++i)
        {
            h[(size_t) i] *= scale;
            v[(size_t) i] *= scale;
        }
    }

    for (auto& e : events)
    {
        e.age += dt;
        e.x += (p.flow - 0.5f) * dt * 0.03f;
        e.x = clampf (e.x, 0.02f, 0.98f);
    }

    events.erase (std::remove_if (events.begin(), events.end(),
                                  [] (const FluidEvent& e) { return e.age >= 6.4f; }),
                  events.end());
}

void FluidEngine::getModulation (int bandCount, const FluidParams& p, float* destination)
{
    const int n = std::clamp (bandCount, 1, 32);
    std::array<float, 32> out {};

    if (! p.enabled)
    {
        std::fill (destination, destination + n, 0.0f);
        mod.fill (0.0f);
        return;
    }

    const float flowPhase = std::fmod (time * (0.02f + p.flow * 0.06f), 1.0f);

    for (int b = 0; b < n; ++b)
    {
        float cx = ((float) b + 0.5f) / (float) n;
        cx += (flowPhase - 0.5f) * 0.035f * p.flow;
        cx = clampf (cx, 0.0f, 1.0f) * (float) (cols - 1);

        const int x0 = (int) std::floor (cx);
        const int x1 = std::min (cols - 1, x0 + 1);
        const float fx = cx - (float) x0;

        float sum = 0.0f;
        float sq = 0.0f;
        int count = 0;
        for (int y = 1; y < rows - 1; y += 2)
        {
            const float sample = h[(size_t) (y * cols + x0)] * (1.0f - fx)
                               + h[(size_t) (y * cols + x1)] * fx;
            sum += sample;
            sq += sample * sample;
            ++count;
        }

        const float sign = sum >= 0.0f ? 1.0f : -1.0f;
        const float rms = std::sqrt (sq / (float) std::max (1, count));
        const float raw = std::tanh (rms * (5.5f + p.pressure * 5.0f)) * sign;
        const float smear = clampf (0.16f + (1.0f - p.viscosity) * 0.52f, 0.08f, 0.82f);
        mod[(size_t) b] = lerpf (mod[(size_t) b], raw, smear);
        out[(size_t) b] = mod[(size_t) b];
    }

    const float spread = clampf (p.diffusion * 1.7f, 0.0f, 1.5f);
    if (spread > 0.02f)
    {
        std::array<float, 32> blurred {};
        for (int b = 0; b < n; ++b)
        {
            const float l = out[(size_t) std::max (0, b - 1)];
            const float r = out[(size_t) std::min (n - 1, b + 1)];
            blurred[(size_t) b] = out[(size_t) b] * (1.0f - spread * 0.42f) + (l + r) * spread * 0.21f;
        }
        out = blurred;
    }

    // Emphasise travelling structure over the slow basin-wide mode.
    std::array<float, 32> broad {};
    const int radius = std::max (2, (int) std::round ((float) n / 8.0f));
    for (int b = 0; b < n; ++b)
    {
        float sum = 0.0f;
        int count = 0;
        for (int k = -radius; k <= radius; ++k)
        {
            const int j = b + k;
            if (j >= 0 && j < n)
            {
                sum += out[(size_t) j];
                ++count;
            }
        }
        broad[(size_t) b] = sum / (float) std::max (1, count);
    }
    for (int b = 0; b < n; ++b)
        out[(size_t) b] = lerpf (out[(size_t) b], out[(size_t) b] - broad[(size_t) b], 0.72f);

    if (std::abs (p.gravity) > 0.005f)
        for (int b = 0; b < n; ++b)
        {
            const float x = n == 1 ? 0.5f : (float) b / (float) (n - 1);
            out[(size_t) b] += p.gravity * (x - 0.5f) * 0.4f;
        }

    const float scale = 0.34f + p.depth;
    for (int b = 0; b < n; ++b)
        destination[b] = clampf (out[(size_t) b] * scale, -1.15f, 1.15f);
}

float FluidEngine::getEnergy() const
{
    float sum = 0.0f;
    int count = 0;
    for (int i = 0; i < cells; i += 7)
    {
        sum += h[(size_t) i] * h[(size_t) i];
        ++count;
    }
    return std::sqrt (sum / (float) std::max (1, count));
}

float FluidEngine::getMaxAbs() const
{
    float m = 0.0f;
    for (int i = 0; i < cells; i += 2)
        m = std::max (m, std::abs (h[(size_t) i]));
    return m;
}

void FluidEngine::getSnapshot (FluidSnapshot& destination) const
{
    destination.height = h;
    destination.energy = getEnergy();
    destination.time = time;
    destination.numEvents = (int) std::min (events.size(), (size_t) FluidSnapshot::maxEvents);
    for (int i = 0; i < destination.numEvents; ++i)
        destination.events[(size_t) i] = events[(size_t) i];
}
} // namespace hydra
