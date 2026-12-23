#ifndef GABE_ATMOSPHERE_MATH_H
#define GABE_ATMOSPHERE_MATH_H
#include <math.h>

namespace GabeAtmosphere
{
    inline float Clamp(float x,float lo,float hi){return x<lo?lo:(x>hi?hi:x);}
    inline float Mix(float a,float b,float t){return a+(b-a)*t;}
    inline float Min(float a,float b){return a<b?a:b;}
    inline float Max(float a,float b){return a>b?a:b;}
    inline float Smooth(float x){x=Clamp(x,0,1);return x*x*(3-2*x);}

    struct Fog
    {
        float start,end,density,r,g,b;
        Fog():start(300),end(8000),density(0),r(0.65f),g(0.69f),b(0.73f){}
    };
    struct State
    {
        Fog fog;float darkness;
        State():darkness(0){}
    };

    // Each profile uses world-space Source units. Heavy wind increases
    // suspended snow and reduces visibility more than rain alone.
    inline State Target(int mode,float intensity,float cover,float mph,bool storm,
                        float exposure,float fogStrength,float darknessStrength)
    {
        State out;
        const float amount=Clamp(intensity,0,3);
        const float heavy=Smooth(amount/2.2f);
        const float active=Smooth(amount/0.35f);
        const float overcast=Smooth((cover-0.45f)/0.55f);
        out.darkness=overcast*0.075f;
        if((mode==1||mode==2||mode==3)&&amount>0)
        {
            Fog& f=out.fog;
            if(mode==2)
            {
                const float blizzard=Smooth((mph-18)/47.0f)*heavy;
                f.r=Mix(0.89f,0.78f,blizzard);f.g=Mix(0.92f,0.84f,blizzard);f.b=Mix(0.96f,0.90f,blizzard);
                f.start=Mix(250,35,heavy);
                f.end=Max(260,Mix(3900,700,heavy)*(1-0.57f*blizzard));
                f.density=(0.38f+0.58f*heavy)*active;
                out.darkness+=active*(0.075f+0.12f*heavy+0.055f*blizzard);
            }
            else
            {
                const float thunder=storm?0.75f:0.0f;
                const float severity=Max(heavy,thunder);
                f.r=Mix(0.63f,0.37f,severity);f.g=Mix(0.67f,0.43f,severity);f.b=Mix(0.72f,0.49f,severity);
                f.start=Mix(300,70,severity);
                f.end=Mix(5000,1150,severity);
                if(mode==3){f.end*=0.8f;f.b+=0.025f;}
                f.density=(0.35f+0.60f*severity)*active;
                out.darkness+=active*(0.09f+0.17f*heavy+(storm?0.105f:0.0f));
            }
        }
        exposure=Clamp(exposure,0,1);
        out.fog.density=Clamp(out.fog.density*fogStrength*exposure,0,0.98f);
        // A stronger setting brings the distant veil nearer, but never
        // creates negative distances or alters the player's clipping plane.
        if(fogStrength>1)
        {
            out.fog.start/=sqrtf(fogStrength);
            out.fog.end/=sqrtf(fogStrength);
        }
        out.fog.end=Max(out.fog.start+64,out.fog.end);
        out.darkness=Clamp(out.darkness*darknessStrength*exposure,0,0.65f);
        return out;
    }

    inline void Approach(State& current,const State& next,float dt,float seconds)
    {
        const float t=1-expf(-Clamp(dt,0,1)/Max(0.1f,seconds));
        current.fog.start=Mix(current.fog.start,next.fog.start,t);
        current.fog.end=Mix(current.fog.end,next.fog.end,t);
        current.fog.density=Mix(current.fog.density,next.fog.density,t);
        current.fog.r=Mix(current.fog.r,next.fog.r,t);
        current.fog.g=Mix(current.fog.g,next.fog.g,t);
        current.fog.b=Mix(current.fog.b,next.fog.b,t);
        current.darkness=Mix(current.darkness,next.darkness,t);
    }

    // Do not erase a map's own denser fog. Blend weather into its
    // evaluated parameters, not into the replicated fog controller.
    inline Fog Combine(const Fog& nativeFog,bool nativeEnabled,const Fog& weather)
    {
        if(!nativeEnabled)return weather;
        Fog out=nativeFog;
        const float t=Clamp(weather.density,0,1);
        out.start=Mix(nativeFog.start,Min(nativeFog.start,weather.start),t);
        out.end=Mix(nativeFog.end,Min(nativeFog.end,weather.end),t);
        out.end=Max(out.start+1,out.end);
        out.density=Max(nativeFog.density,weather.density);
        out.r=Mix(nativeFog.r,weather.r,t);out.g=Mix(nativeFog.g,weather.g,t);out.b=Mix(nativeFog.b,weather.b,t);
        return out;
    }
}
#endif
