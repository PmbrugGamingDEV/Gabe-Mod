#ifndef GABE_WEATHER_ATMOSPHERE_H
#define GABE_WEATHER_ATMOSPHERE_H
#include "gabe_snow_shared.h"
#include "gabe_atmosphere_math.h"

// Included once by viewrender.cpp. Keep these settings client-local:
// the precipitation mode, intensity, cloud cover and wind are already
// replicated by Gabe-Mod's weather system.
extern ConVar gabe_weather_clouds;
extern ConVar gabe_weather_thunderstorm;
extern bool Gabe_WeatherVisualSky(const Vector& start,float& ceiling);

static ConVar gabe_weather_fog("gabe_weather_fog","1",FCVAR_ARCHIVE,
    "Render dynamic distance fog during precipitation.",true,0,true,1);
static ConVar gabe_weather_fog_strength("gabe_weather_fog_strength","1",FCVAR_ARCHIVE,
    "Weather distance fog density multiplier.",true,0,true,2);
static ConVar gabe_weather_darkness("gabe_weather_darkness","1",FCVAR_ARCHIVE,
    "Weather-driven scene darkening multiplier.",true,0,true,2);
static ConVar gabe_weather_atmosphere_transition("gabe_weather_atmosphere_transition","2.5",FCVAR_ARCHIVE,
    "Smoothing time constant in seconds when weather changes.",true,0.1f,true,20);
static ConVar gabe_weather_indoor_atmosphere("gabe_weather_indoor_atmosphere","0.12",FCVAR_ARCHIVE,
    "Fraction of weather fog and darkness retained in covered areas.",true,0,true,1);

static GabeAtmosphere::State s_gabeAtmosphere;
static float s_gabeAtmosphereTime=-1,s_gabeProbeTime=-1,s_gabeExposure=1;
static int s_gabeAtmosphereFrame=-1;

static void GabeResetAtmosphere()
{
    s_gabeAtmosphere=GabeAtmosphere::State();
    s_gabeAtmosphereTime=s_gabeProbeTime=-1;
    s_gabeExposure=1;s_gabeAtmosphereFrame=-1;
}

static void GabeUpdateAtmosphere(const Vector& eye)
{
    if(!C_BasePlayer::GetLocalPlayer() || !Gabe_WeatherEnabled())
    {
        GabeResetAtmosphere();
        s_gabeAtmosphereFrame=gpGlobals->framecount;
        return;
    }
    const float now=gpGlobals->curtime;
    if(now<s_gabeAtmosphereTime)GabeResetAtmosphere();
    if(s_gabeAtmosphereFrame==gpGlobals->framecount)return;
    s_gabeAtmosphereFrame=gpGlobals->framecount;
    // Use the real weather sky probe on a low-frequency schedule.
    // A covered camera fades toward the indoor multiplier. Nearby sky
    // samples let the effect change more gently near an open doorway.
    if(s_gabeProbeTime<0||now>=s_gabeProbeTime)
    {
        const Vector offsets[]={Vector(0,0,0),Vector(40,0,0),Vector(-40,0,0),
            Vector(0,40,0),Vector(0,-40,0)};
        float visible=0;
        for(int i=0;i<5;++i)
        {
            float ceiling;
            if(Gabe_WeatherVisualSky(eye+offsets[i],ceiling))visible+=(i==0?0.60f:0.10f);
        }
        s_gabeExposure=GabeAtmosphere::Mix(gabe_weather_indoor_atmosphere.GetFloat(),1,visible);
        s_gabeProbeTime=now+0.35f;
    }
    int mode=Gabe_WeatherMode();
    if(Gabe_IsSnowing())mode=GABE_WEATHER_SNOW;
    float intensity=mode==GABE_WEATHER_SNOW?gabe_snow_intensity.GetFloat():gabe_weather_intensity.GetFloat();
    // The legacy local precipitation preview uses separate client ConVars.
    if(mode==GABE_WEATHER_LEGACY)
    {
        static ConVarRef preview("gabe_precipitation");
        static ConVarRef previewIntensity("gabe_precipitation_intensity");
        if(preview.IsValid())mode=preview.GetInt();
        if(previewIntensity.IsValid())intensity=previewIntensity.GetFloat();
    }
    const float mph=Gabe_WeatherWind(now).Length()/17.6f;
    const GabeAtmosphere::State target=GabeAtmosphere::Target(mode,intensity,
        gabe_weather_clouds.GetFloat()*0.01f,mph,gabe_weather_thunderstorm.GetBool(),
        s_gabeExposure,gabe_weather_fog.GetBool()?gabe_weather_fog_strength.GetFloat():0,
        gabe_weather_darkness.GetFloat());
    const float dt=s_gabeAtmosphereTime<0?0.016f:now-s_gabeAtmosphereTime;
    s_gabeAtmosphereTime=now;
    GabeAtmosphere::Approach(s_gabeAtmosphere,target,dt,gabe_weather_atmosphere_transition.GetFloat());
}

static bool GabeAtmosphereApplyFog(IMatRenderContext* context,bool nativeEnabled,
    const float* nativeColor,float start,float end,float density,float scale)
{
    if(!context||!Gabe_WeatherEnabled()||!gabe_weather_fog.GetBool()||gabe_weather_fog_strength.GetFloat()<=0||
       s_gabeAtmosphere.fog.density<0.003f)return false;
    GabeAtmosphere::Fog nativeFog;
    if(nativeEnabled&&nativeColor)
    {
        nativeFog.start=start;nativeFog.end=end;nativeFog.density=density;
        nativeFog.r=nativeColor[0];nativeFog.g=nativeColor[1];nativeFog.b=nativeColor[2];
    }
    const GabeAtmosphere::Fog fog=GabeAtmosphere::Combine(nativeFog,nativeEnabled,s_gabeAtmosphere.fog);
    float color[3]={fog.r,fog.g,fog.b};
    context->FogMode(MATERIAL_FOG_LINEAR);
    context->FogColor3fv(color);
    context->FogStart(fog.start*scale);
    context->FogEnd(fog.end*scale);
    context->FogMaxDensity(fog.density);
    context->FogRadial(true);
    return true;
}
#endif
