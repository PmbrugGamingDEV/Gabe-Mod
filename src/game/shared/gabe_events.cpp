// Replacement for your existing holiday implementation, not an extra copy.
// Compile this implementation in BOTH client and server DLLs.
// Keep your GABE_SHARED.H, including its GabeHoliday enum, unchanged.
#include "cbase.h"
#include "GABE_SHARED.H"
#include <time.h>
#ifndef CLIENT_DLL
#include "util.h"
#endif
#include "tier0/memdbgon.h"

// All enum numbers retain their original meanings; 12 explicitly forces none.
ConVar gabe_forceholiday("gabe_forceholiday", "0", FCVAR_REPLICATED | FCVAR_NOTIFY,
    "0 automatic, 1 New Year, 2 Valentine, 3 St Patrick, 4 Easter, 5 Memorial, 6 July 4, 7 Labor, 8 Halloween, 9 Thanksgiving, 10 Christmas, 11 Gabe-Mod anniversary, 12 no holiday.",
    true, 0, true, 12);

static GabeHoliday ComputeHoliday()
{
    int forced = gabe_forceholiday.GetInt();
    if (forced == 12)return HOLIDAY_NONE;
    if (forced > 0 && forced <= HOLIDAY_GABEMODANNIVERSARY)return static_cast<GabeHoliday>(forced);
    time_t t = time(NULL); tm* now = localtime(&t);
    if (!now)return HOLIDAY_NONE;
    if (now->tm_mon == 0 && now->tm_mday == 1)return HOLIDAY_NEWYEAR;
    if (now->tm_mon == 1 && now->tm_mday == 14)return HOLIDAY_VALENTINE;
    if (now->tm_mon == 2 && now->tm_mday == 17)return HOLIDAY_STPATRICK;
    if (now->tm_mon == 6 && now->tm_mday == 4)return HOLIDAY_JULY4;
    if (now->tm_mon == 9)return HOLIDAY_HALLOWEEN;
    if (now->tm_mon == 11)return HOLIDAY_CHRISTMAS;
    if (now->tm_mon == 3)return HOLIDAY_EASTER;
    if (now->tm_mon == 6 && now->tm_mday == 25)return HOLIDAY_GABEMODANNIVERSARY;
    if (now->tm_mon == 10 && now->tm_mday >= 22 && now->tm_mday <= 28 && now->tm_wday == 4)return HOLIDAY_THANKSGIVING;
    return HOLIDAY_NONE;
}
void GabeEvents_Init() {}
GabeHoliday GabeEvents_GetHoliday() { return ComputeHoliday(); }
bool GabeEvents_IsActive(GabeHoliday holiday) { return ComputeHoliday() == holiday; }
const char* GabeEvents_GetHolidayName()
{
    switch (ComputeHoliday())
    {
    case HOLIDAY_NEWYEAR:return "New Year";
    case HOLIDAY_VALENTINE:return "Valentine's Day";
    case HOLIDAY_STPATRICK:return "St. Patrick's Day";
    case HOLIDAY_EASTER:return "Easter Season";
    case HOLIDAY_MEMORIAL:return "Memorial Season";
    case HOLIDAY_JULY4:return "Independence Day";
    case HOLIDAY_LABOR:return "Labor Season";
    case HOLIDAY_HALLOWEEN:return "Halloween";
    case HOLIDAY_THANKSGIVING:return "Thanksgiving Season";
    case HOLIDAY_CHRISTMAS:return "Christmas";
    case HOLIDAY_GABEMODANNIVERSARY:return "Anniversary of Gabe Mod";
    default:return "None";
    }
}
#ifndef CLIENT_DLL
CON_COMMAND_F(gabe_holiday_set, "Set the replicated holiday override (host/RCON, 0-12).", FCVAR_GAMEDLL)
{
    if (!UTIL_IsCommandIssuedByServerAdmin()) { Warning("Holiday override requires host/RCON.\n"); return; }
    if (args.ArgC() != 2) { Msg("gabe_holiday_set <0-12>\n"); return; }
    const int n = Q_atoi(args[1]);
    if (n < 0 || n>12)return;
    gabe_forceholiday.SetValue(n); Msg("Holiday: %s\n", GabeEvents_GetHolidayName());
}
#endif
