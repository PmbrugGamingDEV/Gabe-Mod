// Gabe Mod's local achievements. IDs are stable save-file identifiers.
#ifndef GABE_ACHIEVEMENTS_H
#define GABE_ACHIEVEMENTS_H

// Internal ID, numeric ID, title, description, goal.
#define GABE_ACHIEVEMENT_LIST(X) \
    X(GABE_SPAWN_FIRST_PROP, 1000, "First Creation", "Spawn your first prop.", 1) \
    X(GABE_SPAWN_100_PROPS, 1001, "Prop Collector", "Spawn 100 props.", 100) \
    X(GABE_USE_PHYSGUN, 1002, "Defying Gravity", "Pick up a prop with the physics gun.", 1) \
    X(GABE_USE_MULTITOOL, 1003, "Getting Handy", "Use the multitool for the first time.", 1) \
    X(GABE_DESTROY_25_PROPS, 1004, "Demolition Expert", "Destroy 25 props.", 25) \
    X(GABE_KILL_FIRST_NPC, 1005, "First Blood", "Kill your first hostile NPC.", 1) \
    X(GABE_KILL_100_NPCS, 1006, "Unstoppable", "Kill 100 NPCs.", 100) \
    X(GABE_TAKE_PHOTO, 1007, "Photographer", "Take your first photograph.", 1) \
    X(GABE_ENABLE_SNOW, 1008, "Let It Snow", "Activate snowfall for the first time.", 1) \
    X(GABE_PLAY_1_HOUR, 1009, "Just Getting Started", "Play Gabe Mod for one hour.", 3600)

enum GabeAchievementID
{
#define GABE_DECLARE_ID(id, number, title, description, goal) id = number,
    GABE_ACHIEVEMENT_LIST(GABE_DECLARE_ID)
#undef GABE_DECLARE_ID
};

#if defined(HL2MP) && defined(CLIENT_DLL)
void GabeAchievementNotify(const char *title);
#elif defined(HL2MP)
class CBasePlayer;
void GabeAchievementProgress(CBasePlayer *player, GabeAchievementID id);
#endif
#endif
