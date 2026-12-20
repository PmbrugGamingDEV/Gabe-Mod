#ifndef GABE_SNOW_SHARED_H
#define GABE_SNOW_SHARED_H
#ifdef _WIN32
#pragma once
#endif
#include "tier1/convar.h"
#include "mathlib/vector.h"

// A bounded authoritative set of deformations shared by clients and server.
enum { GABE_SNOW_PAGE_STAMPS = 256, GABE_SNOW_PAGES = 2,
       GABE_SNOW_MAX_STAMPS = GABE_SNOW_PAGE_STAMPS * GABE_SNOW_PAGES };
extern ConVar gabe_snow, gabe_snow_rate, gabe_snow_maxdepth, gabe_snow_temperature;
extern ConVar gabe_snow_meltrate, gabe_snow_depth, gabe_snow_intensity;
extern ConVar gabe_snow_fallspeed, gabe_snow_windspeed, gabe_snow_winddir;
extern ConVar gabe_snow_tracks, gabe_snow_physics, gabe_snow_footsteps, gabe_snow_refill;
extern ConVar gabe_snow_melt_when_off;

enum GabeWeatherMode { GABE_WEATHER_LEGACY=-1, GABE_WEATHER_CLEAR=0, GABE_WEATHER_RAIN=1, GABE_WEATHER_SNOW=2, GABE_WEATHER_HAIL=3 };
extern ConVar gabe_weather_mode, gabe_weather_intensity, gabe_weather_rain_speed;
extern ConVar gabe_weather_hail_speed, gabe_weather_hail_size, gabe_weather_gust;
extern ConVar gabe_weather_gust_period, gabe_weather_wind_physics;
enum { GABE_HAIL_MAX = 128 };
extern ConVar gabe_weather_hail_physics, gabe_weather_hail_rate;
extern ConVar gabe_weather_hail_bounce, gabe_weather_hail_force;
extern ConVar gabe_weather_puddles, gabe_weather_puddle_amount;
extern ConVar gabe_weather_puddle_rate, gabe_weather_puddle_evap, gabe_weather_puddle_depth;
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
