#ifndef GABE_NEXTBOT_H
#define GABE_NEXTBOT_H
#include "gabe_nextbot_def.h"
class CBasePlayer;
class CBaseEntity;
bool GabeNextBotTool(CBasePlayer *player, CBaseEntity *target, GabeNextBotProperty property, float value, bool reset);
#endif
