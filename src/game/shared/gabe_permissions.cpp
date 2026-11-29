#include "cbase.h"
#include "gabe_permissions.h"
#ifndef CLIENT_DLL
#include "player.h"
#include "util.h"
#endif
#include "tier0/memdbgon.h"

ConVar sbox_spawnmenu("sbox_spawnmenu", "1", FCVAR_REPLICATED, "Spawn menu: 1=enabled, 0=disabled", true, 0.0f, true, 1.0f);
ConVar sbox_contextmenu("sbox_contextmenu", "1", FCVAR_REPLICATED, "Context menu: 1=enabled, 0=disabled", true, 0.0f, true, 1.0f);
ConVar sbox_physgun("sbox_physgun", "1", FCVAR_REPLICATED, "Physics gun: 1=enabled, 0=disabled", true, 0.0f, true, 1.0f);
ConVar sbox_multitool("sbox_multitool", "1", FCVAR_REPLICATED, "Multitool: 1=enabled, 0=disabled", true, 0.0f, true, 1.0f);
ConVar sbox_undo("sbox_undo", "1", FCVAR_REPLICATED, "Undo: 1=enabled, 0=disabled", true, 0.0f, true, 1.0f);
ConVar sbox_noclip("sbox_noclip", "1", FCVAR_REPLICATED, "Noclip: 1=enabled, 0=disabled", true, 0.0f, true, 1.0f);
ConVar sbox_spawning("sbox_spawning", "1", FCVAR_REPLICATED, "Entity spawning: 1=enabled, 0=disabled", true, 0.0f, true, 1.0f);
ConVar sbox_sweps("sbox_sweps", "1", FCVAR_REPLICATED, "Scripted weapons: 1=enabled, 0=disabled", true, 0.0f, true, 1.0f);
ConVar sbox_sents("sbox_sents", "1", FCVAR_REPLICATED, "Scripted entities: 1=enabled, 0=disabled", true, 0.0f, true, 1.0f);
ConVar sbox_duplication("sbox_duplication", "1", FCVAR_REPLICATED, "Duplication: 1=enabled, 0=disabled", true, 0.0f, true, 1.0f);
ConVar sbox_constraints("sbox_constraints", "1", FCVAR_REPLICATED, "Constraints: 1=enabled, 0=disabled", true, 0.0f, true, 1.0f);
ConVar sbox_adminbypass("sbox_adminbypass", "0", FCVAR_REPLICATED, "Administrator bypass (server actions): allow administrator bypass for server actions", true, 0.0f, true, 1.0f);

#ifdef CLIENT_DLL
bool GabeMenuAllowed(ConVar &permission, const char *feature, bool notify)
{
    if (permission.GetBool()) return true;
    if (notify && engine->IsInGame())
    {
        char cmd[256];
        Q_snprintf(cmd, sizeof(cmd), "gabe_notify \"%s is disabled on this server!\" 2 4\n", feature);
        engine->ClientCmd_Unrestricted(cmd);
    }
    return false;
}
#else
bool GabePermissionAllowed(CBasePlayer *player, ConVar &permission, const char *feature, bool notify, bool commandContext)
{
    if (!player) return false;
    if (permission.GetBool()) return true;
    // Command admin checks must only run inside actual player console commands.
    if (sbox_adminbypass.GetBool() &&
        ((!engine->IsDedicatedServer() && player->entindex() == 1) ||
         (commandContext && UTIL_GetCommandClient() == player && UTIL_IsCommandIssuedByServerAdmin()))) return true;
    if (notify && player->edict())
    {
        // Throttle per player across disabled features; no network schema changes.
        static EHANDLE owners[MAX_PLAYERS + 1];
        static float next[MAX_PLAYERS + 1];
        const int i = player->entindex();
        if (i > 0 && i <= MAX_PLAYERS)
        {
            const float now = gpGlobals->realtime;
            if (owners[i].Get() == player && now < next[i] && next[i] - now <= 1.0f) return false;
            owners[i] = player; next[i] = now + 1.0f;
        }
        char cmd[256];
        Q_snprintf(cmd, sizeof(cmd), "gabe_notify \"%s is disabled on this server!\" 2 4\n", feature);
        engine->ClientCommand(player->edict(), cmd);
    }
    return false;
}
#endif
