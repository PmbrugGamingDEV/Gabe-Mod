#ifndef GABE_SNOW_MATH_H
#define GABE_SNOW_MATH_H
// No engine dependencies; safe for separate regression tests.
namespace GabeSnowMath
{
    inline float Max(float a,float b){return a>b?a:b;}
    inline float Min(float a,float b){return a<b?a:b;}
    inline float Clamp(float v,float lo,float hi){return Max(lo,Min(v,hi));}
    inline float RemainingCut(float original,float refill,float atCreation)
    {return Max(0.0f,original-Max(0.0f,refill-atCreation));}
    inline float Weight(float u,float v)
    {
        float r2=u*u+v*v;
        if(r2>=1.0f)return 0.0f;
        float w=Clamp((1.0f-r2)*2.2f,0.0f,1.0f);
        return w*w*(3.0f-2.0f*w);
    }
    // Bounded, server-authoritative standing-water saturation.
    inline float PuddleAmount(float water,float dt,bool enabled,bool raining,
        float intensity,float rainRate,float evaporation,float meltedSnow)
    {
        if(!enabled)return 0.0f;
        dt=Max(0.0f,dt);
        water+=raining&&intensity>0.0f ? dt*Max(0.0f,rainRate)*intensity :
                                       -dt*Max(0.0f,evaporation);
        return Clamp(water+Max(0.0f,meltedSnow)*0.035f,0.0f,1.0f);
    }
    inline float HailImpulse(float inwardSpeed,float radius,float bounce,float force)
    {
        return Clamp(Max(0.0f,inwardSpeed)*(1.0f+bounce)*radius*radius*radius*
            0.035f*force,0.0f,1200.0f);
    }
    inline float SurfaceDepth(float natural,float cut)
    {return Max(0.0f,natural-Max(0.0f,cut));}
}
#endif
