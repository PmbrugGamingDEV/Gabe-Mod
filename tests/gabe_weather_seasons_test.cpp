// Standalone calendar/profile regression checks (no Source SDK DLL needed).
#include "../src/game/shared/gabe_weather_seasons.h"
#include <assert.h>
#include <string.h>
#include <stdio.h>

int main()
{
    GabeSeasonClock clock;
    assert(clock.Update(GABE_SEASON_CYCLE, 1500, 1000, 0));
    assert(clock.Current() == GABE_SEASON_WINTER);
    assert(clock.Remaining() == 1500);
    assert(!clock.Update(GABE_SEASON_CYCLE, 1500, 1000, 1499));
    assert(clock.Remaining() == 1);
    assert(clock.Update(GABE_SEASON_CYCLE, 1500, 1000, 1));
    assert(clock.Current() == GABE_SEASON_SPRING && clock.Remaining() == 1000);
    assert(clock.Update(GABE_SEASON_CYCLE, 1500, 1000, 1000));
    assert(clock.Current() == GABE_SEASON_SUMMER && clock.Remaining() == 1500);
    assert(clock.Update(GABE_SEASON_CYCLE, 1500, 1000, 1500));
    assert(clock.Current() == GABE_SEASON_AUTUMN && clock.Remaining() == 1000);
    assert(clock.Update(GABE_SEASON_CYCLE, 1500, 1000, 1000));
    assert(clock.Current() == GABE_SEASON_WINTER);

    assert(!clock.Update(GABE_SEASON_CYCLE, 1500, 1000, 5000 * 1000));
    assert(clock.Update(GABE_SEASON_CYCLE, 1500, 1000, 2750));
    assert(clock.Current() == GABE_SEASON_SUMMER);
    assert(clock.Remaining() == 1250);
    assert(!clock.Update(GABE_SEASON_CYCLE, 3000, 1000, 0));
    assert(clock.Remaining() == 2500);
    assert(!clock.Update(GABE_SEASON_CYCLE, 3000, 1000, 0));
    assert(clock.Remaining() == 2500);
    // A nearly complete year can wrap back to the starting season.
    assert(!clock.Update(GABE_SEASON_CYCLE, 3000, 1000, 7990));
    assert(clock.Current() == GABE_SEASON_SUMMER && clock.Remaining() == 2510);

    assert(clock.Update(GABE_SEASON_AUTUMN, 1500, 1000, 10000));
    assert(clock.Current() == GABE_SEASON_AUTUMN && clock.Remaining() == 0);
    assert(!clock.Update(GABE_SEASON_AUTUMN, 1500, 1000, 10000));
    assert(clock.Update(GABE_SEASON_CYCLE, 1500, 1000, 0));
    assert(clock.Current() == GABE_SEASON_AUTUMN && clock.Remaining() == 1000);
    assert(!clock.Update(GABE_SEASON_CYCLE, 1500, 1000, 250));
    assert(!clock.Update(GABE_SEASON_CYCLE, 1500, 2000, 0));
    assert(clock.Remaining() == 1500);
    assert(clock.Update(GABE_SEASON_CUSTOM, 1500, 1000, 10000));
    assert(clock.Current() == GABE_SEASON_CUSTOM && clock.Remaining() == 0);
    assert(clock.Update(GABE_SEASON_CYCLE, 1, 1, 0));
    assert(clock.Current() == GABE_SEASON_WINTER && clock.Remaining() == 60);
    assert(!clock.Update(GABE_SEASON_CYCLE, 100000, 100000, 0));
    assert(clock.Remaining() == 3600);

    const GabeSeasonProfile spring = Gabe_SeasonProfile(GABE_SEASON_SPRING, 0);
    const GabeSeasonProfile summer = Gabe_SeasonProfile(GABE_SEASON_SUMMER, 0);
    const GabeSeasonProfile autumn = Gabe_SeasonProfile(GABE_SEASON_AUTUMN, 0);
    const GabeSeasonProfile winter = Gabe_SeasonProfile(GABE_SEASON_WINTER, 0);
    const GabeSeasonProfile custom = Gabe_SeasonProfile(GABE_SEASON_CUSTOM, -19);
    assert(summer.temperature - summer.variation > 0);
    assert(winter.temperature < 0 && spring.temperature > winter.temperature);
    assert(summer.stormChance > winter.stormChance);
    assert(autumn.windMultiplier > summer.windMultiplier);
    assert(spring.dryAfterDry < summer.dryAfterDry);
    assert(custom.temperature == -19 && custom.variation == 8);
    assert(custom.dryAfterDry == 0.48f && custom.dryAfterWet == 0.32f);
    assert(custom.stormChance == 0.28f && custom.hailChance == 0.23f);
    assert(custom.windMultiplier == 1);
    assert(strcmp(Gabe_SeasonName(GABE_SEASON_SPRING), "Spring") == 0);
    puts("Gabe weather season calendar/profile tests passed.");
}
