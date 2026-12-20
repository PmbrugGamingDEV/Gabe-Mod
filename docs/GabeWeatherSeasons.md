# Dynamic weather seasons

Automatic weather now uses a seasonal climate. The server chooses forecasts
using seasonal temperatures, precipitation, storm, hail and wind probabilities.
The existing snow, melting, puddle, ice, wind, cloud and lightning systems consume
the resulting weather as before.

| Season | Baseline Celsius | Forecast tendencies |
| --- | ---: | --- |
| Spring (0) | 9 | Frequent showers, occasional late snow and storms |
| Summer (1) | 26 | Warm, more clear spells, stronger storm/hail tendency when wet |
| Autumn (2) | 10 | Cool, wet and windier |
| Winter (3) | -7 | Mostly freezing, snow in wet phases, rare storms |
| Custom (-1) | Configurable | Original automatic-weather probabilities |

## Controls

Open `gabe_weather_menu` and use the Seasons and climate controls, then Apply.
Open `gabe_weather_report` to see the current season and next season countdown.
Server console examples (or use `gabe_snow_set <name> <value>` as the host/admin):

    gabe_weather_auto 1
    gabe_weather_season 1
    gabe_weather_season 4
    gabe_weather_season_length 600
    gabe_weather_timescale 1

Mode 4 (default) cycles Winter -> Spring -> Summer -> Autumn -> Winter,
starting in winter on a fresh server process. Each season lasts 600 simulated
seconds by default (a 40-minute year at timescale 1). The configurable range is
60–3600 seconds per season. Switching from a fixed season to cycling starts a
full season in that season. The season clock spans map changes within the same
running server, not full process restarts. It pauses in manual weather mode.
The existing weather timescale affects both the forecast and season clock.

A fixed or newly entered season changes the forecast rather than teleporting to
different weather. Each rollover schedules a new weather phase; existing surface
conditions melt/freeze/evaporate under the usual simulation. Selecting -1 uses
the original climate with `gabe_weather_season_temperature` as the baseline.
The weather weapon and manual weather controls retain their existing behavior.
Season choice does not recolor foliage, change daylight, or modify maps.

## Verification

Standalone calendar/profile checks:

    g++ -std=c++03 -Wall -Wextra -pedantic tests/gabe_weather_seasons_test.cpp -o /tmp/gabe_seasons_test
    /tmp/gabe_seasons_test

After rebuilding both client and server DLLs, test a listen server and remote
client: set a 60-second season length, observe the countdown and seasonal
forecast changes, turn automatic weather off and on, select a fixed season,
then change maps. Both players should see the same season and ETA; manual
weather should not be overridden until automatic weather is enabled again.
