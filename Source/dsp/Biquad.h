#pragma once

#include <algorithm>
#include <cmath>

namespace hydra
{
struct Biquad
{
    float b0 = 1.0f, b1 = 0.0f, b2 = 0.0f, a1 = 0.0f, a2 = 0.0f;
    float z1[2] { 0.0f, 0.0f };
    float z2[2] { 0.0f, 0.0f };

    void reset() noexcept
    {
        z1[0] = z1[1] = z2[0] = z2[1] = 0.0f;
    }

    inline float process (int channel, float x) noexcept
    {
        const int ch = channel & 1;
        const float y = b0 * x + z1[ch];
        z1[ch] = b1 * x - a1 * y + z2[ch];
        z2[ch] = b2 * x - a2 * y;
        return y;
    }

    void setPeaking (double sampleRate, double frequency, double q, double gainDb) noexcept
    {
        const double A = std::pow (10.0, gainDb / 40.0);
        const double w0 = 2.0 * 3.14159265358979323846 * frequency / sampleRate;
        const double cosw = std::cos (w0);
        const double alpha = std::sin (w0) / (2.0 * std::max (0.05, q));
        const double a0 = 1.0 + alpha / A;

        b0 = (float) ((1.0 + alpha * A) / a0);
        b1 = (float) ((-2.0 * cosw) / a0);
        b2 = (float) ((1.0 - alpha * A) / a0);
        a1 = (float) ((-2.0 * cosw) / a0);
        a2 = (float) ((1.0 - alpha / A) / a0);
    }

    void setLowPass (double sampleRate, double frequency, double q) noexcept
    {
        const double w0 = 2.0 * 3.14159265358979323846 * frequency / sampleRate;
        const double cosw = std::cos (w0);
        const double alpha = std::sin (w0) / (2.0 * std::max (0.05, q));
        const double a0 = 1.0 + alpha;

        b0 = (float) ((1.0 - cosw) * 0.5 / a0);
        b1 = (float) ((1.0 - cosw) / a0);
        b2 = b0;
        a1 = (float) (-2.0 * cosw / a0);
        a2 = (float) ((1.0 - alpha) / a0);
    }

    void setHighPass (double sampleRate, double frequency, double q) noexcept
    {
        const double w0 = 2.0 * 3.14159265358979323846 * frequency / sampleRate;
        const double cosw = std::cos (w0);
        const double alpha = std::sin (w0) / (2.0 * std::max (0.05, q));
        const double a0 = 1.0 + alpha;

        b0 = (float) ((1.0 + cosw) * 0.5 / a0);
        b1 = (float) (-(1.0 + cosw) / a0);
        b2 = b0;
        a1 = (float) (-2.0 * cosw / a0);
        a2 = (float) ((1.0 - alpha) / a0);
    }

    void setBandPass (double sampleRate, double frequency, double q) noexcept
    {
        const double w0 = 2.0 * 3.14159265358979323846 * frequency / sampleRate;
        const double cosw = std::cos (w0);
        const double alpha = std::sin (w0) / (2.0 * std::max (0.05, q));
        const double a0 = 1.0 + alpha;

        b0 = (float) (alpha / a0);
        b1 = 0.0f;
        b2 = (float) (-alpha / a0);
        a1 = (float) (-2.0 * cosw / a0);
        a2 = (float) ((1.0 - alpha) / a0);
    }

    void setNotch (double sampleRate, double frequency, double q) noexcept
    {
        const double w0 = 2.0 * 3.14159265358979323846 * frequency / sampleRate;
        const double cosw = std::cos (w0);
        const double alpha = std::sin (w0) / (2.0 * std::max (0.05, q));
        const double a0 = 1.0 + alpha;

        b0 = (float) (1.0 / a0);
        b1 = (float) (-2.0 * cosw / a0);
        b2 = b0;
        a1 = (float) (-2.0 * cosw / a0);
        a2 = (float) ((1.0 - alpha) / a0);
    }
};
} // namespace hydra
