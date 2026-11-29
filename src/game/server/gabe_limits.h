#ifndef GABE_LIMITS_H
#define GABE_LIMITS_H
class CBasePlayer;
class CBaseEntity;
enum GabeLimitType { GL_PROP, GL_RAGDOLL, GL_NPC, GL_SENT, GL_VEHICLE, GL_BALLOON, GL_THRUSTER, GL_CONSTRAINT, GL_LAMP, GL_EMITTER, GL_EFFECT, GL_WEAPON, GL_COUNT };
bool GabeLimit_Check(CBasePlayer *player, GabeLimitType type);
void GabeLimit_Track(CBasePlayer *player, CBaseEntity *entity, GabeLimitType type);
GabeLimitType GabeLimit_Classify(const char *classname);
#endif
