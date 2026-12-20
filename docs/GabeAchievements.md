# Gabe Mod achievements (v1)

The HL2MP client uses Source's existing achievement manager and the Gabe notification HUD. Rebuild **both** client and server DLLs before joining a server using this version. There are no Steamworks achievement definitions or Steam stat writes.

Open the developer console and enter `gabe_achievements_list` to see all ten achievements, their current progress, and unlock state. Progress saves to the client's `mod_hl2mp/cfg/gabe_achievements.txt` at unlock, every 30 seconds when dirty, and on map shutdown/normal game exit. This is per local game installation, not a Steam account or a server leaderboard. A modified server or local save file is not a trusted proof of achievement.

| ID | Achievement | Server credit |
| --- | --- | --- |
| 1000 | First Creation | First new sandbox prop tracked by the prop-limit system or launched by the prop launcher |
| 1001 | Prop Collector | 100 of the same prop-spawn actions |
| 1002 | Defying Gravity | Successfully attach the physgun to a physics prop |
| 1003 | Getting Handy | Dispatch a permitted multitool action or begin a valid scaling gesture |
| 1004 | Demolition Expert | 25 actual breakable-prop destructions attributed to the player (not undo/removal) |
| 1005 | First Blood | Kill a hostile Source AI NPC (hostility checked before death cleanup) |
| 1006 | Unstoppable | Kill 100 Source AI NPCs; player kills do not count |
| 1007 | Photographer | Camera weapon requests a screenshot; server cannot confirm the file was written |
| 1008 | Let It Snow | Authorized player uses `gabe_snow_set` to transition weather from non-snowing to snowing |
| 1009 | Just Getting Started | 3600 seconds of active server play, excluding spectators and pause |

The snow achievement is awarded only to an identified player who activates the weather using the admin command. Unattributed dedicated-console/RCON changes and merely joining a snowy map do not grant it. The NPC counter uses the Source AI NPC death hook; custom NextBots that do not go through that hook are not counted.

## Manual verification checklist

Use a fresh local save (back up any existing progress before removing the file), a listen server, and then a dedicated server with two distinct player installations.

1. Spawn one normal physics prop. First Creation should unlock once, Prop Collector should show 1/100. Spawn 99 more (the default prop limit allows this); verify 100/100 and the second toast.
2. Grab an existing physics prop using the physgun, then repeatedly release/grab; verify one Defying Gravity toast.
3. Use a permitted multitool action, including testing scale with a fresh save. A blocked action should not grant Getting Handy.
4. Break 25 breakable crates/barrels using player damage, with undo/removal as a negative control.
5. Kill an enemy NPC, then other NPCs until 100; check both kill achievements. Killing a player should not add NPC progress.
6. Fire the camera weapon and check the screenshot and Photographer toast.
7. With weather clear, use `gabe_snow_set gabe_weather_mode 2` as the listen-server host, then verify Let It Snow. Clear with `gabe_snow_set gabe_weather_mode 0` first if needed. A non-admin should be denied. An already snowy map should not award progress automatically.
8. Check playtime advances for a teamless sandbox player, does not advance while spectating or paused, and does not transfer a disconnected player's partial second to a replacement player. Verify the one-hour unlock.
9. Restart the game and verify partial progress and completed achievements persist and do not replay unlock notifications.
10. On a two-player server, repeat each action as player A; player B's counters must not change except for their own playtime. Repeat as player B.

IDs 1000-1009 are reserved for Gabe's HL2MP achievement list; the Orange Box SDK's shared achievement IDs end at 150 and its HL2/TF game-specific managers are not linked into this client project.
