GMOD9 EXTENDED MAPS - Gabe-Mod addon conversion
================================================
Source: user-supplied GMOD9 Extended Maps archive.
This package reorganizes the existing BSP files without changing or recompiling them.
The addon manifest version is the conversion version, not the original pack version.
Credits are retained from the supplied level catalog; original authorship has not
been independently verified. No claim is made to authorship of the supplied maps.

INSTALL
1. Close Gabe-Mod.
2. Extract the gmod9_extended_maps folder into:
   C:\GabeMod\game\mod_hl2mp\addons\
3. Launch Gabe-Mod and open gabemod_modmanager. The pack defaults to enabled.
4. Open the New Game dialog. Find the maps in Addon maps.
   A full game restart is required after changing addon enable/disable status.
   This is a content-only addon. No VScript commands or new DLL builds are needed
   if the addon system and addon-aware map browser are already installed.

NOTES
- All 14 original BSPs are included byte-for-byte.
- Entries for maps absent from the supplied archive have been omitted, so the pack
  does not claim unrelated stock maps.
- BSP headers are version 19 or 20. Actual playability, multiplayer spawn support
  and missing textures/models on Source SDK 2013 MP have not been tested.
- The archive has no separate map-thumbnail VMT/VTF files. Supported legacy
  thumbnail references are retained, but previews only appear if those materials
  are already mounted; otherwise the browser uses its standard fallback.
- The Peach's Castle legacy thumbnail reference contains an apostrophe, which the
  addon loader rejects. That reference was omitted; the map itself is unchanged.
- The manager icon is newly generated original artwork.
- Old maps may require content from their original games/mods. No external game
  assets were added. If a stock map or another addon has the same BSP name, the
  V1.1 loader gives priority to the already mounted map.
- The supplied map-selection screenshot was not included, since it is not needed
  at runtime.

MAPS
dm_peachs_castle.bsp — Peach's Castle | Garry Newman
gm_bigcity.bsp — GM_Bigcity | Garry Newman
phys_house.bsp — Destructible house | Garry Newman
gm_SouthPark.bsp — Southpark | Garry Newman
freespace06_v2-1.bsp — Freespace | Garry Newman
gm_construct_v1.bsp — GM_Construct V1 | Garry Newman
gm_construct_v2.bsp — GM_Construct V2 | Garry Newman
gm_construct_v3.bsp — GM_Construct V3 | Garry Newman
gm_construct_v4.bsp — GM_Construct V4 | Garry Newman
gm_construct_v5.bsp — GM_Construct V5 | Garry Newman
gm_construct_v6.bsp — GM_Construct V6 | Garry Newman
gm_construct_v7.bsp — GM_Construct V7 | Garry Newman
gm_construct_v8.bsp — GM_Construct V8 | Garry Newman
gm_construct_extended_bunker.bsp — GM_Construct Extended | Garry Newman
