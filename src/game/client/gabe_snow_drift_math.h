#ifndef GABE_SNOW_DRIFT_MATH_H
#define GABE_SNOW_DRIFT_MATH_H

#include <math.h>

// Independent of the SDK so the transport and geometry math can be tested.
namespace GabeSnowDrift
{
    inline float Clamp(float x, float a, float b)
    { return x < a ? a : (x > b ? b : x); }
    inline float Min(float a, float b) { return a < b ? a : b; }
    inline float Max(float a, float b) { return a > b ? a : b; }
    inline float Mix(float a, float b, float t) { return a + (b - a) * t; }
    inline float Smooth(float x)
    { x = Clamp(x, 0, 1); return x * x * (3.0f - 2.0f * x); }

    inline float Hash(int x, int y, unsigned int salt)
    {
        unsigned int h = (unsigned int)x * 73856093u ^
                         (unsigned int)y * 19349663u ^ salt;
        h ^= h >> 16; h *= 0x7feb352du;
        h ^= h >> 15; h *= 0x846ca68bu; h ^= h >> 16;
        return float(h & 65535u) / 65535.0f;
    }

    inline float Noise(float x, float y, float scale, unsigned int salt)
    {
        const float px = x / scale, py = y / scale;
        const int ix = (int)floorf(px), iy = (int)floorf(py);
        const float u = Smooth(px - ix), v = Smooth(py - iy);
        return Mix(Mix(Hash(ix, iy, salt), Hash(ix+1, iy, salt), u),
                   Mix(Hash(ix, iy+1, salt), Hash(ix+1, iy+1, salt), u), v);
    }

    inline float Capacity(float base)
    { return Min(128.0f, Max(0.0f, base) * 3.5f); }

    // New accumulation follows the replicated depth; melting removes a
    // fraction of local mass, including old piles. Steep surfaces catch less.
    inline float UpdateMass(float mass, float previousBase, float base, float normalZ)
    {
        if (base <= 0.04f) return 0.0f;
        if (previousBase <= 0.04f)
            mass = base * Clamp(normalZ, 0.35f, 1.0f);
        else if (base > previousBase)
            mass += (base - previousBase) * Clamp(normalZ, 0.35f, 1.0f);
        else if (base < previousBase)
            mass *= base / previousBase;
        return Clamp(mass, 0, Capacity(base));
    }

    // Powder is mobile in cold weather; damp/near-freezing snow is sticky.
    // Wind input is in mph, duration in seconds.
    inline float Mobility(float mph, float temperature, bool snowing, float dt)
    {
        const float wind = Smooth((mph - 7.0f) / 68.0f);
        const float powder = Mix(0.10f, 1.0f, Smooth((-temperature + 0.5f) / 9.5f));
        const float fresh = snowing ? 1.0f : 0.58f;
        return Clamp(dt * 1.0f * wind * powder * fresh, 0, 0.30f);
    }

    // Flux is bounded by available source mass and destination capacity.
    // The caller adds/subtracts the SAME amount to preserve local mass.
    inline float Transfer(float source, float destination, float capacity, float requested)
    {
        return Max(0.0f, Min(requested, Min(source, capacity - destination)));
    }

    inline float WindRequest(float mass, float mobility, float axisWeight,
                             float sourceShelter, float destinationShelter,
                             float rise)
    {
        if (rise > 18.0f) return 0;
        const float open = 1.0f - 0.85f * Clamp(sourceShelter, 0, 1);
        const float capture = 0.65f + 0.35f * Clamp(destinationShelter, 0, 1);
        const float uphill = 1.0f - 0.80f * Smooth(rise / 18.0f);
        return mass * mobility * axisWeight * open * capture * uphill;
    }

    inline float SettleRequest(float surfaceDifference, float dt, float temperature)
    {
        // Relax steep piles; colder dry snow slumps faster than wet snow.
        return Max(0, fabsf(surfaceDifference) - 8.0f) *
            Clamp(dt * (temperature < -2.0f ? 0.55f : 0.25f), 0, 0.35f);
    }

    inline float ShapeDepth(float mass, float validFraction, float x, float y)
    {
        // Clip the snow BEFORE the boundary of a missing ground cell.
        // Noise changes the contour, not just the color.
        const float coarse = Noise(x, y, 73.0f, 0x1207u);
        const float fine = Noise(x, y, 19.0f, 0x91f3u);
        const float micro = Noise(x, y, 6.5f, 0x2f37u);
        const float edge = 0.50f + 0.12f * fine;
        const float mask = Smooth((validFraction - edge) / (1.0f - edge));
        const float rough = 0.60f + 0.58f * coarse + 0.22f * fine + 0.12f * micro;
        const float threshold = 0.08f + 0.65f * fine + 0.12f * micro;
        return Min(128.0f, mass * mask * rough - threshold);
    }

    inline float EdgeIntersection(float a, float b)
    {
        const float d = a - b;
        return fabsf(d) < 0.000001f ? 0.5f : Clamp(a / d, 0, 1);
    }

    inline float Rim(float radiusSquared, float cut)
    {
        const float r = sqrtf(Max(0.0f, radiusSquared));
        if (r <= 1.0f || r >= 1.45f) return 0;
        const float q = (r - 1.0f) / 0.45f;
        return cut * 0.18f * 4.0f * q * (1.0f - q);
    }
}
#endif
