// Weather presentation profiles use the original precipitation mode IDs.
// Additional weather types are combinations of existing physical conditions.
#ifndef GABE_WEATHER_TYPES_H
#define GABE_WEATHER_TYPES_H

enum GabeWeatherMode { GABE_WEATHER_LEGACY=-1, GABE_WEATHER_CLEAR=0,
    GABE_WEATHER_RAIN=1, GABE_WEATHER_SNOW=2, GABE_WEATHER_HAIL=3 };

enum GabeCloudType
{
    GABE_CLOUD_AUTO = -1,

    GABE_CLOUD_CIRRUS = 0,
    GABE_CLOUD_CUMULUS,
    GABE_CLOUD_ALTOCUMULUS,
    GABE_CLOUD_STRATOCUMULUS,
    GABE_CLOUD_STRATUS,
    GABE_CLOUD_NIMBOSTRATUS,
    GABE_CLOUD_CUMULONIMBUS,

    // Cirrus species.
    GABE_CLOUD_CIRRUS_FIBRATUS,
    GABE_CLOUD_CIRRUS_UNCINUS,
    GABE_CLOUD_CIRRUS_SPISSATUS,
    GABE_CLOUD_CIRRUS_CASTELLANUS,
    GABE_CLOUD_CIRRUS_FLOCCUS,

    // Cirrostratus species.
    GABE_CLOUD_CIRROSTRATUS_FIBRATUS,
    GABE_CLOUD_CIRROSTRATUS_NEBULOSUS,

    // Cirrocumulus species.
    GABE_CLOUD_CIRROCUMULUS_STRATIFORMIS,
    GABE_CLOUD_CIRROCUMULUS_LENTICULARIS,
    GABE_CLOUD_CIRROCUMULUS_CASTELLANUS,
    GABE_CLOUD_CIRROCUMULUS_FLOCCUS,

    // Altocumulus species and varieties.
    GABE_CLOUD_ALTOCUMULUS_STRATIFORMIS,
    GABE_CLOUD_ALTOCUMULUS_LENTICULARIS,
    GABE_CLOUD_ALTOCUMULUS_CASTELLANUS,
    GABE_CLOUD_ALTOCUMULUS_FLOCCUS,
    GABE_CLOUD_ALTOCUMULUS_VOLUTUS,
    GABE_CLOUD_ALTOCUMULUS_UNDULATUS,
    GABE_CLOUD_ALTOCUMULUS_LACUNOSUS,

    // Altostratus varieties.
    GABE_CLOUD_ALTOSTRATUS_TRANSLUCIDUS,
    GABE_CLOUD_ALTOSTRATUS_OPACUS,
    GABE_CLOUD_ALTOSTRATUS_UNDULATUS,

    GABE_CLOUD_COUNT
};

struct GabeCloudProfile
{
    const char* name;
    float tile, width, height, altitude;
    float separation, opacity, tint, drift;
};

inline const GabeCloudProfile& Gabe_CloudProfile(int type)
{
    static const GabeCloudProfile profiles[] =
    {
        // Name, spacing, width, depth, altitude,
        // layer gap, alpha, shade, drift

        // Original clouds.
        { "Cirrus",        780, 1.65f, 0.24f, 1.35f, 0.04f, 0.47f,  0, 1.55f },
        { "Cumulus",       800, 0.64f, 0.62f, 0.90f, 0.15f, 0.90f, 10, 1.00f },
        { "Altocumulus",   480, 0.60f, 0.46f, 1.15f, 0.11f, 0.76f, 14, 1.20f },
        { "Stratocumulus", 650, 1.10f, 0.65f, 0.80f, 0.10f, 0.93f, 26, 0.85f },
        { "Stratus",       700, 1.75f, 1.45f, 0.62f, 0.05f, 0.90f, 34, 0.70f },
        { "Nimbostratus",  750, 1.60f, 1.45f, 0.70f, 0.12f, 1.10f, 60, 0.90f },
        { "Cumulonimbus",  950, 1.20f, 1.10f, 1.00f, 0.40f, 1.15f, 78, 1.25f },

        // Cirrus.
        { "Cirrus fibratus",    900, 2.40f, 0.12f, 1.85f, 0.03f, 0.32f, 0, 1.85f },
        { "Cirrus uncinus",     820, 1.90f, 0.28f, 1.90f, 0.07f, 0.42f, 0, 1.95f },
        { "Cirrus spissatus",   720, 1.55f, 0.48f, 1.70f, 0.09f, 0.75f, 8, 1.65f },
        { "Cirrus castellanus", 650, 0.75f, 0.55f, 1.80f, 0.22f, 0.58f, 4, 1.75f },
        { "Cirrus floccus",     540, 0.55f, 0.32f, 1.85f, 0.12f, 0.50f, 2, 1.80f },

        // Cirrostratus.
        { "Cirrostratus fibratus",  1050, 2.50f, 1.10f, 1.95f, 0.03f, 0.28f, 0, 1.65f },
        { "Cirrostratus nebulosus", 1200, 2.80f, 2.10f, 2.00f, 0.02f, 0.24f, 2, 1.50f },

        // Cirrocumulus.
        { "Cirrocumulus stratiformis", 300, 0.48f, 0.36f, 1.90f, 0.05f, 0.56f, 0, 1.70f },
        { "Cirrocumulus lenticularis", 460, 1.15f, 0.30f, 1.85f, 0.05f, 0.60f, 2, 0.85f },
        { "Cirrocumulus castellanus",  360, 0.48f, 0.52f, 1.85f, 0.18f, 0.64f, 4, 1.60f },
        { "Cirrocumulus floccus",      320, 0.40f, 0.35f, 1.90f, 0.10f, 0.55f, 2, 1.75f },

        // Altocumulus.
        { "Altocumulus stratiformis",  440, 0.80f, 0.55f, 1.25f, 0.10f, 0.82f, 12, 1.20f },
        { "Altocumulus lenticularis",  850, 1.70f, 0.38f, 1.35f, 0.08f, 0.88f, 16, 0.30f },
        { "Altocumulus castellanus",   520, 0.70f, 0.82f, 1.30f, 0.32f, 0.88f, 20, 1.25f },
        { "Altocumulus floccus",       460, 0.52f, 0.48f, 1.35f, 0.15f, 0.74f, 10, 1.30f },
        { "Altocumulus volutus",      1100, 2.90f, 0.42f, 1.20f, 0.12f, 0.92f, 22, 1.45f },
        { "Altocumulus undulatus",     500, 1.45f, 0.34f, 1.30f, 0.08f, 0.78f, 12, 1.10f },
        { "Altocumulus lacunosus",     380, 0.85f, 0.65f, 1.35f, 0.07f, 0.72f, 10, 1.20f },

        // Altostratus.
        { "Altostratus translucidus", 1000, 2.30f, 1.70f, 1.40f, 0.04f, 0.55f, 22, 1.00f },
        { "Altostratus opacus",       1100, 2.50f, 2.00f, 1.30f, 0.07f, 1.00f, 48, 0.95f },
        { "Altostratus undulatus",     900, 2.10f, 1.15f, 1.35f, 0.10f, 0.78f, 30, 1.10f }
    };

    // Compile-time protection against missing profiles.
    typedef char CloudProfileCountCheck[
        (sizeof(profiles) / sizeof(profiles[0]) ==
            GABE_CLOUD_COUNT) ? 1 : -1
    ];

    if (type < 0 || type >= GABE_CLOUD_COUNT)
        type = GABE_CLOUD_CUMULUS;

    return profiles[type];
}

inline int Gabe_ChooseCloud(
    int mode,
    bool storm,
    float coverage,
    float intensity,
    float humidity)
{
    // Convective storms.
    if (storm || mode == GABE_WEATHER_HAIL)
        return GABE_CLOUD_CUMULONIMBUS;

    // Precipitating cloud systems.
    if (mode == GABE_WEATHER_RAIN ||
        mode == GABE_WEATHER_SNOW)
    {
        if (coverage >= 82 || intensity >= 1.7f)
            return GABE_CLOUD_NIMBOSTRATUS;

        if (intensity < 0.5f)
        {
            if (coverage >= 72)
                return GABE_CLOUD_ALTOSTRATUS_OPACUS;

            if (humidity >= 88)
                return GABE_CLOUD_STRATUS;

            return GABE_CLOUD_ALTOSTRATUS_TRANSLUCIDUS;
        }

        return GABE_CLOUD_STRATOCUMULUS;
    }

    // Sparse high-altitude ice clouds.
    if (coverage < 18)
    {
        if (humidity < 38)
            return GABE_CLOUD_CIRRUS_FIBRATUS;

        if (humidity < 46)
            return GABE_CLOUD_CIRRUS_UNCINUS;

        if (humidity < 54)
            return GABE_CLOUD_CIRRUS_FLOCCUS;

        if (humidity < 63)
            return GABE_CLOUD_CIRRUS_CASTELLANUS;

        return GABE_CLOUD_CIRRUS_SPISSATUS;
    }

    // Scattered clouds.
    if (coverage < 35)
    {
        if (humidity < 38)
            return GABE_CLOUD_CIRROCUMULUS_FLOCCUS;

        if (humidity < 44)
            return GABE_CLOUD_CIRROCUMULUS_LENTICULARIS;

        if (humidity < 50)
            return GABE_CLOUD_CIRROCUMULUS_CASTELLANUS;

        if (humidity < 56)
            return GABE_CLOUD_CIRROCUMULUS_STRATIFORMIS;

        if (humidity < 62)
            return GABE_CLOUD_ALTOCUMULUS_FLOCCUS;

        return GABE_CLOUD_CUMULUS;
    }

    // Broken mid-level cloud decks.
    if (coverage < 60)
    {
        if (humidity < 38)
            return GABE_CLOUD_ALTOCUMULUS_LENTICULARIS;

        if (humidity < 44)
            return GABE_CLOUD_ALTOCUMULUS_LACUNOSUS;

        if (humidity < 50)
            return GABE_CLOUD_ALTOCUMULUS_UNDULATUS;

        if (humidity < 55)
            return GABE_CLOUD_ALTOCUMULUS_VOLUTUS;

        if (humidity < 60)
            return GABE_CLOUD_ALTOCUMULUS_STRATIFORMIS;

        if (humidity < 68)
            return GABE_CLOUD_ALTOCUMULUS_CASTELLANUS;

        return GABE_CLOUD_CUMULUS;
    }

    // Extensive cloud layers.
    if (coverage < 82)
    {
        if (humidity < 48)
            return GABE_CLOUD_CIRROSTRATUS_FIBRATUS;

        if (humidity < 58)
            return GABE_CLOUD_CIRROSTRATUS_NEBULOSUS;

        if (humidity < 68)
            return GABE_CLOUD_ALTOSTRATUS_TRANSLUCIDUS;

        if (humidity < 76)
            return GABE_CLOUD_ALTOSTRATUS_UNDULATUS;

        return GABE_CLOUD_STRATOCUMULUS;
    }

    // Overcast.
    if (humidity < 55)
        return GABE_CLOUD_CIRROSTRATUS_NEBULOSUS;

    if (humidity < 70)
        return GABE_CLOUD_ALTOSTRATUS_TRANSLUCIDUS;

    if (humidity < 85)
        return GABE_CLOUD_ALTOSTRATUS_OPACUS;

    return GABE_CLOUD_STRATUS;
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
