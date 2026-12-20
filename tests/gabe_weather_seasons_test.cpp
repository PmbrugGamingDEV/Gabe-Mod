// Standalone calendar/profile regression checks (no Source SDK DLL needed).
#include "../src/game/shared/gabe_weather_seasons.h"
#include <assert.h>
#include <string.h>
#include <stdio.h>

int main()
{
    GabeSeasonClock clock;
    assert(clock.Update(GABE_SEASON_CYCLE, 600, 0));
    assert(clock.Current() == GABE_SEASON_WINTER);
    assert(clock.Remaining() == 600);
    assert(!clock.Update(GABE_SEASON_CYCLE, 600, 599));
    assert(clock.Remaining() == 1);
    assert(clock.Update(GABE_SEASON_CYCLE, 600, 1));
    assert(clock.Current() == GABE_SEASON_SPRING);
    assert(clock.Update(GABE_SEASON_CYCLE, 600, 600));
    assert(clock.Current() == GABE_SEASON_SUMMER);
    assert(clock.Update(GABE_SEASON_CYCLE, 600, 600));
    assert(clock.Current() == GABE_SEASON_AUTUMN);
    assert(clock.Update(GABE_SEASON_CYCLE, 600, 600));
    assert(clock.Current() == GABE_SEASON_WINTER);

    // Full years do not change the current season; time may jump many years.
    assert(!clock.Update(GABE_SEASON_CYCLE, 600, 2400 * 1000));
    assert(clock.Update(GABE_SEASON_CYCLE, 600, 1200 + 150));
    assert(clock.Current() == GABE_SEASON_SUMMER);
    assert(clock.Remaining() == 450);
    assert(!clock.Update(GABE_SEASON_CYCLE, 1200, 0)); // paused, preserve phase
    assert(clock.Remaining() == 900);
    assert(!clock.Update(GABE_SEASON_CYCLE, 1200, 0));
    assert(clock.Remaining() == 900);

    assert(clock.Update(GABE_SEASON_AUTUMN, 600, 10000));
    assert(clock.Current() == GABE_SEASON_AUTUMN);
    assert(clock.Remaining() == 0);
    assert(!clock.Update(GABE_SEASON_AUTUMN, 600, 10000));
    assert(clock.Update(GABE_SEASON_CYCLE, 600, 0));
    assert(clock.Current() == GABE_SEASON_AUTUMN);
    assert(clock.Remaining() == 600);
    assert(clock.Update(GABE_SEASON_CUSTOM, 600, 10000));
    assert(clock.Current() == GABE_SEASON_CUSTOM);
    assert(clock.Remaining() == 0);
    assert(clock.Update(GABE_SEASON_CYCLE, 1, 0));
    assert(clock.Current() == GABE_SEASON_WINTER);
    assert(clock.Remaining() == 60);
    assert(!clock.Update(GABE_SEASON_CYCLE, 100000, 0));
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
