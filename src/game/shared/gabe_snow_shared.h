#ifndef GABE_SNOW_SHARED_H
#define GABE_SNOW_SHARED_H
#ifdef _WIN32
#pragma once
#endif
#include "tier1/convar.h"
#include "mathlib/vector.h"
#include "gabe_weather_seasons.h"
#include "gabe_weather_types.h"

// A bounded authoritative set of deformations shared by clients and server.
enum { GABE_SNOW_PAGE_STAMPS = 256, GABE_SNOW_PAGES = 2,
       GABE_SNOW_MAX_STAMPS = GABE_SNOW_PAGE_STAMPS * GABE_SNOW_PAGES };
extern ConVar gabe_snow, gabe_snow_rate, gabe_snow_maxdepth, gabe_snow_temperature;
extern ConVar gabe_snow_meltrate, gabe_snow_depth, gabe_snow_intensity;
extern ConVar gabe_snow_fallspeed, gabe_snow_windspeed, gabe_snow_winddir;
extern ConVar gabe_snow_tracks, gabe_snow_physics, gabe_snow_footsteps, gabe_snow_refill;
extern ConVar gabe_snow_melt_when_off;

extern ConVar gabe_weather_enabled;

inline bool Gabe_WeatherEnabled()
{
    return gabe_weather_enabled.GetBool();
}

extern ConVar gabe_weather_mode, gabe_weather_intensity, gabe_weather_rain_speed;
extern ConVar gabe_weather_season, gabe_weather_season_length, gabe_weather_season_shoulder_length;
extern ConVar gabe_weather_season_current, gabe_weather_season_eta;
extern ConVar gabe_weather_hail_speed, gabe_weather_hail_size, gabe_weather_gust;
extern ConVar gabe_weather_gust_period, gabe_weather_wind_physics;
enum { GABE_HAIL_MAX = 128 };
extern ConVar gabe_weather_hail_physics, gabe_weather_hail_rate;
extern ConVar gabe_weather_hail_bounce, gabe_weather_hail_force;
extern ConVar gabe_weather_puddles, gabe_weather_puddle_amount;
extern ConVar gabe_weather_puddle_rate, gabe_weather_puddle_evap, gabe_weather_puddle_depth;
// Surface state lives in one replicated controller. Ice tiles separately
// replicate their normal base-entity collision bounds for player prediction.
enum { GABE_SURFACE_MAX = 128, GABE_SURFACE_TILE = 64 };
enum GabeSurfaceKind { GABE_SURFACE_NONE=0, GABE_SURFACE_PUDDLE=1,
    GABE_SURFACE_SLUSH=2, GABE_SURFACE_PUDDLE_ICE=3, GABE_SURFACE_WATER_ICE=4 };
extern ConVar gabe_weather_cloud_render, gabe_weather_cloud_height, gabe_weather_cloud_type;
extern ConVar gabe_weather_forecast_kind, gabe_weather_forecast_cloud;
extern ConVar gabe_weather_hail_vphysics, gabe_weather_surface_physics;
extern ConVar gabe_weather_slush_amount, gabe_weather_ice_amount, gabe_weather_puddle_ice;
extern ConVar gabe_weather_freeze_rate, gabe_weather_thaw_rate, gabe_weather_slush_drag;
extern ConVar gabe_weather_puddle_drag, gabe_weather_ice_collision, gabe_weather_surface_radius;


int Gabe_WeatherMode();
bool Gabe_IsSnowing();
Vector Gabe_WeatherWind(float time);

#ifdef CLIENT_DLL
void Gabe_DrawSnowAccumulation();
void Gabe_RainImpact(const Vector &pos);
void Gabe_ResetSnowAccumulation();
bool Gabe_SnowHitsCover( const Vector &oldPos, const Vector &newPos );
#endif
#endif
