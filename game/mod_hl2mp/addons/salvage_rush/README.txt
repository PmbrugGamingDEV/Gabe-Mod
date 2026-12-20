SALVAGE RUSH 1.0
An original playable Gabe-Mod sandbox addon (Source SDK Base 2013 MP).
Requires Gabe-Mod's V1/V1.1 addon loader with working server-side Squirrel VScript.

INSTALL
1. Extract the salvage_rush folder into:
   C:\GabeMod\game\mod_hl2mp\addons\
2. Restart Gabe-Mod, open its addon manager, and ensure Salvage Rush is enabled.
3. Set gabe_addons_server_scripts 1 in the server console before loading a map.
   Use gabe_addons_list_server to check the server's addon list.
4. Load an existing map with an open, fairly flat space and join a team/spawn.
   A round begins automatically once a safe depot location is found.
5. To disable, disable the addon in the manager and restart/reload as required
   by your addon loader. No DLL changes are part of this addon.

HOW TO PLAY
Use your physics gun or gravity gun to move supply crates to the blue barrel.
Green crates earn 1 point, gold crates earn 3. Up to eight crates spawn at a
time; replacements appear as crates are delivered or destroyed.
A delivery is credited to the closest living player within 240 Source units
of the depot when a crate enters its 112-unit collection radius. This is a
proximity-based scoring rule, not a hook into the physics gun's owner.
Rounds last 120 seconds, with a 12-second break. The server announces remaining
time, the leader, and winners. Solo play works as a score challenge.
The mode removes its own crates and barrel at round end/unload. It will wait
for players or safe space if there is none. Use an outdoor, open map to begin.

OPTIONAL ORIGINAL MAP: SALVAGE YARD
A Hammer VMF and original schematic thumbnail are provided. No precompiled BSP
is included. The challenge itself works without this optional map.
Open map_source\gabe_salvage_yard.vmf in Hammer configured for Gabe-Mod,
or edit the SDK_BIN and GAME paths in map_source\compile_yard.bat and run it.
The batch file runs VBSP, VVIS and VRAD and copies the finished BSP into maps.
Restart the game to refresh the map list. The addon map catalog will list
gabe_salvage_yard (author: Gabe-Mod Addons) once the BSP is present.
The map uses stock mounted Source materials, and the mode uses stock HL2 props.
Only original script, map geometry and generated thumbnail art are bundled.

CUSTOMIZATION
Edit scripts\vscripts\gabe_addons\salvage_rush\server.nut.
The cfg table controls rounds, crate cap, spawn rate and collection distances.
Restart/reload the map for changes to take effect.
Designed against Gabe-Mod's server VScript bindings and addon callback contract;
not playtested in the Windows engine in this environment.
