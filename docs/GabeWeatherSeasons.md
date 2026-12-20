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
    gabe_weather_season_length 1500
    gabe_weather_season_shoulder_length 1000
    gabe_weather_timescale 1

Mode 4 (default) cycles Winter -> Spring -> Summer -> Autumn -> Winter,
starting in winter on a fresh server process. Winter and summer last 1500 simulated seconds each (25 minutes); spring
and autumn last 1000 seconds each (16 minutes 40 seconds). A complete cycle
is 5000 seconds (83 minutes 20 seconds at timescale 1). Both settings accept
60–3600 seconds. Existing archived season-length overrides can be reset with
the console values above. Switching from a fixed season to cycling starts a
full season in that season. The season clock spans map changes within the same
running server, not full process restarts. It pauses in manual weather mode.
The existing weather timescale affects both the forecast and season clock.

A fixed or newly entered season changes the forecast rather than teleporting to
different weather. Each rollover schedules a new weather phase; existing surface
conditions melt/freeze/evaporate under the usual simulation. Selecting -1 uses
the original climate with `gabe_weather_season_temperature` as the baseline.
The weather weapon and manual weather controls retain their existing behavior.
Season choice does not recolor foliage, change daylight, or modify maps.

## Expanded weather and clouds

Fifteen weather conditions are reported: clear, partly cloudy, overcast,
windstorm, drizzle, rain showers, rain, downpour, thunderstorm, flurries,
snow, heavy snow, blizzard, hail and hailstorm. The automatic director
generates the new light, heavy, scattered and windy weather regimes.
The weather weapon cycles through all fifteen presets, preserving the
original eight preset positions. These regimes use the existing four
precipitation IDs (clear/rain/snow/hail), intensity, wind, temperature and
cloud coverage so existing physics and achievements remain compatible.

The cloud renderer supports seven procedural deck profiles using the existing
cloud material. Each varies footprint shape, height, layer spacing, tint,
opacity and drift. It smoothly blends profile parameters and maintains
the existing geometry budget; these are stylized cloud decks, not volumetric
clouds or replacement skyboxes. The automatic selector uses current weather.
The live report also displays the next forecast's detailed condition and cloud type.

    gabe_weather_cloud_type -1

| Cloud type | ID |
| --- | ---: |
| Automatic | -1 |
| Cirrus (thin streaks) | 0 |
| Cumulus (isolated puffs) | 1 |
| Altocumulus (small patches) | 2 |
| Stratocumulus (spread-out patches) | 3 |
| Stratus (low flat deck) | 4 |
| Nimbostratus (dark precipitation deck) | 5 |
| Cumulonimbus (deep dark storm layers) | 6 |

A manual cloud-type override changes the visual deck only and does not
force precipitation or disable seasonal weather. Return to -1 to resume
automatic cloud selection. Set cloud coverage above zero to see the deck.
Manual coverage is still replaced by the weather director when auto is on.

## Verification

Standalone calendar/profile checks:

    g++ -std=c++03 -Wall -Wextra -pedantic tests/gabe_weather_seasons_test.cpp -o /tmp/gabe_seasons_test
    /tmp/gabe_seasons_test
    g++ -std=c++03 -Wall -Wextra -pedantic tests/gabe_weather_types_test.cpp -o /tmp/gabe_types_test
    /tmp/gabe_types_test

After rebuilding both client and server DLLs, test a listen server and remote
client: set both season lengths to 60 seconds, observe the countdown and seasonal
forecast changes, turn automatic weather off and on, select a fixed season,
then change maps. Both players should see the same season and ETA; manual
weather should not be overridden until automatic weather is enabled again.
Cycle all seven cloud overrides with visible sky, test the weather weapon
presets, and confirm the remote client reports the same conditions.
