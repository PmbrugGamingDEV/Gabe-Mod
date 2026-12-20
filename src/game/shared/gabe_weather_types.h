// Weather presentation profiles use the original precipitation mode IDs.
// Additional weather types are combinations of existing physical conditions.
#ifndef GABE_WEATHER_TYPES_H
#define GABE_WEATHER_TYPES_H

enum GabeWeatherMode { GABE_WEATHER_LEGACY=-1, GABE_WEATHER_CLEAR=0,
    GABE_WEATHER_RAIN=1, GABE_WEATHER_SNOW=2, GABE_WEATHER_HAIL=3 };

enum GabeCloudType { GABE_CLOUD_AUTO=-1, GABE_CLOUD_CIRRUS=0, GABE_CLOUD_CUMULUS,
    GABE_CLOUD_ALTOCUMULUS, GABE_CLOUD_STRATOCUMULUS, GABE_CLOUD_STRATUS,
    GABE_CLOUD_NIMBOSTRATUS, GABE_CLOUD_CUMULONIMBUS, GABE_CLOUD_COUNT };

struct GabeCloudProfile
{
    const char *name;
    float tile, width, height, altitude, separation, opacity, tint, drift;
};

inline const GabeCloudProfile &Gabe_CloudProfile(int type)
{
    static const GabeCloudProfile profiles[] = {
        // name               spacing width  depth altitude layer gap alpha shade drift
        { "Cirrus",           780,    1.65f, 0.24f, 1.35f,  0.04f,  0.47f,  0, 1.55f },
        { "Cumulus",          800,    0.64f, 0.62f, 0.90f,  0.15f,  0.90f, 10, 1.00f },
        { "Altocumulus",      480,    0.60f, 0.46f, 1.15f,  0.11f,  0.76f, 14, 1.20f },
        { "Stratocumulus",    650,    1.10f, 0.65f, 0.80f,  0.10f,  0.93f, 26, 0.85f },
        { "Stratus",          700,    1.75f, 1.45f, 0.62f,  0.05f,  0.90f, 34, 0.70f },
        { "Nimbostratus",     750,    1.60f, 1.45f, 0.70f,  0.12f,  1.10f, 60, 0.90f },
        { "Cumulonimbus",     950,    1.20f, 1.10f, 1.00f,  0.40f,  1.15f, 78, 1.25f }
    };
    if (type < 0 || type >= GABE_CLOUD_COUNT) type = GABE_CLOUD_CUMULUS;
    return profiles[type];
}

// Derive the automatic cloud deck from the synchronized actual conditions.
inline int Gabe_ChooseCloud(int mode, bool storm, float coverage, float intensity, float humidity)
{
    if (storm || mode == GABE_WEATHER_HAIL) return GABE_CLOUD_CUMULONIMBUS;
    if (mode == GABE_WEATHER_RAIN || mode == GABE_WEATHER_SNOW)
    {
        if (coverage >= 82 || intensity >= 1.7f) return GABE_CLOUD_NIMBOSTRATUS;
        return intensity < 0.5f ? GABE_CLOUD_STRATUS : GABE_CLOUD_STRATOCUMULUS;
    }
    if (coverage >= 82) return GABE_CLOUD_STRATUS;
    if (coverage >= 60) return GABE_CLOUD_STRATOCUMULUS;
    if (coverage >= 35 && humidity < 60) return GABE_CLOUD_ALTOCUMULUS;
    return coverage < 18 ? GABE_CLOUD_CIRRUS : GABE_CLOUD_CUMULUS;
}

enum GabeWeatherKind
{
    GABE_KIND_CLEAR, GABE_KIND_PARTLY_CLOUDY, GABE_KIND_OVERCAST, GABE_KIND_WINDSTORM,
    GABE_KIND_DRIZZLE, GABE_KIND_SHOWERS, GABE_KIND_RAIN, GABE_KIND_DOWNPOUR,
    GABE_KIND_THUNDERSTORM, GABE_KIND_FLURRIES, GABE_KIND_SNOW, GABE_KIND_HEAVY_SNOW,
    GABE_KIND_BLIZZARD, GABE_KIND_HAIL, GABE_KIND_HAILSTORM, GABE_KIND_COUNT
};

inline int Gabe_WeatherKind(int mode, bool storm, float intensity, float clouds, float wind)
{
    if (mode == GABE_WEATHER_HAIL) return storm || intensity >= 1.8f ? GABE_KIND_HAILSTORM : GABE_KIND_HAIL;
    if (mode == GABE_WEATHER_RAIN)
    {
        if (storm) return GABE_KIND_THUNDERSTORM;
        if (intensity < 0.5f) return GABE_KIND_DRIZZLE;
        if (intensity >= 1.8f) return GABE_KIND_DOWNPOUR;
        return clouds < 78 ? GABE_KIND_SHOWERS : GABE_KIND_RAIN;
    }
    if (mode == GABE_WEATHER_SNOW)
    {
        if (intensity >= 1.8f && wind >= 65) return GABE_KIND_BLIZZARD;
        if (intensity >= 1.8f) return GABE_KIND_HEAVY_SNOW;
        return intensity < 0.5f ? GABE_KIND_FLURRIES : GABE_KIND_SNOW;
    }
    if (wind >= 65) return GABE_KIND_WINDSTORM;
    if (clouds >= 75) return GABE_KIND_OVERCAST;
    return clouds >= 18 ? GABE_KIND_PARTLY_CLOUDY : GABE_KIND_CLEAR;
}

inline const char *Gabe_WeatherKindName(int kind)
{
    static const char *const names[] = {
        "Clear", "Partly cloudy", "Overcast", "Windstorm", "Drizzle", "Rain showers",
        "Rain", "Downpour", "Thunderstorm", "Flurries", "Snow", "Heavy snow",
        "Blizzard", "Hail", "Hailstorm"
    };
    return kind >= 0 && kind < GABE_KIND_COUNT ? names[kind] : "Unknown";
}
#endif
