#ifndef GABE_PERMISSIONS_H
#define GABE_PERMISSIONS_H
#include "convar.h"
extern ConVar sbox_spawnmenu;
extern ConVar sbox_contextmenu;
extern ConVar sbox_physgun;
extern ConVar sbox_multitool;
extern ConVar sbox_undo;
extern ConVar sbox_noclip;
extern ConVar sbox_spawning;
extern ConVar sbox_sweps;
extern ConVar sbox_sents;
extern ConVar sbox_duplication;
extern ConVar sbox_constraints;
extern ConVar sbox_adminbypass;
#ifdef CLIENT_DLL
bool GabeMenuAllowed(ConVar &permission, const char *feature, bool notify = true);
#else
class CBasePlayer;
bool GabePermissionAllowed(CBasePlayer *player, ConVar &permission, const char *feature, bool notify = true, bool commandContext = false);
#endif
#endif
