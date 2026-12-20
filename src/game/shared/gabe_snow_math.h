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
    // A bounded fluid/solid phase model. Temperatures are Celsius; the
    // phase rate increases with distance from freezing, capped at 4x.
    inline float IceFraction(float old,float temperature,float dt,float freeze,float thaw)
    {
        float cold=Clamp(-temperature/3.0f,0.0f,4.0f);
        float warm=Clamp(temperature/3.0f,0.0f,4.0f);
        return Clamp(old+Max(0.0f,dt)*(Max(0.0f,freeze)*cold-Max(0.0f,thaw)*warm),0.0f,1.0f);
    }
    inline float SlushAmount(float old,float temperature,float dt,float snow,
        float melted,float rain,float thaw)
    {
        dt=Max(0.0f,dt);
        // Rain on existing snow and active snow melt build slush.
        float mix=Clamp(1.0f- Max(0.0f,temperature-3.0f)/7.0f,0.0f,1.0f);
        float add=Max(0.0f,melted)*0.085f+dt*Clamp(snow/8.0f,0.0f,1.0f)*Max(0.0f,rain)*0.045f;
        float loss=dt*(Max(0.0f,thaw)*Clamp(Max(temperature-2.0f,-temperature-1.0f)/4.0f,0.0f,4.0f)+0.003f);
        return Clamp(old+add*mix-loss,0.0f,1.0f);
    }
    inline float LiquidDrag(float resistance,float depth,float dt)
    {return Clamp(1.0f-Max(0.0f,resistance)*Clamp(depth,0.0f,1.0f)*Max(0.0f,dt),0.55f,1.0f);}
    inline bool InEllipse(float x,float y,float rx,float ry)
    {return rx>0.0f&&ry>0.0f&&(x*x/(rx*rx)+y*y/(ry*ry))<=1.0f;}
    inline float SurfaceDepth(float natural,float cut)
    {return Max(0.0f,natural-Max(0.0f,cut));}
}
#endif
