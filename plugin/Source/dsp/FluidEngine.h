#pragma once

#include <array>
#include <cstdint>
#include <vector>

namespace hydra
{
struct FluidParams
{
    float flow = 0.0f;
    float ripple = 0.0f;
    float turbulence = 0.0f;
    float viscosity = 0.5f;
    float pressure = 0.0f;
    float gravity = 0.0f;
    float depth = 0.5f;
    float diffusion = 0.0f;
    float tension = 0.5f;
    bool enabled = true;
};

struct FluidEvent
{
    float x = 0.5f;
    float y = 0.5f;
    float age = 0.0f;
    float strength = 0.5f;
};

struct FluidSnapshot
{
    static constexpr int maxEvents = 20;
    std::array<float, 64 * 40> height {};
    std::array<FluidEvent, maxEvents> events {};
    int numEvents = 0;
    float energy = 0.0f;
    float time = 0.0f;
};

class FluidEngine
{
public:
    static constexpr int cols = 64;
    static constexpr int rows = 40;
    static constexpr int cells = cols * rows;

    FluidEngine();

    void reset (std::uint32_t newSeed);
    void setSeed (std::uint32_t newSeed) noexcept { seed = newSeed; }
    std::uint32_t getSeed() const noexcept { return seed; }

    void addDisturbance (float nx, float ny, float strength, float radius);
    void triggerRing (float nx, float ny, float strength);
    void step (float dt, const FluidParams& params);

    void getModulation (int bandCount, const FluidParams& params, float* destination);
    void getSnapshot (FluidSnapshot& destination) const;

    float getEnergy() const;
    float getMaxAbs() const;
    float getTime() const noexcept { return time; }

    const std::array<float, cells>& getHeights() const noexcept { return h; }

private:
    void substep (float dt, const FluidParams& params);
    int indexOf (int x, int y) const noexcept { return y * cols + x; }
    float nextRandom() noexcept;
    void clearEvents();

    std::uint32_t seed = 1;
    std::uint32_t rng = 1;
    std::array<float, cells> h {};
    std::array<float, cells> v {};
    std::array<float, cells> tmp {};
    std::array<float, 32> mod {};
    std::vector<FluidEvent> events;
    float time = 0.0f;
    float nextRipple = 0.18f;
    float lastPressure = 0.0f;
};
} // namespace hydra
