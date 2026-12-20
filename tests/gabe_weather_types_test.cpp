#include "../src/game/shared/gabe_weather_types.h"
#include <assert.h>
#include <string.h>
#include <stdio.h>
int main()
{
    assert(Gabe_WeatherKind(GABE_WEATHER_CLEAR,false,0,2,5)==GABE_KIND_CLEAR);
    assert(Gabe_WeatherKind(GABE_WEATHER_CLEAR,false,0,50,5)==GABE_KIND_PARTLY_CLOUDY);
    assert(Gabe_WeatherKind(GABE_WEATHER_CLEAR,false,0,90,5)==GABE_KIND_OVERCAST);
    assert(Gabe_WeatherKind(GABE_WEATHER_CLEAR,false,0,50,80)==GABE_KIND_WINDSTORM);
    assert(Gabe_WeatherKind(GABE_WEATHER_RAIN,false,.3f,75,5)==GABE_KIND_DRIZZLE);
    assert(Gabe_WeatherKind(GABE_WEATHER_RAIN,false,1,64,5)==GABE_KIND_SHOWERS);
    assert(Gabe_WeatherKind(GABE_WEATHER_RAIN,false,1,90,5)==GABE_KIND_RAIN);
    assert(Gabe_WeatherKind(GABE_WEATHER_RAIN,false,3,90,5)==GABE_KIND_DOWNPOUR);
    assert(Gabe_WeatherKind(GABE_WEATHER_RAIN,true,3,90,5)==GABE_KIND_THUNDERSTORM);
    assert(Gabe_WeatherKind(GABE_WEATHER_SNOW,false,.3f,65,5)==GABE_KIND_FLURRIES);
    assert(Gabe_WeatherKind(GABE_WEATHER_SNOW,false,1,90,5)==GABE_KIND_SNOW);
    assert(Gabe_WeatherKind(GABE_WEATHER_SNOW,false,3,90,5)==GABE_KIND_HEAVY_SNOW);
    assert(Gabe_WeatherKind(GABE_WEATHER_SNOW,false,3,90,80)==GABE_KIND_BLIZZARD);
    assert(Gabe_WeatherKind(GABE_WEATHER_HAIL,false,1,90,5)==GABE_KIND_HAIL);
    assert(Gabe_WeatherKind(GABE_WEATHER_HAIL,true,3,90,5)==GABE_KIND_HAILSTORM);
    assert(Gabe_ChooseCloud(GABE_WEATHER_CLEAR,false,5,0,40)==GABE_CLOUD_CIRRUS);
    assert(Gabe_ChooseCloud(GABE_WEATHER_CLEAR,false,25,0,40)==GABE_CLOUD_CUMULUS);
    assert(Gabe_ChooseCloud(GABE_WEATHER_CLEAR,false,45,0,40)==GABE_CLOUD_ALTOCUMULUS);
    assert(Gabe_ChooseCloud(GABE_WEATHER_CLEAR,false,65,0,40)==GABE_CLOUD_STRATOCUMULUS);
    assert(Gabe_ChooseCloud(GABE_WEATHER_CLEAR,false,95,0,40)==GABE_CLOUD_STRATUS);
    assert(Gabe_ChooseCloud(GABE_WEATHER_RAIN,false,95,2,90)==GABE_CLOUD_NIMBOSTRATUS);
    assert(Gabe_ChooseCloud(GABE_WEATHER_RAIN,true,95,2,90)==GABE_CLOUD_CUMULONIMBUS);
    for(int i=0;i<GABE_CLOUD_COUNT;++i)
    {
        const GabeCloudProfile &p=Gabe_CloudProfile(i);
        assert(p.tile>0 && p.width>0 && p.height>0 && p.opacity>0);
        for(int j=i+1;j<GABE_CLOUD_COUNT;++j)
            assert(strcmp(p.name,Gabe_CloudProfile(j).name)!=0);
    }
    for(int i=0;i<GABE_KIND_COUNT;++i)assert(strcmp(Gabe_WeatherKindName(i),"Unknown")!=0);
    puts("Gabe weather classification and cloud profile tests passed.");
}
