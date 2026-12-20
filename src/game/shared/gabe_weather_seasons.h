// Gabe Mod seasonal climate profiles and server-time calendar.
// Header-only so both existing weather DLL projects can include it.
#ifndef GABE_WEATHER_SEASONS_H
#define GABE_WEATHER_SEASONS_H
#include <math.h>

enum GabeWeatherSeason
{
    GABE_SEASON_CUSTOM = -1,
    GABE_SEASON_SPRING = 0,
    GABE_SEASON_SUMMER = 1,
    GABE_SEASON_AUTUMN = 2,
    GABE_SEASON_WINTER = 3,
    GABE_SEASON_CYCLE = 4
};

inline const char *Gabe_SeasonName(int season)
{
    switch (season)
    {
    case GABE_SEASON_SPRING: return "Spring";
    case GABE_SEASON_SUMMER: return "Summer";
    case GABE_SEASON_AUTUMN: return "Autumn";
    case GABE_SEASON_WINTER: return "Winter";
    case GABE_SEASON_CYCLE: return "Cycle";
    default: return "Custom climate";
    }
}

struct GabeSeasonProfile
{
    float temperature, variation;
    float dryAfterDry, dryAfterWet, stormChance, hailChance;
    float windMultiplier;
};

inline GabeSeasonProfile Gabe_SeasonProfile(int season, float customTemperature)
{
    // Northern-temperate sandbox climate, not a real-world forecast.
    static const GabeSeasonProfile profiles[] = {
        {  9.0f, 12.0f, 0.42f, 0.24f, 0.32f, 0.20f, 1.05f }, // spring
        { 26.0f,  8.0f, 0.65f, 0.46f, 0.48f, 0.28f, 0.90f }, // summer
        { 10.0f, 12.0f, 0.43f, 0.28f, 0.20f, 0.14f, 1.30f }, // autumn
        { -7.0f,  9.0f, 0.40f, 0.27f, 0.05f, 0.10f, 1.20f }  // winter
    };
    if (season >= GABE_SEASON_SPRING && season <= GABE_SEASON_WINTER)
        return profiles[season];
    GabeSeasonProfile custom = { customTemperature, 8.0f, 0.48f, 0.32f, 0.28f, 0.23f, 1.0f };
    return custom;
}

// Keeps the season calendar independent of individual map curtime resets.
// Time is advanced only by the weather director while automatic weather runs.
class GabeSeasonClock
{
public:
    GabeSeasonClock() : m_mode(-2), m_current(GABE_SEASON_WINTER), m_elapsed(0.0),
        m_length(1500.0), m_long(1500.0), m_short(1000.0) {}

    bool Update(int mode, double longLength, double shortLength, double simulatedSeconds)
    {
        if (mode < GABE_SEASON_CUSTOM) mode = GABE_SEASON_CUSTOM;
        if (mode > GABE_SEASON_CYCLE) mode = GABE_SEASON_CYCLE;
        const int oldMode = m_mode, oldSeason = m_current;
        m_long = BoundLength(longLength);
        m_short = BoundLength(shortLength);
        const double newLength = Length(m_current);
        m_elapsed *= newLength / m_length;
        m_length = newLength;
        if (mode != m_mode)
        {
            m_mode = mode;
            m_elapsed = 0.0;
            if (mode != GABE_SEASON_CYCLE) m_current = mode;
            else if (m_current < GABE_SEASON_SPRING || m_current > GABE_SEASON_WINTER)
                m_current = GABE_SEASON_WINTER;
            m_length = Length(m_current);
        }
        if (m_mode == GABE_SEASON_CYCLE && simulatedSeconds > 0.0)
        {
            const double period = 2.0 * (m_long + m_short);
            const double remainder = fmod(simulatedSeconds, period);
            if (remainder >= 0.0 && remainder < period)
            {
                m_elapsed += remainder;
                // Less than one year of new time: at most four rollovers.
                for (int i = 0; i < 4 && m_elapsed >= m_length; ++i)
                {
                    m_elapsed -= m_length;
                    m_current = (m_current + 1) % 4;
                    m_length = Length(m_current);
                }
            }
        }
        return oldMode != m_mode || oldSeason != m_current;
    }

    int Current() const { return m_current; }
    double Remaining() const { return m_mode == GABE_SEASON_CYCLE ? m_length - m_elapsed : 0.0; }

private:
    int m_mode, m_current;
    double m_elapsed, m_length, m_long, m_short;
    static double BoundLength(double seconds)
    {
        if (!(seconds >= 60.0)) return 60.0;
        return seconds > 3600.0 ? 3600.0 : seconds;
    }
    double Length(int season) const
    {
        return season == GABE_SEASON_SPRING || season == GABE_SEASON_AUTUMN
            ? m_short : m_long;
    }
};

#endif
