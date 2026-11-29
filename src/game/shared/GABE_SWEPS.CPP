// GabeMod script-driven SWEPs. Shared source; gameplay scripts run on server.
#include "cbase.h"
#include "gabe_permissions.h"
#include "weapon_hl2mpbasehlmpcombatweapon.h"
#include "in_buttons.h"
#include "filesystem.h"
#include "weapon_parse.h"
#ifndef CLIENT_DLL
#include "igamesystem.h"
#include "tier1/utlstring.h"
#include "tier1/utlvector.h"
#include "tier1/KeyValues.h"
#include "util.h"
#include "vscript_shared.h"
#include "vphysics_interface.h"
#include "takedamageinfo.h"
#endif
#ifndef CLIENT_DLL
#include "gabe_limits.h"
#endif
#include "tier0/memdbgon.h"
#ifdef CLIENT_DLL
#define CWeaponGabeSWEP C_WeaponGabeSWEP
#endif
class CWeaponGabeSWEP : public CBaseHL2MPCombatWeapon
{
public:
    DECLARE_CLASS(CWeaponGabeSWEP, CBaseHL2MPCombatWeapon);
    DECLARE_NETWORKCLASS();
    DECLARE_PREDICTABLE();
    CWeaponGabeSWEP();
    void Precache() override;
    const char* GetWeaponScriptName() override { return m_szAlias.Get()[0] ? m_szAlias.Get() : BaseClass::GetWeaponScriptName(); }
    const char* GetName() const override { return m_szAlias.Get()[0] ? m_szAlias.Get() : BaseClass::GetName(); }
    bool IsPredicted() const override { return false; }
    void ItemPostFrame() override;
    void PrimaryAttack() override;
    void SecondaryAttack() override;
    bool Reload() override;
    bool Deploy() override;
    bool Holster(CBaseCombatWeapon* next) override;
#ifdef CLIENT_DLL
    bool ShouldPredict() override { return false; }
    void OnDataChanged(DataUpdateType_t type) override;
#else
    DECLARE_DATADESC();
    DECLARE_ENT_SCRIPTDESC();
    void Spawn() override;
    void Activate() override;
    void UpdateOnRemove() override;
    bool LoadDefinition();
    bool EnsureScript();
    bool ScriptEvent(const char* fn);
    // General-purpose primitives, not weapon behavior.
    int APIClip1() { return Clip1(); }
    int APIClip2() { return Clip2(); }
    void APISetClip1(int n) { if (UsesClipsForAmmo1()) m_iClip1 = clamp(n, 0, GetMaxClip1()); }
    void APISetClip2(int n) { if (UsesClipsForAmmo2()) m_iClip2 = clamp(n, 0, GetMaxClip2()); }
    int APIAmmo(int slot);
    bool APITakeAmmo(int slot, int count);
    bool APIReload() { return DefaultReload(GetMaxClip1(), GetMaxClip2(), ACT_VM_RELOAD); }
    void APINextPrimary(float seconds) { m_flNextPrimaryAttack = gpGlobals->curtime + clamp(seconds, 0.01f, 60.f); }
    void APINextSecondary(float seconds) { m_flNextSecondaryAttack = gpGlobals->curtime + clamp(seconds, 0.01f, 60.f); }
    bool APIKeyDown(int key);
    bool APIKeyPressed(int key);
    bool APIKeyReleased(int key);
    void APIBullets(int shots, float damage, float spread, float range, int ammoSlot);
    void APIAnimation(const char* name);
    void APISound(const char* name);
    void APIMuzzleFlash();
    void APIPunch(float pitch, float yaw, float roll);
    HSCRIPT APITrace(float range);
    Vector APITracePosition(float range);
    Vector APIAimPosition(float distance);
    bool APIRemove(HSCRIPT target);
    bool APIColor(HSCRIPT target, int r, int g, int b, int a);
    bool APIFreeze(HSCRIPT target, bool freeze);
    bool APIVelocity(HSCRIPT target, Vector velocity);
    bool APIForce(HSCRIPT target, Vector force);
    bool APIPull(HSCRIPT target, Vector position, float gain, float maxSpeed);
    bool APIDamage(HSCRIPT target, float amount, int damageType);
    float APIMass(HSCRIPT target);
    void APIMessage(const char* text);
    CBaseEntity* SafeTarget(HSCRIPT target);
    IPhysicsObject* SafePhysics(HSCRIPT target);
    void AimTrace(float range, trace_t& tr);
#endif
private:
    CNetworkString(m_szAlias, 80);
#ifndef CLIENT_DLL
    string_t m_iszVScript;
    bool m_bScriptReady;
    bool m_bScriptAttempted;
    bool m_bInCallback;
#endif
};
IMPLEMENT_NETWORKCLASS_ALIASED(WeaponGabeSWEP, DT_WeaponGabeSWEP)
BEGIN_NETWORK_TABLE(CWeaponGabeSWEP, DT_WeaponGabeSWEP)
#ifdef CLIENT_DLL
RecvPropString(RECVINFO(m_szAlias)),
#else
SendPropString(SENDINFO(m_szAlias)),
#endif
END_NETWORK_TABLE()
#ifdef CLIENT_DLL
BEGIN_PREDICTION_DATA(CWeaponGabeSWEP)
END_PREDICTION_DATA()
#endif
LINK_ENTITY_TO_CLASS(gabe_swep, CWeaponGabeSWEP);
CWeaponGabeSWEP::CWeaponGabeSWEP()
{
    m_szAlias.GetForModify()[0] = 0;
    m_bFiresUnderwater = m_bAltFiresUnderwater = true;
#ifndef CLIENT_DLL
    m_iszVScript = NULL_STRING;
    m_bScriptReady = m_bScriptAttempted = m_bInCallback = false;
#endif
}
void CWeaponGabeSWEP::Precache()
{
#ifndef CLIENT_DLL
    Q_strncpy(m_szAlias.GetForModify(), GetClassname(), 80);
#else
    if (!m_szAlias.Get()[0]) return;
#endif
    BaseClass::Precache();
}
#ifdef CLIENT_DLL
void CWeaponGabeSWEP::OnDataChanged(DataUpdateType_t type)
{
    if (type == DATA_UPDATE_CREATED && m_szAlias.Get()[0]) Precache();
    BaseClass::OnDataChanged(type);
}
#else
BEGIN_DATADESC(CWeaponGabeSWEP)
DEFINE_FIELD(m_iszVScript, FIELD_STRING),
END_DATADESC()
BEGIN_ENT_SCRIPTDESC(CWeaponGabeSWEP, CBaseCombatWeapon, "GabeMod scripted weapon primitives")
DEFINE_SCRIPTFUNC_NAMED(APIClip1, "GetClip1", "GabeMod SWEP primitive: GetClip1")
DEFINE_SCRIPTFUNC_NAMED(APIClip2, "GetClip2", "GabeMod SWEP primitive: GetClip2")
DEFINE_SCRIPTFUNC_NAMED(APISetClip1, "SetClip1", "GabeMod SWEP primitive: SetClip1")
DEFINE_SCRIPTFUNC_NAMED(APISetClip2, "SetClip2", "GabeMod SWEP primitive: SetClip2")
DEFINE_SCRIPTFUNC_NAMED(APIAmmo, "GetAmmo", "GabeMod SWEP primitive: GetAmmo")
DEFINE_SCRIPTFUNC_NAMED(APITakeAmmo, "TakeAmmo", "GabeMod SWEP primitive: TakeAmmo")
DEFINE_SCRIPTFUNC_NAMED(APIReload, "NativeReload", "GabeMod SWEP primitive: NativeReload")
DEFINE_SCRIPTFUNC_NAMED(APINextPrimary, "SetNextPrimaryAttack", "GabeMod SWEP primitive: SetNextPrimaryAttack")
DEFINE_SCRIPTFUNC_NAMED(APINextSecondary, "SetNextSecondaryAttack", "GabeMod SWEP primitive: SetNextSecondaryAttack")
DEFINE_SCRIPTFUNC_NAMED(APIKeyDown, "KeyDown", "GabeMod SWEP primitive: KeyDown")
DEFINE_SCRIPTFUNC_NAMED(APIKeyPressed, "KeyPressed", "GabeMod SWEP primitive: KeyPressed")
DEFINE_SCRIPTFUNC_NAMED(APIKeyReleased, "KeyReleased", "GabeMod SWEP primitive: KeyReleased")
DEFINE_SCRIPTFUNC_NAMED(APIBullets, "FireBullets", "GabeMod SWEP primitive: FireBullets")
DEFINE_SCRIPTFUNC_NAMED(APIAnimation, "Animate", "GabeMod SWEP primitive: Animate")
DEFINE_SCRIPTFUNC_NAMED(APISound, "PlayWeaponSound", "GabeMod SWEP primitive: PlayWeaponSound")
DEFINE_SCRIPTFUNC_NAMED(APIMuzzleFlash, "MuzzleFlash", "GabeMod SWEP primitive: MuzzleFlash")
DEFINE_SCRIPTFUNC_NAMED(APIPunch, "ViewPunch", "GabeMod SWEP primitive: ViewPunch")
DEFINE_SCRIPTFUNC_NAMED(APITrace, "TraceEntity", "GabeMod SWEP primitive: TraceEntity")
DEFINE_SCRIPTFUNC_NAMED(APITracePosition, "TracePosition", "GabeMod SWEP primitive: TracePosition")
DEFINE_SCRIPTFUNC_NAMED(APIAimPosition, "AimPosition", "GabeMod SWEP primitive: AimPosition")
DEFINE_SCRIPTFUNC_NAMED(APIRemove, "RemoveTarget", "GabeMod SWEP primitive: RemoveTarget")
DEFINE_SCRIPTFUNC_NAMED(APIColor, "ColorTarget", "GabeMod SWEP primitive: ColorTarget")
DEFINE_SCRIPTFUNC_NAMED(APIFreeze, "FreezePhysics", "GabeMod SWEP primitive: FreezePhysics")
DEFINE_SCRIPTFUNC_NAMED(APIVelocity, "SetPhysicsVelocity", "GabeMod SWEP primitive: SetPhysicsVelocity")
DEFINE_SCRIPTFUNC_NAMED(APIForce, "ApplyPhysicsForce", "GabeMod SWEP primitive: ApplyPhysicsForce")
DEFINE_SCRIPTFUNC_NAMED(APIPull, "PullPhysics", "GabeMod SWEP primitive: PullPhysics")
DEFINE_SCRIPTFUNC_NAMED(APIDamage, "DamageTarget", "GabeMod SWEP primitive: DamageTarget")
DEFINE_SCRIPTFUNC_NAMED(APIMass, "PhysicsMass", "GabeMod SWEP primitive: PhysicsMass")
DEFINE_SCRIPTFUNC_NAMED(APIMessage, "MessageOwner", "GabeMod SWEP primitive: MessageOwner")
END_SCRIPTDESC();
static bool SafeSWEPFile(const char* s)
{
    if (!s) return false;
    int n = Q_strlen(s);
    if (n <= 4 || n > 100 || Q_stricmp(s + n - 4, ".txt")) return false;
    for (int i = 0; i < n - 4; ++i) { char c = s[i]; if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-')) return false; }
    return true;
}
static bool SafeSWEPAsset(const char* s, const char* prefix, const char* ext)
{
    int n = Q_strlen(s), p = Q_strlen(prefix), e = Q_strlen(ext);
    if (n <= p + e || n >= 128 || Q_strnicmp(s, prefix, p) || Q_stricmp(s + n - e, ext) || Q_stristr(s, "..")) return false;
    for (int i = 0; i < n; ++i) { char c = s[i]; if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-' || c == '/' || c == '.')) return false; }
    return true;
}
bool CWeaponGabeSWEP::LoadDefinition()
{
    char file[128]; Q_snprintf(file, sizeof(file), "%s.txt", GetClassname());
    if (!SafeSWEPFile(file)) return false;
    char path[256]; Q_snprintf(path, sizeof(path), "settings/sweps/%s", file);
    KeyValues* kv = new KeyValues("ScriptedWeapon");
    if (!kv->LoadFromFile(filesystem, path, "MOD"))
    {
        kv->deleteThis();
        const char* alias = GetClassname();
        if (Q_strnicmp(alias, "weapon_gabe_", 12)) return false;
        Q_snprintf(path, sizeof(path), "settings/sweps/%s.txt", alias + 12);
        kv = new KeyValues("ScriptedWeapon");
        if (!kv->LoadFromFile(filesystem, path, "MOD")) { kv->deleteThis(); return false; }
    }
    const char* script = kv->GetString("vscript", "");
    bool valid = *script && SafeSWEPAsset(script, "gabe_sweps/", ".nut");
    if (valid) m_iszVScript = AllocPooledString(script);
    kv->deleteThis();
    return valid;
}

void CWeaponGabeSWEP::Spawn()
{
    Precache();
    if (!GetWpnData().bParsedScript || !LoadDefinition())
    {
        Warning("[SWEP] Invalid or missing script definition: %s\n", GetClassname());
        UTIL_Remove(this); return;
    }
    BaseClass::Spawn();
}
bool CWeaponGabeSWEP::EnsureScript()
{
    if (m_bScriptReady) return true;
    if (m_bScriptAttempted || m_iszVScript == NULL_STRING || !g_pScriptVM) return false;
    m_bScriptAttempted = true;
    m_bScriptReady = RunScriptFile(STRING(m_iszVScript));
    if (!m_bScriptReady) Warning("[SWEP] Script failed: %s\n", STRING(m_iszVScript));
    else ScriptEvent("Initialize");
    return m_bScriptReady;
}
bool CWeaponGabeSWEP::ScriptEvent(const char* fn)
{
    if (!m_bScriptReady || !g_pScriptVM || m_bInCallback) return false;
    m_bInCallback = true;
    bool called = CallScriptFunction(fn, NULL, true);
    m_bInCallback = false;
    return called;
}
void CWeaponGabeSWEP::Activate() { BaseClass::Activate(); EnsureScript(); }
void CWeaponGabeSWEP::UpdateOnRemove() { ScriptEvent("OnRemove"); BaseClass::UpdateOnRemove(); }
int CWeaponGabeSWEP::APIAmmo(int slot)
{
    CBasePlayer* p = ToBasePlayer(GetOwner());
    if (!p || (slot != 1 && slot != 2)) return 0;
    int type = slot == 1 ? GetPrimaryAmmoType() : GetSecondaryAmmoType();
    return type >= 0 ? p->GetAmmoCount(type) : 0;
}
bool CWeaponGabeSWEP::APITakeAmmo(int slot, int count)
{
    CBasePlayer* p = ToBasePlayer(GetOwner());
    if (!p || count < 0 || (slot != 1 && slot != 2)) return false;
    if (slot == 1 && UsesClipsForAmmo1()) { if (m_iClip1 < count) return false; m_iClip1 -= count; return true; }
    if (slot == 2 && UsesClipsForAmmo2()) { if (m_iClip2 < count) return false; m_iClip2 -= count; return true; }
    int type = slot == 1 ? GetPrimaryAmmoType() : GetSecondaryAmmoType();
    if (type < 0 || p->GetAmmoCount(type) < count) return false;
    p->RemoveAmmo(count, type); return true;
}
bool CWeaponGabeSWEP::APIKeyDown(int key) { CBasePlayer* p = ToBasePlayer(GetOwner()); return p && (p->m_nButtons & key) != 0; }
bool CWeaponGabeSWEP::APIKeyPressed(int key) { CBasePlayer* p = ToBasePlayer(GetOwner()); return p && (p->m_afButtonPressed & key) != 0; }
bool CWeaponGabeSWEP::APIKeyReleased(int key) { CBasePlayer* p = ToBasePlayer(GetOwner()); return p && (p->m_afButtonReleased & key) != 0; }
void CWeaponGabeSWEP::APIBullets(int shots, float damage, float spread, float range, int ammoSlot)
{
    CBasePlayer* p = ToBasePlayer(GetOwner()); if (!p || damage <= 0.f || (ammoSlot != 1 && ammoSlot != 2)) return;
    int ammo = ammoSlot == 1 ? GetPrimaryAmmoType() : GetSecondaryAmmoType(); if (ammo < 0) return;
    FireBulletsInfo_t info;
    info.m_iShots = clamp(shots, 1, 32); info.m_vecSrc = p->Weapon_ShootPosition(); info.m_vecDirShooting = p->GetAutoaimVector(AUTOAIM_SCALE_DEFAULT);
    spread = clamp(spread, 0.f, 1.f); info.m_vecSpread = Vector(spread, spread, spread); info.m_flDistance = clamp(range, 1.f, (float)MAX_TRACE_LENGTH);
    info.m_iAmmoType = ammo; info.m_iTracerFreq = 1; info.m_flDamage = clamp(damage, 0.f, 1000.f); info.m_iPlayerDamage = (int)info.m_flDamage;
    p->FireBullets(info);
}
void CWeaponGabeSWEP::APIAnimation(const char* name)
{
    Activity act = ACT_VM_IDLE;
    if (!Q_stricmp(name, "primary")) act = ACT_VM_PRIMARYATTACK;
    else if (!Q_stricmp(name, "secondary")) act = ACT_VM_SECONDARYATTACK;
    else if (!Q_stricmp(name, "reload")) act = ACT_VM_RELOAD;
    else if (!Q_stricmp(name, "draw")) act = ACT_VM_DRAW;
    else if (!Q_stricmp(name, "dryfire")) act = ACT_VM_DRYFIRE;
    else if (Q_stricmp(name, "idle")) return;
    SendWeaponAnim(act);
}
void CWeaponGabeSWEP::APISound(const char* name)
{
    if (!Q_stricmp(name, "single")) WeaponSound(SINGLE);
    else if (!Q_stricmp(name, "empty")) WeaponSound(EMPTY);
    else if (!Q_stricmp(name, "reload")) WeaponSound(RELOAD);
}
void CWeaponGabeSWEP::APIMuzzleFlash() { CBasePlayer* p = ToBasePlayer(GetOwner()); if (p) { p->DoMuzzleFlash(); p->SetAnimation(PLAYER_ATTACK1); } }
void CWeaponGabeSWEP::APIPunch(float pitch, float yaw, float roll) { CBasePlayer* p = ToBasePlayer(GetOwner()); if (p) p->ViewPunch(QAngle(clamp(pitch, -20.f, 20.f), clamp(yaw, -20.f, 20.f), clamp(roll, -20.f, 20.f))); }
void CWeaponGabeSWEP::AimTrace(float range, trace_t& tr)
{
    CBasePlayer* p = ToBasePlayer(GetOwner());
    if (!p) { UTIL_ClearTrace(tr); return; }
    Vector start = p->EyePosition(); UTIL_TraceLine(start, start + p->EyeDirection3D() * clamp(range, 1.f, 4096.f), MASK_SOLID, p, COLLISION_GROUP_NONE, &tr);
}
HSCRIPT CWeaponGabeSWEP::APITrace(float range) { if (!GetOwner()) return NULL; trace_t tr; AimTrace(range, tr); return tr.DidHitNonWorldEntity() ? ToHScript(tr.m_pEnt) : NULL; }
Vector CWeaponGabeSWEP::APITracePosition(float range) { if (!GetOwner()) return vec3_origin; trace_t tr; AimTrace(range, tr); return tr.endpos; }
Vector CWeaponGabeSWEP::APIAimPosition(float distance) { CBasePlayer* p = ToBasePlayer(GetOwner()); if (!p) return vec3_origin; return p->EyePosition() + p->EyeDirection3D() * clamp(distance, 1.f, 4096.f); }
CBaseEntity* CWeaponGabeSWEP::SafeTarget(HSCRIPT target)
{
    CBaseEntity* e = ToEnt(target); CBasePlayer* p = ToBasePlayer(GetOwner());
    if (!p || !e || e == this || e->IsWorld() || e->IsPlayer() || e->IsMarkedForDeletion() || (e->WorldSpaceCenter() - p->EyePosition()).LengthSqr() > 4096.f * 4096.f) return NULL;
    return e;
}
IPhysicsObject* CWeaponGabeSWEP::SafePhysics(HSCRIPT target)
{
    CBaseEntity* e = SafeTarget(target); if (!e || e->GetMoveType() != MOVETYPE_VPHYSICS) return NULL;
    return e->VPhysicsGetObject();
}
bool CWeaponGabeSWEP::APIRemove(HSCRIPT target) { CBaseEntity* e = SafeTarget(target); if (!e || (!FClassnameIs(e, "prop_physics") && !FClassnameIs(e, "prop_physics_multiplayer") && !FClassnameIs(e, "prop_ragdoll"))) return false; UTIL_Remove(e); return true; }
bool CWeaponGabeSWEP::APIColor(HSCRIPT target, int r, int g, int b, int a) { CBaseEntity* e = SafeTarget(target); if (!e) return false; e->SetRenderColor(clamp(r, 0, 255), clamp(g, 0, 255), clamp(b, 0, 255)); e->SetRenderColorA(clamp(a, 0, 255)); return true; }
bool CWeaponGabeSWEP::APIFreeze(HSCRIPT target, bool freeze) { IPhysicsObject* o = SafePhysics(target); if (!o) return false; o->EnableMotion(!freeze); if (!freeze) o->Wake(); return true; }
bool CWeaponGabeSWEP::APIVelocity(HSCRIPT target, Vector velocity) { IPhysicsObject* o = SafePhysics(target); if (!o || !o->IsMoveable() || !velocity.IsValid()) return false; float len = velocity.Length(); if (len > 2000.f) velocity *= 2000.f / len; o->SetVelocity(&velocity, NULL); o->Wake(); return true; }
bool CWeaponGabeSWEP::APIForce(HSCRIPT target, Vector force) { IPhysicsObject* o = SafePhysics(target); if (!o || !o->IsMoveable() || !force.IsValid()) return false; float len = force.Length(); if (len > 100000.f) force *= 100000.f / len; o->ApplyForceCenter(force); o->Wake(); return true; }
bool CWeaponGabeSWEP::APIPull(HSCRIPT target, Vector position, float gain, float maxSpeed) { CBaseEntity* e = SafeTarget(target); if (!e || !position.IsValid()) return false; Vector velocity = (position - e->WorldSpaceCenter()) * clamp(gain, 0.f, 20.f); float len = velocity.Length(); maxSpeed = clamp(maxSpeed, 1.f, 1000.f); if (len > maxSpeed) velocity *= maxSpeed / len; return APIVelocity(target, velocity); }
bool CWeaponGabeSWEP::APIDamage(HSCRIPT target, float amount, int damageType) { CBaseEntity* e = SafeTarget(target); if (!e) return false; CTakeDamageInfo info(this, GetOwner(), clamp(amount, 0.f, 1000.f), damageType); e->TakeDamage(info); return true; }
float CWeaponGabeSWEP::APIMass(HSCRIPT target) { IPhysicsObject* o = SafePhysics(target); return o ? o->GetMass() : 0.f; }
void CWeaponGabeSWEP::APIMessage(const char* text) { CBasePlayer* p = ToBasePlayer(GetOwner()); if (p && text) ClientPrint(p, HUD_PRINTTALK, text); }
#endif
void CWeaponGabeSWEP::PrimaryAttack()
{
#ifndef CLIENT_DLL
    m_flNextPrimaryAttack = gpGlobals->curtime + 0.1f;
    if (EnsureScript()) ScriptEvent("PrimaryAttack");
#endif
}
void CWeaponGabeSWEP::SecondaryAttack()
{
#ifndef CLIENT_DLL
    m_flNextSecondaryAttack = gpGlobals->curtime + 0.1f;
    if (EnsureScript()) ScriptEvent("SecondaryAttack");
#endif
}
bool CWeaponGabeSWEP::Reload()
{
#ifndef CLIENT_DLL
    return EnsureScript() && ScriptEvent("Reload");
#else
    return false;
#endif
}
bool CWeaponGabeSWEP::Deploy()
{
    bool ok = BaseClass::Deploy();
#ifndef CLIENT_DLL
    if (ok && EnsureScript()) ScriptEvent("Deploy");
#endif
    return ok;
}
bool CWeaponGabeSWEP::Holster(CBaseCombatWeapon* next)
{
    bool ok = BaseClass::Holster(next);
#ifndef CLIENT_DLL
    if (ok) ScriptEvent("Holster");
#endif
    return ok;
}
void CWeaponGabeSWEP::ItemPostFrame()
{
#ifndef CLIENT_DLL
    CBasePlayer* p = ToBasePlayer(GetOwner()); if (!p || !p->IsAlive()) return;
    if (!GabePermissionAllowed(p, sbox_sweps, "Scripted weapons", (p->m_nButtons & (IN_ATTACK | IN_ATTACK2 | IN_RELOAD)) != 0)) return;
    if (!EnsureScript()) return;
    if (UsesClipsForAmmo1() && m_bInReload) CheckReload();
    if (!m_bInReload)
    {
        // No base firearm rules: scripts decide ammo, automatic fire, and effects.
        if ((p->m_nButtons & IN_ATTACK2) && m_flNextSecondaryAttack <= gpGlobals->curtime) SecondaryAttack();
        if ((p->m_nButtons & IN_ATTACK) && m_flNextPrimaryAttack <= gpGlobals->curtime) PrimaryAttack();
        if (p->m_afButtonPressed & IN_RELOAD) Reload();
    }
    ScriptEvent("Think");
    WeaponIdle();
#endif
}
#ifndef CLIENT_DLL
// Register once for the life of the server DLL. Never overwrite native factories.
static bool IsSWEPClass(const char* name)
{
    if (!name || Q_strnicmp(name, "weapon_", 7) || Q_strlen(name) >= 76 || Q_strlen(name) <= 7) return false;
    for (const char* c = name; *c; ++c) if (!((*c >= 'a' && *c <= 'z') || (*c >= '0' && *c <= '9') || *c == '_')) return false;
    return true;
}
static CUtlVector<CUtlString> g_SWEPClasses;
static bool IsRegisteredSWEP(const char* name)
{
    for (int i = 0; i < g_SWEPClasses.Count(); ++i) if (!Q_stricmp(name, g_SWEPClasses[i].String())) return true;
    return false;
}
static void RegisterSWEPs(bool verbose = false)
{
    FileFindHandle_t h;
    const char* file = filesystem->FindFirstEx("settings/sweps/*.txt", "MOD", &h);
    if (!file)
    {
        if (verbose) Warning("[SWEP] No definitions found in MOD: settings/sweps/*.txt\n");
        return;
    }
    while (file)
    {
        char name[128]; Q_strncpy(name, file, sizeof(name));
        int len = Q_strlen(name);
        if (!filesystem->FindIsDirectory(h) && len > 4 && !Q_stricmp(name + len - 4, ".txt"))
        {
            name[len - 4] = 0;
            char alias[128];
            if (Q_strnicmp(name, "weapon_", 7)) Q_snprintf(alias, sizeof(alias), "weapon_gabe_%s", name);
            else Q_strncpy(alias, name, sizeof(alias));
            char script[256]; Q_snprintf(script, sizeof(script), "scripts/%s.txt", alias);
            if (!IsSWEPClass(alias)) Warning("[SWEP] Invalid definition filename: %s.txt\n", name);
            else if (!IsRegisteredSWEP(alias))
            {
                if (!filesystem->FileExists(script, "MOD")) Warning("[SWEP] Missing native weapon data: %s (definition: %s.txt)\n", script, name);
                else if (EntityFactoryDictionary()->FindFactory(alias)) Warning("[SWEP] Existing classname: %s\n", alias);
                else
                {
                    char* stableName = new char[Q_strlen(alias) + 1]; Q_strcpy(stableName, alias);
                    new CEntityFactory<CWeaponGabeSWEP>(stableName);
                    g_SWEPClasses.AddToTail(CUtlString(alias));
                    Msg("[SWEP] Registered %s from %s.txt\n", alias, name);
                }
            }
            else if (verbose) Msg("[SWEP] Already registered: %s\n", alias);
        }
        file = filesystem->FindNext(h);
    }
    filesystem->FindClose(h);
    if (verbose) Msg("[SWEP] Total registered: %d\n", g_SWEPClasses.Count());
}
class CGabeSWEPSystem : public CAutoGameSystem
{
public:
    CGabeSWEPSystem() :CAutoGameSystem("GabeSWEPSystem") {}
    bool Init() override { RegisterSWEPs(); return true; }
    void LevelInitPreEntity() override { RegisterSWEPs(true); }
};
static CGabeSWEPSystem g_GabeSWEPSystem;
CON_COMMAND(gabe_swep_list, "List registered scripted weapon classnames.")
{
    Msg("[SWEP] Registered weapons: %d\n", g_SWEPClasses.Count());
    for (int i = 0; i < g_SWEPClasses.Count(); ++i) Msg("[SWEP] %s\n", g_SWEPClasses[i].String());
}
static ConVar gabe_swep_allowall("gabe_swep_allowall", "0", FCVAR_ARCHIVE, "Allow players to spawn installed SWEP definitions.");
CON_COMMAND(gabe_swep_spawn, "Spawn an installed SWEP: gabe_swep_spawn <weapon_classname>.txt")
{
    CBasePlayer* p = UTIL_GetCommandClient();
    if (!p || args.ArgC() != 2 || !SafeSWEPFile(args[1])) return;
    if (!gabe_swep_allowall.GetBool() && !UTIL_IsCommandIssuedByServerAdmin()) return;
    char name[128]; Q_strncpy(name, args[1], sizeof(name)); name[Q_strlen(name) - 4] = 0;
    // Older spawnlists used short names, e.g. test_pistol.txt.
    // Resolve only to a registered scripted weapon, never a native entity.
    if (!IsRegisteredSWEP(name) && Q_strnicmp(name, "weapon_", 7))
    {
        char alias[128];
        Q_snprintf(alias, sizeof(alias), "weapon_gabe_%s", name);
        if (IsRegisteredSWEP(alias)) Q_strncpy(name, alias, sizeof(name));
    }
    if (!IsRegisteredSWEP(name))
    {
        Warning("[SWEP] Unknown classname: %s (check matching settings/sweps and scripts files)\n", name);
        for (int i = 0; i < g_SWEPClasses.Count(); ++i)
            Msg("[SWEP] Available: %s\n", g_SWEPClasses[i].String());
        return;
    }
    trace_t tr; Vector start = p->EyePosition();
    UTIL_TraceLine(start, start + p->EyeDirection3D() * 1024, MASK_SOLID, p, COLLISION_GROUP_NONE, &tr);
    if (!tr.DidHit() || tr.startsolid || tr.allsolid || (tr.surface.flags & SURF_SKY)) return;
    if (!GabePermissionAllowed(p, sbox_sweps, "Scripted weapons", true, true)) return;
    if (!GabePermissionAllowed(p, sbox_spawning, "Entity spawning", true, true)) return;
    if (!GabeLimit_Check(p, GL_WEAPON)) return;
    CBaseEntity* e = CreateEntityByName(name); if (!e) return;
    e->SetAbsOrigin(tr.endpos + tr.plane.normal * 20); e->SetAbsAngles(QAngle(0, p->EyeAngles().y, 0));
    EHANDLE h = e; if (DispatchSpawn(e) < 0 || !h.Get() || h->IsMarkedForDeletion()) return;
    h->Activate();
    if (h.Get()) GabeLimit_Track(p, h.Get(), GL_WEAPON);
}
#endif
