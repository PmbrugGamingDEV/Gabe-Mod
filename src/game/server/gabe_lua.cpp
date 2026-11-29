// GabeMod independent Lua 5.1 runtime; inspired by HL2 Sandbox's Lua manager.
#include "cbase.h"
#include "igamesystem.h"
#include "filesystem.h"
#include "player.h"
#include "basecombatweapon.h"
#include "in_buttons.h"
#include "entitylist.h"
#include "util.h"
#include "vphysics_interface.h"
#include "igameevents.h"
#include "tier1/utlbuffer.h"

#if defined(_WIN64)
extern "C" {
#include "gabe_lua/lua.h"
#include "gabe_lua/lauxlib.h"
#include "gabe_lua/lualib.h"
}
#endif
#include "tier0/memdbgon.h"

#if defined(_WIN64)
#pragma comment(lib, "lua5.1.lib")
static lua_State *g_Lua = NULL;
static ConVar gabe_lua_enable("gabe_lua_enable", "1", FCVAR_ARCHIVE);
static ConVar gabe_lua_autorun("gabe_lua_autorun", "1", FCVAR_ARCHIVE);
static ConVar gabe_lua_gamemode("gabe_lua_gamemode", "sandbox", FCVAR_ARCHIVE);
static int g_BudgetDepth = 0;
static bool g_LevelReady = false;

static void LuaBudget(lua_State *L, lua_Debug *)
{
    luaL_error(L, "Lua instruction budget exceeded");
}
static bool LuaProtectedCall(lua_State *L, int nargs, int results)
{
    if (g_BudgetDepth++ == 0) lua_sethook(L, LuaBudget, LUA_MASKCOUNT, 200000);
    int result = lua_pcall(L, nargs, results, 0);
    if (--g_BudgetDepth == 0) lua_sethook(L, NULL, 0, 0);
    if (result)
    {
        const char *error = lua_tostring(L, -1);
        Warning("[Lua] %s\n", error ? error : "Unknown error");
        lua_pop(L, 1);
    }
    return result == 0;
}
static bool LuaPath(const char *name, char *path, int size)
{
    if (!name || !name[0] || Q_strlen(name) > 180 || Q_strstr(name, "..")) return false;
    for (const char *c = name; *c; ++c)
        if (!((*c >= 'a' && *c <= 'z') || (*c >= 'A' && *c <= 'Z') ||
              (*c >= '0' && *c <= '9') || *c == '_' || *c == '-' || *c == '/' || *c == '.')) return false;
    if (name[0] == '/') return false;
    Q_snprintf(path, size, "lua/%s%s", name, Q_strlen(name) >= 4 && !Q_stricmp(name + Q_strlen(name) - 4, ".lua") ? "" : ".lua");
    return true;
}
static bool LuaRunFile(const char *name)
{
    if (!g_Lua) return false;
    char path[256];
    if (!LuaPath(name, path, sizeof(path))) return false;
    FileHandle_t f = filesystem->Open(path, "rb", "MOD");
    if (!f) { Warning("[Lua] Cannot open %s\n", path); return false; }
    unsigned int len = filesystem->Size(f);
    if (len > 1024 * 1024) { filesystem->Close(f); return false; }
    CUtlBuffer buf(0, len + 1);
    buf.EnsureCapacity(len + 1);
    int read = filesystem->Read(buf.Base(), len, f);
    filesystem->Close(f);
    if (read != (int)len || (len && ((const unsigned char *)buf.Base())[0] == 27)) return false;
    int top = lua_gettop(g_Lua);
    if (luaL_loadbuffer(g_Lua, (const char *)buf.Base(), len, path))
    {
        Warning("[Lua] %s\n", lua_tostring(g_Lua, -1));
        lua_settop(g_Lua, top);
        return false;
    }
    bool ok = LuaProtectedCall(g_Lua, 0, 0);
    lua_settop(g_Lua, top);
    return ok;
}
static int LPrint(lua_State *L)
{
    int n = lua_gettop(L);
    for (int i = 1; i <= n; ++i)
    {
        lua_getglobal(L, "tostring");
        lua_pushvalue(L, i);
        lua_call(L, 1, 1);
        const char *s = lua_tostring(L, -1);
        Msg("%s%s", i > 1 ? "\t" : "", s ? s : "?");
        lua_pop(L, 1);
    }
    Msg("\n");
    return 0;
}
static int LInclude(lua_State *L) { lua_pushboolean(L, LuaRunFile(luaL_checkstring(L, 1))); return 1; }
static int LTime(lua_State *L) { lua_pushnumber(L, gpGlobals->curtime); return 1; }
static int LMap(lua_State *L) { lua_pushstring(L, STRING(gpGlobals->mapname)); return 1; }
static CBaseEntity *LuaEntity(lua_State *L, int arg)
{
    int index = luaL_checkint(L, arg);
    if (index <= 0 || index >= gpGlobals->maxEntities) return NULL;
    return UTIL_EntityByIndex(index);
}
static int LPlayers(lua_State *L)
{
    lua_newtable(L);
    int count = 0;
    for (int i = 1; i <= gpGlobals->maxClients; ++i)
        if (UTIL_PlayerByIndex(i)) { lua_pushinteger(L, i); lua_rawseti(L, -2, ++count); }
    return 1;
}
static int LHealth(lua_State *L)
{
    CBaseEntity *e = LuaEntity(L, 1);
    if (!e) lua_pushnil(L); else lua_pushinteger(L, e->GetHealth());
    return 1;
}
static int LSetHealth(lua_State *L)
{
    CBaseEntity *e = LuaEntity(L, 1);
    int health = luaL_checkint(L, 2);
    if (e && e->IsAlive()) e->SetHealth(clamp(health, 1, 10000));
    return 0;
}
static int LPosition(lua_State *L)
{
    CBaseEntity *e = LuaEntity(L, 1);
    if (!e) { lua_pushnil(L); return 1; }
    const Vector &v = e->GetAbsOrigin();
    lua_pushnumber(L, v.x); lua_pushnumber(L, v.y); lua_pushnumber(L, v.z);
    return 3;
}
static int LGive(lua_State *L)
{
    CBasePlayer *p = ToBasePlayer(LuaEntity(L, 1));
    const char *weapon = luaL_checkstring(L, 2);
    if (p && !Q_strnicmp(weapon, "weapon_", 7)) p->GiveNamedItem(weapon);
    return 0;
}
static int LChat(lua_State *L)
{
    const char *s = luaL_checkstring(L, 1);
    UTIL_ClientPrintAll(HUD_PRINTTALK, s);
    return 0;
}
static int LSpawn(lua_State *L)
{
    const char *classname = luaL_checkstring(L, 1);
    Vector pos(luaL_checknumber(L, 2), luaL_checknumber(L, 3), luaL_checknumber(L, 4));
    if (!g_LevelReady || !pos.IsValid() || (Q_strnicmp(classname, "npc_", 4) && Q_strcmp(classname, "prop_physics"))) { lua_pushnil(L); return 1; }
    const char *model = luaL_optstring(L, 5, "");
    if (!Q_strcmp(classname, "prop_physics") && (!model[0] || Q_strnicmp(model, "models/", 7))) { lua_pushnil(L); return 1; }
    CBaseEntity *e = CreateEntityByName(classname);
    if (!e) { lua_pushnil(L); return 1; }
    if (model[0]) e->KeyValue("model", model);
    e->SetAbsOrigin(pos);
    if (DispatchSpawn(e) < 0) { lua_pushnil(L); return 1; }
    e->Activate();
    lua_pushinteger(L, e->entindex());
    return 1;
}
static int LRemove(lua_State *L)
{
    CBaseEntity *e = LuaEntity(L, 1);
    if (e && !e->IsPlayer() && (e->IsNPC() || FClassnameIs(e, "prop_physics"))) UTIL_Remove(e);
    return 0;
}
static int LClass(lua_State *L)
{
    CBaseEntity *e = LuaEntity(L, 1);
    if (e) lua_pushstring(L, e->GetClassname()); else lua_pushnil(L);
    return 1;
}
static int LValid(lua_State *L) { lua_pushboolean(L, LuaEntity(L,1)!=NULL); return 1; }
static int LAlive(lua_State *L) { CBaseEntity *e=LuaEntity(L,1); lua_pushboolean(L,e && e->IsAlive()); return 1; }
static int LName(lua_State *L) { CBasePlayer *p=ToBasePlayer(LuaEntity(L,1)); if(p) lua_pushstring(L,p->GetPlayerName()); else lua_pushnil(L); return 1; }
static int LTeam(lua_State *L) { CBaseEntity *e=LuaEntity(L,1); if(e) lua_pushinteger(L,e->GetTeamNumber()); else lua_pushnil(L); return 1; }
static int LArmor(lua_State *L) { CBasePlayer *p=ToBasePlayer(LuaEntity(L,1)); if(p) lua_pushinteger(L,p->ArmorValue()); else lua_pushnil(L); return 1; }
static int LSetArmor(lua_State *L) { CBasePlayer *p=ToBasePlayer(LuaEntity(L,1)); int n=luaL_checkint(L,2); if(p) p->SetArmorValue(clamp(n,0,100)); return 0; }
static int LTeleport(lua_State *L) {
    CBaseEntity *e=LuaEntity(L,1); Vector v(luaL_checknumber(L,2),luaL_checknumber(L,3),luaL_checknumber(L,4));
    if(e && v.IsValid() && (e->IsPlayer() || e->IsNPC() || FClassnameIs(e,"prop_physics"))) e->Teleport(&v,NULL,NULL);
    return 0;
}
static int LVelocity(lua_State *L) {
    CBaseEntity *e=LuaEntity(L,1); if(!e) { lua_pushnil(L); return 1; }
    Vector v=e->GetAbsVelocity(); lua_pushnumber(L,v.x); lua_pushnumber(L,v.y); lua_pushnumber(L,v.z); return 3;
}
static int LForce(lua_State *L) {
    CBaseEntity *e=LuaEntity(L,1); Vector v(luaL_checknumber(L,2),luaL_checknumber(L,3),luaL_checknumber(L,4));
    IPhysicsObject *obj=e && !e->IsPlayer() ? e->VPhysicsGetObject() : NULL;
    if(obj && v.IsValid() && obj->IsMoveable()) obj->ApplyForceCenter(v);
    return 0;
}
static int LFind(lua_State *L) {
    const char *name=luaL_checkstring(L,1); lua_newtable(L); int n=0;
    CBaseEntity *e=NULL; while((e=gEntList.FindEntityByClassname(e,name))!=NULL) { lua_pushinteger(L,e->entindex()); lua_rawseti(L,-2,++n); }
    return 1;
}
static int LCenter(lua_State *L) { UTIL_ClientPrintAll(HUD_PRINTCENTER,luaL_checkstring(L,1)); return 0; }
static int LAmmo(lua_State *L) {
    CBasePlayer *p=ToBasePlayer(LuaEntity(L,1)); int n=clamp(luaL_checkint(L,2),0,1000); const char *type=luaL_checkstring(L,3);
    lua_pushinteger(L,p ? p->GiveAmmo(n,type) : 0); return 1;
}
static int LCvarGet(lua_State *L)
{
    ConVarRef var(luaL_checkstring(L,1));
    if (var.IsValid()) lua_pushstring(L,var.GetString()); else lua_pushnil(L);
    return 1;
}
static int LHandle(lua_State *L) {
    CBaseEntity *e=LuaEntity(L,1);
    if(!e) lua_pushnil(L); else lua_pushnumber(L,e->GetRefEHandle().ToInt());
    return 1;
}
static int LResolve(lua_State *L) {
    const double raw = luaL_checknumber(L,1);
    if (!(raw >= -2147483648.0 && raw <= 2147483647.0) || raw != (int)raw) { lua_pushnil(L); return 1; }
    CBaseHandle h = CBaseHandle::UnsafeFromIndex((int)raw);
    CBaseEntity *e=gEntList.GetBaseEntity(h);
    if(e) lua_pushinteger(L,e->entindex()); else lua_pushnil(L);
    return 1;
}
static int LAngles(lua_State *L) {
    CBaseEntity *e=LuaEntity(L,1); if(!e) return 0;
    QAngle a=e->GetAbsAngles(); lua_pushnumber(L,a.x); lua_pushnumber(L,a.y); lua_pushnumber(L,a.z); return 3;
}
static int LPhysicsMass(lua_State *L) {
    CBaseEntity *e=LuaEntity(L,1); IPhysicsObject *obj=e && !e->IsPlayer()?e->VPhysicsGetObject():NULL;
    if(obj) lua_pushnumber(L,obj->GetMass()); else lua_pushnil(L); return 1;
}
static int LMotion(lua_State *L) {
    CBaseEntity *e=LuaEntity(L,1); IPhysicsObject *obj=e && !e->IsPlayer()?e->VPhysicsGetObject():NULL;
    if(obj) { obj->EnableMotion(lua_toboolean(L,2)!=0); if(lua_toboolean(L,2)) obj->Wake(); } return 0;
}
static int LIsPlayer(lua_State *L) { CBaseEntity *e=LuaEntity(L,1); lua_pushboolean(L,e&&e->IsPlayer()); return 1; }
static int LIsNPC(lua_State *L) { CBaseEntity *e=LuaEntity(L,1); lua_pushboolean(L,e&&e->IsNPC()); return 1; }
static int LActiveWeapon(lua_State *L) {
    CBasePlayer *p=ToBasePlayer(LuaEntity(L,1));
    CBaseCombatWeapon *w=p?p->GetActiveWeapon():NULL;
    if(w) lua_pushinteger(L,w->entindex()); else lua_pushnil(L); return 1;
}
static int LButtons(lua_State *L) {
    CBasePlayer *p=ToBasePlayer(LuaEntity(L,1));
    lua_pushinteger(L,p?p->m_nButtons:0); return 1;
}
static int LOwner(lua_State *L) {
    CBaseEntity *e=LuaEntity(L,1); CBaseEntity *o=e?e->GetOwnerEntity():NULL;
    if(o) lua_pushinteger(L,o->entindex()); else lua_pushnil(L); return 1;
}
static int LGiveWeapon(lua_State *L) {
    CBasePlayer *p=ToBasePlayer(LuaEntity(L,1)); const char *name=luaL_checkstring(L,2);
    CBaseEntity *w=NULL;
    if(p && !Q_strnicmp(name,"weapon_",7))
    {
        w=p->Weapon_OwnsThisType(name);
        if(!w) w=p->GiveNamedItem(name);
    }
    if(!w) Warning("[Lua] Could not obtain weapon %s\n",name);
    if(w) lua_pushinteger(L,w->entindex()); else lua_pushnil(L); return 1;
}
static const luaL_Reg api[] = {
    {"activeweapon",LActiveWeapon},{"buttons",LButtons},{"owner",LOwner},{"giveweapon",LGiveWeapon},
    {"handle",LHandle},{"resolve",LResolve},{"angles",LAngles},{"physicsmass",LPhysicsMass},{"motion",LMotion},{"isplayer",LIsPlayer},{"isnpc",LIsNPC},
    {"getcvar",LCvarGet},
    {"valid",LValid},{"alive",LAlive},{"name",LName},{"team",LTeam},{"armor",LArmor},
    {"setarmor",LSetArmor},{"teleport",LTeleport},{"velocity",LVelocity},{"force",LForce},
    {"find",LFind},{"center",LCenter},{"ammo",LAmmo},
    {"time", LTime}, {"map", LMap}, {"players", LPlayers}, {"health", LHealth},
    {"sethealth", LSetHealth}, {"position", LPosition}, {"give", LGive},
    {"chat", LChat}, {"spawn", LSpawn}, {"remove", LRemove}, {"classname", LClass}, {NULL,NULL}
};
static void LuaClose()
{
    if (g_Lua) lua_close(g_Lua);
    g_Lua = NULL;
}
static void LuaInit()
{
    if (g_Lua || !gabe_lua_enable.GetBool()) return;
    g_Lua = luaL_newstate();
    if (!g_Lua) return;
    luaL_openlibs(g_Lua);
    // Local installed scripts only; omit native modules, OS and raw disk access.
    const char *blocked[] = {"os","io","package","debug","require","module","dofile","loadfile","load","loadstring","coroutine"};
    for (int i = 0; i < ARRAYSIZE(blocked); ++i) { lua_pushnil(g_Lua); lua_setglobal(g_Lua, blocked[i]); }
    lua_register(g_Lua, "print", LPrint);
    lua_register(g_Lua, "include", LInclude);
    lua_pushboolean(g_Lua, 1); lua_setglobal(g_Lua, "SERVER");
    lua_pushboolean(g_Lua, 0); lua_setglobal(g_Lua, "CLIENT");
    luaL_register(g_Lua, "gabe", api);
    lua_pop(g_Lua, 1);
    Msg("[Lua] GabeMod Lua 5.1 initialized\n");
    LuaRunFile("includes/modules/hook.lua");
    LuaRunFile("includes/modules/timer.lua");
    LuaRunFile("includes/modules/gamemode.lua");
    LuaRunFile("includes/modules/vector.lua");
    LuaRunFile("includes/modules/entity.lua");
    LuaRunFile("includes/modules/concommand.lua");
    LuaRunFile("includes/modules/cvar.lua");
    LuaRunFile("includes/modules/scripted.lua");
}
static void LuaHook(const char *name)
{
    if (!g_Lua || !gabe_lua_enable.GetBool()) return;
    int top = lua_gettop(g_Lua);
    lua_getglobal(g_Lua, "hook");
    if (lua_istable(g_Lua, -1))
    {
        lua_getfield(g_Lua, -1, "call");
        if (lua_isfunction(g_Lua, -1)) { lua_pushstring(g_Lua, name); LuaProtectedCall(g_Lua, 1, 0); }
    }
    lua_settop(g_Lua, top);
}
static void LuaLoadMode()
{
    if (!g_Lua) return;
    const char *mode=gabe_lua_gamemode.GetString();
    if (!mode[0] || Q_strlen(mode)>64) return;
    for(const char *c=mode;*c;++c) if(!((*c>='a'&&*c<='z')||(*c>='0'&&*c<='9')||*c=='_')) return;
    char path[128]; Q_snprintf(path,sizeof(path),"gamemodes/%s/init.lua",mode);
    LuaRunFile(path);
}
static void LuaAutorun()
{
    if (!g_Lua || !gabe_lua_autorun.GetBool()) return;
    FileFindHandle_t handle;
    const char *name = filesystem->FindFirstEx("lua/autorun/server/*.lua", "MOD", &handle);
    while (name)
    {
        if (!filesystem->FindIsDirectory(handle))
        {
            char path[256];
            Q_snprintf(path, sizeof(path), "autorun/server/%s", name);
            LuaRunFile(path);
        }
        name = filesystem->FindNext(handle);
    }
    filesystem->FindClose(handle);
}
class CGabeLuaSystem : public CAutoGameSystemPerFrame, public IGameEventListener2
{
public:
    CGabeLuaSystem() : CAutoGameSystemPerFrame("GabeLua") {}
    void FireGameEvent(IGameEvent *event)
    {
        if(!g_Lua || !gabe_lua_enable.GetBool()) return;
        int top=lua_gettop(g_Lua);
        lua_getglobal(g_Lua,"hook");
        if(lua_istable(g_Lua,-1)) {
            lua_getfield(g_Lua,-1,"call");
            if(lua_isfunction(g_Lua,-1)) {
                lua_pushstring(g_Lua,event->GetName());
                lua_newtable(g_Lua);
                const char *keys[]={"userid","attacker","health","armor","dmg_health","team","oldteam"};
                for(int i=0;i<ARRAYSIZE(keys);++i) { lua_pushinteger(g_Lua,event->GetInt(keys[i])); lua_setfield(g_Lua,-2,keys[i]); }
                lua_pushstring(g_Lua,event->GetString("weapon")); lua_setfield(g_Lua,-2,"weapon");
                CBasePlayer *p=UTIL_PlayerByUserId(event->GetInt("userid"));
                lua_pushinteger(g_Lua,p?p->entindex():0); lua_setfield(g_Lua,-2,"player");
                LuaProtectedCall(g_Lua,2,0);
            }
        }
        lua_settop(g_Lua,top);
    }
    void LevelInitPostEntity() { gameeventmanager->AddListener(this,"player_spawn",true); gameeventmanager->AddListener(this,"player_death",true); gameeventmanager->AddListener(this,"player_hurt",true); gameeventmanager->AddListener(this,"player_team",true); g_LevelReady = true; LuaInit(); LuaAutorun(); LuaLoadMode(); LuaHook("InitPostEntity"); }
    void FrameUpdatePostEntityThink() { LuaHook("Think"); }
    void LevelShutdownPreEntity() { gameeventmanager->RemoveListener(this); LuaHook("ShutDown"); g_LevelReady = false; LuaClose(); }
    void Shutdown() { gameeventmanager->RemoveListener(this); g_LevelReady = false; LuaClose(); }
};
static CGabeLuaSystem g_GabeLuaSystem;
CON_COMMAND(lua_run, "Execute Lua on the server (server admin only)")
{
    if (!UTIL_IsCommandIssuedByServerAdmin() || !gabe_lua_enable.GetBool() || !g_LevelReady || args.ArgC() < 2) return;
    LuaInit();
    if (!g_Lua) return;
    if (luaL_loadstring(g_Lua, args.ArgS())) { Warning("[Lua] %s\n", lua_tostring(g_Lua,-1)); lua_pop(g_Lua,1); return; }
    LuaProtectedCall(g_Lua,0,0);
}
CON_COMMAND(lua_openscript, "Run a file relative to lua/ (server admin only)")
{
    if (!UTIL_IsCommandIssuedByServerAdmin() || !gabe_lua_enable.GetBool() || !g_LevelReady || args.ArgC() != 2) return;
    LuaInit();
    LuaRunFile(args[1]);
}
CON_COMMAND(lua_reload, "Reset Lua state and rerun server autorun scripts")
{
    if (!UTIL_IsCommandIssuedByServerAdmin() || !g_LevelReady) return;
    LuaClose(); LuaInit(); LuaAutorun(); LuaLoadMode(); LuaHook("InitPostEntity");
}
CON_COMMAND(lua_command, "Dispatch an installed Lua command (server admin only)")
{
    if (!UTIL_IsCommandIssuedByServerAdmin() || !g_Lua || !gabe_lua_enable.GetBool() || args.ArgC()<2) return;
    int top=lua_gettop(g_Lua);
    lua_getglobal(g_Lua,"concommand");
    if(lua_istable(g_Lua,-1))
    {
        lua_getfield(g_Lua,-1,"Dispatch");
        if(lua_isfunction(g_Lua,-1))
        {
            CBasePlayer *p=UTIL_GetCommandClient();
            lua_pushinteger(g_Lua,p?p->entindex():0);
            lua_pushstring(g_Lua,args[1]);
            char tail[512]="";
            for(int i=2;i<args.ArgC();++i) { if(i>2) Q_strncat(tail," ",sizeof(tail)); Q_strncat(tail,args[i],sizeof(tail)); }
            lua_pushstring(g_Lua,tail);
            LuaProtectedCall(g_Lua,3,0);
        }
    }
    lua_settop(g_Lua,top);
}
#endif // _WIN64
