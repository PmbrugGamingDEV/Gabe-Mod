#include "cbase.h"
#include "gabe_achievements.h"
#include "gabe_permissions.h"
#include "player.h"
#include "igamesystem.h"
#include "gabe_limits.h"
#include "tier0/memdbgon.h"

// -1 = unlimited; 0 = disabled. Server authoritative.
#define LIMIT(var, value) static ConVar var(#var, value, FCVAR_ARCHIVE | FCVAR_NOTIFY, "Per-player sandbox limit (-1 unlimited).", true, -1, false, 0)
LIMIT(sbox_maxprops, "200");
LIMIT(sbox_maxragdolls, "20");
LIMIT(sbox_maxnpcs, "30");
LIMIT(sbox_maxsents, "50");
LIMIT(sbox_maxvehicles, "10");
LIMIT(sbox_maxballoons, "50");
LIMIT(sbox_maxthrusters, "30");
LIMIT(sbox_maxconstraints, "200");
LIMIT(sbox_maxlamps, "10");
LIMIT(sbox_maxemitters, "20");
LIMIT(sbox_maxeffects, "50");
LIMIT(sbox_maxweapons, "50");
#undef LIMIT
static ConVar *g_limits[GL_COUNT] = { &sbox_maxprops, &sbox_maxragdolls, &sbox_maxnpcs, &sbox_maxsents, &sbox_maxvehicles, &sbox_maxballoons, &sbox_maxthrusters, &sbox_maxconstraints, &sbox_maxlamps, &sbox_maxemitters, &sbox_maxeffects, &sbox_maxweapons };
static const char *g_names[GL_COUNT] = { "Prop", "Ragdoll", "NPC", "Scripted entity", "Vehicle", "Balloon", "Thruster", "Constraint", "Lamp", "Emitter", "Effect", "Weapon/item" };
struct LimitEntry { EHANDLE player; EHANDLE entity; GabeLimitType type; };
struct LimitNotice { EHANDLE player; GabeLimitType type; float next; };
static CUtlVector<LimitEntry> g_entries;
static CUtlVector<LimitNotice> g_notices;
static void Prune()
{
    for (int i = g_entries.Count()-1; i >= 0; --i)
    {
        CBaseEntity *e = g_entries[i].entity.Get();
        if (!g_entries[i].player.Get() || !e || e->IsMarkedForDeletion()) g_entries.FastRemove(i);
    }
    for (int i = g_notices.Count()-1; i >= 0; --i)
        if (!g_notices[i].player.Get()) g_notices.FastRemove(i);
}
static void NotifyLimit(CBasePlayer *player, GabeLimitType type, int max)
{
    int i;
    for (i = 0; i < g_notices.Count(); ++i)
        if (g_notices[i].player.Get() == player && g_notices[i].type == type) break;
    if (i == g_notices.Count()) { LimitNotice n; n.player = player; n.type = type; n.next = 0; g_notices.AddToTail(n); }
    if (gpGlobals->curtime < g_notices[i].next) return;
    g_notices[i].next = gpGlobals->curtime + 1.0f;
    char cmd[160];
    Q_snprintf(cmd, sizeof(cmd), "gabe_notify \"%s limit reached! (%d)\" 2 5\n", g_names[type], max);
    engine->ClientCommand(player->edict(), cmd);
}
bool GabeLimit_Check(CBasePlayer *player, GabeLimitType type)
{
    if (type == GL_CONSTRAINT) { if (!GabePermissionAllowed(player, sbox_constraints, "Constraints")) return false; }
    else { if (!GabePermissionAllowed(player, sbox_spawning, "Entity spawning")) return false; }

    if (!player || type < 0 || type >= GL_COUNT) return false;
    Prune();
    int max = g_limits[type]->GetInt();
    if (max < 0) return true;
    int count = 0;
    for (int i = 0; i < g_entries.Count(); ++i)
        if (g_entries[i].player.Get() == player && g_entries[i].type == type) ++count;
    if (count < max) return true;
    NotifyLimit(player, type, max);
    return false;
}
void GabeLimit_Track(CBasePlayer *player, CBaseEntity *entity, GabeLimitType type)
{
    if (!player || !entity || entity->IsMarkedForDeletion() || type < 0 || type >= GL_COUNT) return;
    Prune();
    for (int i = 0; i < g_entries.Count(); ++i) if (g_entries[i].entity.Get() == entity) return;
    LimitEntry e; e.player = player; e.entity = entity; e.type = type; g_entries.AddToTail(e);
    if (type == GL_PROP)
    {
        GabeAchievementProgress(player, GABE_SPAWN_FIRST_PROP);
        GabeAchievementProgress(player, GABE_SPAWN_100_PROPS);
    }
}
GabeLimitType GabeLimit_Classify(const char *c)
{
    if (!c) return GL_SENT;
    if (!Q_strnicmp(c,"prop_vehicle",12)) return GL_VEHICLE;
    if (!Q_stricmp(c,"prop_ragdoll")) return GL_RAGDOLL;
    if (!Q_strnicmp(c,"npc_",4) || !Q_stricmp(c,"combine_mine")) return GL_NPC;
    if (!Q_strnicmp(c,"prop_physics",12)) return GL_PROP;
    if (!Q_strnicmp(c,"weapon_",7) || !Q_strnicmp(c,"item_",5)) return GL_WEAPON;
    if (!Q_stricmp(c,"tool_balloon")) return GL_BALLOON;
    if (!Q_stricmp(c,"tool_thruster")) return GL_THRUSTER;
    if (!Q_stricmp(c,"point_spotlight") || !Q_stricmp(c,"l_watermelon")) return GL_LAMP;
    if (!Q_stricmp(c,"env_spark")) return GL_EMITTER;
    return GL_SENT;
}
class CGabeLimitSystem : public CAutoGameSystem
{
public:
    CGabeLimitSystem() : CAutoGameSystem("GabeLimitSystem") {}
    void LevelInitPreEntity() { g_entries.RemoveAll(); g_notices.RemoveAll(); }
    void LevelShutdownPostEntity() { g_entries.RemoveAll(); g_notices.RemoveAll(); }
};
static CGabeLimitSystem g_limitSystem;
