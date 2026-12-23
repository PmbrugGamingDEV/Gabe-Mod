#ifndef GABE_WEATHER_WIND_H
#define GABE_WEATHER_WIND_H
#include <math.h>

// Source world units are approximately inches. Preserve the existing ConVar
// units; convert only at the simulation/preset and menu presentation boundaries.
namespace GabeWind
{
    static const float UnitsPerMph = 17.6f;
    static const float MaxMph = 165.0f;
    static const float MaxUnits = 2904.0f;

    inline float Clamp(float x, float low, float high)
    {
        return x < low ? low : (x > high ? high : x);
    }

    inline float Smooth(float x)
    {
        x = Clamp(x, 0.0f, 1.0f);
        return x * x * (3.0f - 2.0f * x);
    }

    // Pure integer hash, no frame-dependent RNG or state on individual clients.
    // unsigned arithmetic deliberately wraps on the 32-bit Source SDK types.
    inline float Random01(unsigned int index, unsigned int salt, unsigned int seed)
    {
        unsigned int h = index * 747796405u + salt * 2891336453u + seed * 277803737u;
        h ^= h >> 16; h *= 2246822519u;
        h ^= h >> 13; h *= 3266489917u;
        h ^= h >> 16;
        return float(h & 0x00FFFFFFu) / 16777216.0f;
    }

    inline float Noise(float time, float period, unsigned int salt, unsigned int seed)
    {
        const double phase = double(time) / period;
        const unsigned int cell = (unsigned int)floor(phase);
        const float a = Random01(cell, salt, seed) * 2.0f - 1.0f;
        const float b = Random01(cell + 1u, salt, seed) * 2.0f - 1.0f;
        return a + (b - a) * Smooth(float(phase - floor(phase)));
    }

    // Randomly timed finite gusts with varying amplitude and rise/fall.
    // Some intervals are calm; no sine-wave gust oscillator.
    inline float GustEnvelope(float time, float interval, unsigned int seed)
    {
        interval = Clamp(interval, 1.0f, 120.0f);
        const double phase = double(time) / interval;
        const unsigned int cell = (unsigned int)floor(phase);
        const float t = float(phase - floor(phase));
        if (Random01(cell, 31u, seed) < 0.20f)
            return 0.0f;
        const float duration = 0.25f + 0.46f * Random01(cell, 32u, seed);
        const float start = (1.0f - duration) * Random01(cell, 33u, seed);
        const float p = (t - start) / duration;
        if (p <= 0.0f || p >= 1.0f)
            return 0.0f;
        const float attack = 0.12f + 0.30f * Random01(cell, 34u, seed);
        const float envelope = p < attack ? Smooth(p / attack)
            : Smooth((1.0f - p) / (1.0f - attack));
        return envelope * (0.45f + 0.55f * Random01(cell, 35u, seed));
    }

    struct Sample { float speed, yaw, gust; };

    inline Sample Evaluate(float time, float sustained, float gustLimit,
                           float meanYaw, float interval, unsigned int seed)
    {
        time = time > 0.0f ? time : 0.0f;
        sustained = Clamp(sustained, 0.0f, MaxUnits);
        gustLimit = Clamp(gustLimit, 0.0f, MaxUnits);
        const float broad = Noise(time, 17.0f, 11u, seed);
        const float eddies = Noise(time, 2.7f, 12u, seed);
        const float background = sustained * (1.0f + 0.12f * broad + 0.04f * eddies);
        Sample s;
        s.gust = gustLimit * GustEnvelope(time, interval, seed);
        s.speed = Clamp(background + s.gust, 0.0f, MaxUnits);
        const float directionWander = 15.0f * Noise(time, 19.0f, 21u, seed)
                                    + 6.0f * Noise(time, 3.8f, 22u, seed);
        s.yaw = meanYaw + directionWander;
        return s;
    }
}
#endif
