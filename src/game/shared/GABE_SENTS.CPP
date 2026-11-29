// GabeMod scripted entities. Shared client/server, Source SDK 2013 MP.
#include "cbase.h"
#include "gabe_permissions.h"
#ifdef CLIENT_DLL
#include "c_baseanimating.h"
#include "tier0/memdbgon.h"

class C_GabeSent : public C_BaseAnimating
{
public:
    DECLARE_CLASS(C_GabeSent, C_BaseAnimating);
    DECLARE_CLIENTCLASS();
    C_GabeSent() { m_szSentDefinition[0] = m_szSentName[0] = 0; m_bSentEnabled = false; m_bSentScriptOnly = false; m_bSentBall = false; m_flSentBallSize = 0; }
    const char* GetDefinition() const { return m_szSentDefinition; }
    const char* DisplayName() const { return m_szSentName[0] ? m_szSentName : "Scripted Entity"; }
    bool IsEnabled() const { return m_bSentEnabled; }
    bool IsScriptOnly() const { return m_bSentScriptOnly; }
    bool IsBouncyBall() const { return m_bSentBall; }
    float GetBallSize() const { return m_flSentBallSize; }
    void OnDataChanged(DataUpdateType_t type) override
    {
        BaseClass::OnDataChanged(type);
        // Client-only presentation hooks can be added here.
    }
private:
    char m_szSentDefinition[128];
    char m_szSentName[128];
    bool m_bSentEnabled, m_bSentScriptOnly, m_bSentBall;
    float m_flSentBallSize;
};

IMPLEMENT_CLIENTCLASS_DT(C_GabeSent, DT_GabeSent, CGabeSent)
RecvPropString(RECVINFO(m_szSentDefinition)),
RecvPropString(RECVINFO(m_szSentName)),
RecvPropBool(RECVINFO(m_bSentEnabled)),
RecvPropBool(RECVINFO(m_bSentScriptOnly)),
RecvPropBool(RECVINFO(m_bSentBall)),
RecvPropFloat(RECVINFO(m_flSentBallSize)),
END_RECV_TABLE()

#else // GAME_DLL
#include "baseanimating.h"
#include "engine/ivmodelinfo.h"
#include "util.h"
#include <stdio.h>
#include "player.h"
#include "filesystem.h"
#include "tier1/KeyValues.h"
#include "vphysics_interface.h"
#include "gabe_undo.h"
#include "gabe_limits.h"
#include "physics.h"
#include "Sprite.h"
#include "vscript_shared.h"
#include "vscript/ivscript.h"
#include "tier0/memdbgon.h"

// Only a basename in settings/sents is accepted; never a path or script code.
static bool SentSafeFile(const char* s)
{
    if (!s) return false;
    int n = Q_strlen(s);
    if (n < 5 || n > 100 || Q_stricmp(s + n - 4, ".txt")) return false;
    for (int i = 0; i < n - 4; ++i)
    {
        char c = s[i];
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-')) return false;
    }
    return true;
}
static bool SentSafeAsset(const char* s, const char* prefix, const char* ext)
{
    if (!s || !*s || Q_strlen(s) >= 240 || Q_strnicmp(s, prefix, Q_strlen(prefix)) || Q_stristr(s, "..")) return false;
    int n = Q_strlen(s), e = Q_strlen(ext);
    if (n <= e || Q_stricmp(s + n - e, ext)) return false;
    for (const char* p = s; *p; ++p)
        if (!((*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z') || (*p >= '0' && *p <= '9') || *p == '_' || *p == '-' || *p == '/' || *p == '.')) return false;
    return true;
}
static float SentFloat(KeyValues* kv, const char* key, float def, float lo, float hi)
{
    float f = kv->GetFloat(key, def);
    return (f >= lo && f <= hi) ? f : (f < lo ? lo : (f > hi ? hi : def));
}

enum SentAction { SENT_NONE, SENT_HEAL, SENT_ARMOR, SENT_BOUNCE, SENT_TOGGLE, SENT_REMOVE, SENT_MESSAGE };
static int SentParseAction(const char* s)
{
    static const char* names[] = { "none","heal","armor","bounce","toggle","remove","message" };
    for (int i = 0; i < ARRAYSIZE(names); ++i) if (!Q_stricmp(s, names[i])) return i;
    Warning("[SENT] Unknown action: %s\n", s); return SENT_NONE;
}
class CGabeSent : public CBaseAnimating
{
public:
    DECLARE_CLASS(CGabeSent, CBaseAnimating);
    DECLARE_DATADESC();
    DECLARE_SERVERCLASS();
    DECLARE_ENT_SCRIPTDESC();
    CGabeSent() : m_iszDefinition(NULL_STRING), m_iszDisplayName(NULL_STRING), m_iszMessage(NULL_STRING), m_iszSound(NULL_STRING), m_iszVScript(NULL_STRING), m_iUseAction(0), m_iTouchAction(0), m_flAmount(25), m_flCooldown(1), m_flNextAction(0), m_flInterval(0.1f), m_flSpin(0), m_flLift(0), m_flLifetime(0), m_flExpire(0), m_bScriptLoaded(false), m_bScriptThink(false), m_bScriptUse(false), m_bScriptTouch(false), m_bScriptSpawn(false), m_bScriptDeath(false), m_flBounce(0.9f), m_flLastBounce(0), m_bCollisionPending(false), m_flCollisionSpeed(0), m_flEventDamage(0), m_iEventDamageType(0), m_bInRemove(false), m_bInDamage(false) { m_bSentEnabled = true; m_bSentScriptOnly = false; m_bSentBall = false; m_flSentBallSize = 32.0f; m_szSentDefinition.GetForModify()[0] = 0; m_szSentName.GetForModify()[0] = 0; }
    void Spawn() override;
    HSCRIPT APIActivator() { return m_hActivator.Get() ? ToHScript(m_hActivator.Get()) : NULL; }
    float APICollisionSpeed() { return m_flCollisionSpeed; }
    float APIEventDamage() { return m_flEventDamage; }
    int APIEventDamageType() { return m_iEventDamageType; }
    void APISetInterval(float seconds) { m_flInterval = clamp(seconds, 0.02f, 60.0f); }
    void APISetLifetime(float seconds) { m_flLifetime = clamp(seconds, 0.0f, 86400.0f); m_flExpire = gpGlobals->curtime + m_flLifetime; }
    void APISetEnabled(bool enabled) { m_bSentEnabled = enabled; }
    bool APIEnabled() { return m_bSentEnabled; }
    void APISetColor(int r, int g, int b, int a);
    bool APIForce(Vector force);
    bool APIVelocity(Vector velocity);
    bool APIFreeze(bool frozen);
    bool APIGravity(bool enabled);
    bool APIMass(float mass);
    float APIGetMass();
    bool APIHeal(HSCRIPT target, int amount, bool overheal);
    void APIRemove() { if (!m_bInRemove) UTIL_Remove(this); }
    void APIMessage(HSCRIPT target, const char* text);
    HSCRIPT APIFindPlayer(float radius);
    bool APISetAngularVelocity(Vector velocity);
    void APISetCooldown(float seconds) { m_flCooldown = clamp(seconds, 0.0f, 60.0f); }
    void APISetDamageable(bool enabled) { m_takedamage = enabled ? DAMAGE_YES : DAMAGE_NO; }

    void VPhysicsCollision(int index, gamevcollisionevent_t* event) override;
    int OnTakeDamage(const CTakeDamageInfo& info) override;
    void UpdateOnRemove() override;
    void Activate() override;
    void OnRestore() override;
    void SyncPresentation();
    int ObjectCaps() override { return BaseClass::ObjectCaps() | ((m_iUseAction != SENT_NONE || m_bScriptUse) ? FCAP_IMPULSE_USE : 0); }
    void Use(CBaseEntity* activator, CBaseEntity* caller, USE_TYPE useType, float value) override;
    void SentTouch(CBaseEntity* other);
    void SentThink();
    void Event_Killed(const CTakeDamageInfo& info) override;
    const char* DisplayName() const { return m_iszDisplayName != NULL_STRING ? STRING(m_iszDisplayName) : "Scripted Entity"; }
private:
    CNetworkVar(bool, m_bSentScriptOnly);
    bool m_bCollisionPending;
    float m_flCollisionSpeed, m_flEventDamage;
    int m_iEventDamageType;
    bool m_bInRemove, m_bInDamage;
    EHANDLE m_hActivator, m_hCollisionOther;
    CNetworkVar(bool, m_bSentBall);
    CNetworkVar(float, m_flSentBallSize);
    float m_flBounce, m_flLastBounce;
    EHANDLE m_hBallSprite;
    void Action(int action, CBaseEntity* activator);
    void Callback(const char* function, CBaseEntity* activator);
    string_t m_iszDefinition, m_iszDisplayName, m_iszMessage, m_iszSound, m_iszVScript;
    int m_iUseAction, m_iTouchAction;
    float m_flAmount, m_flCooldown, m_flNextAction, m_flInterval, m_flSpin, m_flLift, m_flLifetime, m_flExpire;
    CNetworkVar(bool, m_bSentEnabled);
    CNetworkString(m_szSentDefinition, 128);
    CNetworkString(m_szSentName, 128);
    bool m_bScriptLoaded, m_bScriptThink, m_bScriptUse, m_bScriptTouch, m_bScriptSpawn, m_bScriptDeath;
};
LINK_ENTITY_TO_CLASS(gabe_sent, CGabeSent);
IMPLEMENT_SERVERCLASS_ST(CGabeSent, DT_GabeSent)
SendPropString(SENDINFO(m_szSentDefinition)),
SendPropString(SENDINFO(m_szSentName)),
SendPropBool(SENDINFO(m_bSentEnabled)),
SendPropBool(SENDINFO(m_bSentScriptOnly)),
SendPropBool(SENDINFO(m_bSentBall)),
SendPropFloat(SENDINFO(m_flSentBallSize), 0, SPROP_NOSCALE),
END_SEND_TABLE()
BEGIN_DATADESC(CGabeSent)
DEFINE_FIELD(m_bSentScriptOnly, FIELD_BOOLEAN),
DEFINE_FIELD(m_bCollisionPending, FIELD_BOOLEAN),
DEFINE_FIELD(m_flCollisionSpeed, FIELD_FLOAT),
DEFINE_FIELD(m_hCollisionOther, FIELD_EHANDLE),
DEFINE_FIELD(m_bSentBall, FIELD_BOOLEAN),
DEFINE_FIELD(m_flSentBallSize, FIELD_FLOAT),
DEFINE_FIELD(m_flBounce, FIELD_FLOAT),
DEFINE_FIELD(m_flLastBounce, FIELD_TIME),
DEFINE_FIELD(m_hBallSprite, FIELD_EHANDLE),
DEFINE_KEYFIELD(m_iszDefinition, FIELD_STRING, "script"),
DEFINE_FIELD(m_iszDisplayName, FIELD_STRING),
DEFINE_FIELD(m_iszMessage, FIELD_STRING),
DEFINE_FIELD(m_iszSound, FIELD_STRING),
DEFINE_FIELD(m_iszVScript, FIELD_STRING),
DEFINE_FIELD(m_iUseAction, FIELD_INTEGER), DEFINE_FIELD(m_iTouchAction, FIELD_INTEGER),
DEFINE_FIELD(m_flAmount, FIELD_FLOAT), DEFINE_FIELD(m_flCooldown, FIELD_FLOAT),
DEFINE_FIELD(m_flNextAction, FIELD_TIME), DEFINE_FIELD(m_flInterval, FIELD_FLOAT),
DEFINE_FIELD(m_flSpin, FIELD_FLOAT), DEFINE_FIELD(m_flLift, FIELD_FLOAT),
DEFINE_FIELD(m_flLifetime, FIELD_FLOAT), DEFINE_FIELD(m_flExpire, FIELD_TIME),
DEFINE_FIELD(m_bSentEnabled, FIELD_BOOLEAN), DEFINE_FIELD(m_bScriptLoaded, FIELD_BOOLEAN),
DEFINE_FIELD(m_bScriptThink, FIELD_BOOLEAN), DEFINE_FIELD(m_bScriptUse, FIELD_BOOLEAN),
DEFINE_FIELD(m_bScriptTouch, FIELD_BOOLEAN), DEFINE_FIELD(m_bScriptSpawn, FIELD_BOOLEAN), DEFINE_FIELD(m_bScriptDeath, FIELD_BOOLEAN),
DEFINE_THINKFUNC(SentThink), DEFINE_ENTITYFUNC(SentTouch),
END_DATADESC()

void CGabeSent::Spawn()
{
    const char* file = STRING(m_iszDefinition);
    if (!SentSafeFile(file)) { Warning("[SENT] Expected script <name>.txt\n"); UTIL_Remove(this); return; }
    char path[256]; Q_snprintf(path, sizeof(path), "settings/sents/%s", file);
    KeyValues* kv = new KeyValues("ScriptedEntity");
    if (!kv->LoadFromFile(filesystem, path, "MOD")) { Warning("[SENT] Missing %s\n", path); kv->deleteThis(); UTIL_Remove(this); return; }
    const char* model = kv->GetString("model", "models/props_junk/watermelon01.mdl");
    if (!SentSafeAsset(model, "models/", ".mdl") || !filesystem->FileExists(model, "GAME"))
    {
        Warning("[SENT] Invalid model in %s\n", path); kv->deleteThis(); UTIL_Remove(this); return;
    }
    m_iszDisplayName = AllocPooledString(kv->GetString("name", file));
    SyncPresentation();
    m_iszMessage = AllocPooledString(kv->GetString("message", ""));
    m_iUseAction = SentParseAction(kv->GetString("on_use", "none"));
    m_iTouchAction = SentParseAction(kv->GetString("on_touch", "none"));
    m_flAmount = SentFloat(kv, "amount", 25, 0, 1000);
    m_flCooldown = SentFloat(kv, "cooldown", 1, 0.1f, 60);
    m_flInterval = SentFloat(kv, "think_interval", 0.1f, 0.05f, 60);
    m_flSpin = SentFloat(kv, "spin", 0, -360, 360);
    m_flLift = SentFloat(kv, "lift", 0, -10000, 10000);
    m_flLifetime = SentFloat(kv, "lifetime", 0, 0, 86400);
    m_bSentEnabled = kv->GetBool("enabled", true);
    m_bSentScriptOnly = kv->GetBool("script_only", false);
    m_bScriptThink = kv->GetBool("script_think", m_bSentScriptOnly);
    m_bScriptUse = kv->GetBool("script_use", m_bSentScriptOnly);
    m_bScriptTouch = kv->GetBool("script_touch", m_bSentScriptOnly);
    m_bScriptSpawn = kv->GetBool("script_spawn", m_bSentScriptOnly);
    m_bScriptDeath = kv->GetBool("script_death", m_bSentScriptOnly);
    const char* script = kv->GetString("vscript", "");
    // Only trusted server-installed definitions choose the optional VScript file.
    if (*script && SentSafeAsset(script, "gabe_sents/", ".nut")) m_iszVScript = AllocPooledString(script);
    const char* sound = kv->GetString("sound", "");
    if (*sound && SentSafeAsset(sound, "", ".wav"))
    {
        m_iszSound = AllocPooledString(sound); PrecacheSound(sound);
    }
    if (PrecacheModel(model) <= 0) { Warning("[SENT] Could not precache model in %s\n", path); kv->deleteThis(); UTIL_Remove(this); return; }
    SetModel(model);
    BaseClass::Spawn();
    const bool physics = kv->GetBool("physics", true);
    const bool gravity = kv->GetBool("gravity", true);
    const bool frozen = kv->GetBool("frozen", false);
    const bool trigger = kv->GetBool("trigger", false);
    const float mass = SentFloat(kv, "mass", 25, 1, 5000);
    int hp = clamp(kv->GetInt("health", 0), 0, 100000);
    int r = 255, g = 255, b = 255, a = 255;
    sscanf(kv->GetString("color", "255 255 255 255"), "%d %d %d %d", &r, &g, &b, &a);
    SetRenderColor(clamp(r, 0, 255), clamp(g, 0, 255), clamp(b, 0, 255), clamp(a, 0, 255));
    if (a < 255) SetRenderMode(kRenderTransColor);
    SetSkin(clamp(kv->GetInt("skin", 0), 0, 255));
    if (m_bSentScriptOnly) { m_iUseAction = SENT_NONE; m_iTouchAction = SENT_NONE; m_flSpin = m_flLift = 0; }
    m_bSentBall = !m_bSentScriptOnly && !Q_stricmp(kv->GetString("behavior", ""), "bouncy_ball");
    m_flSentBallSize = SentFloat(kv, "ball_size", 0, 0, 128);
    if (m_bSentBall && m_flSentBallSize == 0) m_flSentBallSize = random->RandomInt(16, 48);
    m_flSentBallSize = clamp(m_flSentBallSize.Get(), 4.0f, 128.0f);
    m_flBounce = SentFloat(kv, "bounce_retention", 0.9f, 0, 1);
    const char* ballSprite = "sprites/gabe_sent_ball.vmt";
    if (m_bSentBall) PrecacheModel(ballSprite);
    kv->deleteThis();
    if (m_bSentBall)
    {
        const float radius = m_flSentBallSize / 2.1f;
        SetSolid(SOLID_BBOX);
        SetCollisionBounds(Vector(-radius, -radius, -radius), Vector(radius, radius, radius));
        objectparams_t params = g_PhysDefaultObjectParams;
        params.pGameData = this;
        IPhysicsObject* p = physenv->CreateSphereObject(radius, physprops->GetSurfaceIndex("metal_bouncy"), GetAbsOrigin(), GetAbsAngles(), &params, false);
        if (!p) { UTIL_Remove(this); return; }
        VPhysicsSetObject(p);
        SetMoveType(MOVETYPE_VPHYSICS);
        p->SetMass(mass); p->EnableGravity(gravity); p->EnableMotion(!frozen);
        p->EnableDrag(false);
        if (!frozen) p->Wake();
        static const int colors[][3] = { {255,77,77},{77,255,77},{255,255,77},{51,77,255} };
        int color = random->RandomInt(0, 3);
        CSprite* sprite = CSprite::SpriteCreate(ballSprite, GetAbsOrigin(), false);
        if (!sprite) { UTIL_Remove(this); return; }
        sprite->SetParent(this);
        sprite->SetLocalOrigin(vec3_origin);
        sprite->SetTransparency(kRenderTransAlpha, colors[color][0], colors[color][1], colors[color][2], 255, kRenderFxNone);
        sprite->SetScale(m_flSentBallSize / 64.0f);
        sprite->TurnOn();
        m_hBallSprite = sprite;
        AddEffects(EF_NODRAW);
        m_iUseAction = SENT_HEAL;
    }
    else if (physics)
    {
        SetSolid(SOLID_VPHYSICS); SetMoveType(MOVETYPE_VPHYSICS);
        IPhysicsObject* p = VPhysicsInitNormal(SOLID_VPHYSICS, 0, false);
        if (!p) { Warning("[SENT] Model has no usable physics: %s\n", file); UTIL_Remove(this); return; }
        p->SetMass(mass); p->EnableGravity(gravity); p->EnableMotion(!frozen);
        if (!frozen) p->Wake();
    }
    else
    {
        SetMoveType(MOVETYPE_NONE); SetSolid(SOLID_BBOX);
        Vector mins, maxs; modelinfo->GetModelBounds(GetModel(), mins, maxs);
        UTIL_SetSize(this, mins, maxs);
    }
    if (trigger || m_iTouchAction != SENT_NONE || (m_bScriptTouch && !m_bSentScriptOnly)) AddSolidFlags(FSOLID_TRIGGER);
    SetTouch(&CGabeSent::SentTouch);
    SetHealth(hp); SetMaxHealth(hp); m_takedamage = m_bSentBall ? DAMAGE_EVENTS_ONLY : (hp > 0 ? DAMAGE_YES : (m_bSentScriptOnly ? DAMAGE_EVENTS_ONLY : DAMAGE_NO));
    if (m_flLifetime > 0) m_flExpire = gpGlobals->curtime + m_flLifetime;
    SetThink(&CGabeSent::SentThink); SetNextThink(gpGlobals->curtime + m_flInterval);
    Msg("[SENT] Loaded %s (%s)\n", file, DisplayName());
}
void CGabeSent::SyncPresentation()
{
    Q_strncpy(m_szSentDefinition.GetForModify(), STRING(m_iszDefinition), 128);
    Q_strncpy(m_szSentName.GetForModify(), DisplayName(), 128);
}

void CGabeSent::OnRestore()
{
    BaseClass::OnRestore();
    SyncPresentation();
}

void CGabeSent::Activate()
{
    BaseClass::Activate();
    if (IsMarkedForDeletion() || m_bScriptLoaded || m_iszVScript == NULL_STRING) return;
    m_bScriptLoaded = RunScriptFile(STRING(m_iszVScript));
    if (!m_bScriptLoaded) Warning("[SENT] VScript failed: %s\n", STRING(m_iszVScript));
    else if (m_bScriptSpawn) Callback(m_bSentScriptOnly ? "Initialize" : "OnGabeSpawn", this);
}
void CGabeSent::Callback(const char* fn, CBaseEntity* activator)
{
    if (!m_bScriptLoaded || IsMarkedForDeletion()) return;
    EHANDLE previous = m_hActivator;
    m_hActivator = activator;
    // Preserve the legacy I/O callback path. New scripts use GetActivator().
    if (m_bSentScriptOnly) CallScriptFunction(fn, NULL, true);
    else {
        variant_t value; value.SetString(AllocPooledString(fn));
        AcceptInput("CallScriptFunction", activator, this, value, 0);
    }
    m_hActivator = previous;
}
void CGabeSent::Action(int action, CBaseEntity* activator)
{
    if (!activator || !activator->IsPlayer()) return;
    CBasePlayer* p = ToBasePlayer(activator);
    if (!p || !p->IsAlive()) return;
    if (action == SENT_TOGGLE) m_bSentEnabled = !m_bSentEnabled;
    else if (!m_bSentEnabled) return;
    switch (action)
    {
    case SENT_HEAL: p->TakeHealth(m_flAmount, DMG_GENERIC); break;
    case SENT_ARMOR: p->SetArmorValue(clamp(p->ArmorValue() + (int)m_flAmount, 0, MAX(100, p->ArmorValue()))); break;
    case SENT_BOUNCE: { Vector v = p->GetAbsVelocity(); v.z = MAX(v.z, m_flAmount); p->SetAbsVelocity(v); break; }
    case SENT_MESSAGE: if (m_iszMessage != NULL_STRING) ClientPrint(p, HUD_PRINTTALK, STRING(m_iszMessage)); break;
    case SENT_REMOVE: UTIL_Remove(this); break;
    default: break;
    }
    if (action != SENT_NONE && !IsMarkedForDeletion() && m_iszSound != NULL_STRING) EmitSound(STRING(m_iszSound));
}
void CGabeSent::Use(CBaseEntity* a, CBaseEntity* c, USE_TYPE t, float v)
{
    if (!a || !a->IsPlayer() || !a->IsAlive() || gpGlobals->curtime < m_flNextAction || IsMarkedForDeletion()) return;
    if (m_bSentBall)
    {
        a->SetHealth(a->GetHealth() + 5);
        UTIL_Remove(this);
        return;
    }
    m_flNextAction = gpGlobals->curtime + m_flCooldown;
    Action(m_iUseAction, a); if (m_bScriptUse && m_bSentEnabled) Callback(m_bSentScriptOnly ? "Use" : "OnGabeUse", a);
}
void CGabeSent::SentTouch(CBaseEntity* other)
{
    if ((m_iTouchAction == SENT_NONE && !m_bScriptTouch) || !other || (!m_bSentScriptOnly && (!other->IsPlayer() || !other->IsAlive())) || gpGlobals->curtime < m_flNextAction || IsMarkedForDeletion()) return;
    m_flNextAction = gpGlobals->curtime + m_flCooldown;
    Action(m_iTouchAction, other); if (m_bScriptTouch && m_bSentEnabled) Callback(m_bSentScriptOnly ? "Touch" : "OnGabeTouch", other);
}
void CGabeSent::SentThink()
{
    if (m_bSentScriptOnly && m_bCollisionPending) {
        m_bCollisionPending = false;
        Callback("PhysicsCollide", m_hCollisionOther.Get());
        if (IsMarkedForDeletion()) return;
    }
    if (m_flLifetime > 0 && gpGlobals->curtime >= m_flExpire) { UTIL_Remove(this); return; }
    if (m_bSentEnabled)
    {
        IPhysicsObject* p = VPhysicsGetObject();
        if (p && p->IsMoveable() && m_flLift != 0) { p->ApplyForceCenter(Vector(0, 0, m_flLift)); p->Wake(); }
        if (!p && m_flSpin != 0) { QAngle a = GetAbsAngles(); a.y = AngleNormalize(a.y + m_flSpin * m_flInterval); SetAbsAngles(a); }
        if (m_bScriptThink) Callback(m_bSentScriptOnly ? "Think" : "OnGabeThink", this);
    }
    if (!IsMarkedForDeletion()) SetNextThink(gpGlobals->curtime + m_flInterval);
}
void CGabeSent::UpdateOnRemove()
{
    if (m_bSentScriptOnly && m_bScriptLoaded && !m_bInRemove) { m_bInRemove = true; CallScriptFunction("OnRemove", NULL, true); }
    if (m_hBallSprite.Get()) UTIL_Remove(m_hBallSprite.Get());
    BaseClass::UpdateOnRemove();
}
int CGabeSent::OnTakeDamage(const CTakeDamageInfo& info)
{
    if (m_bSentScriptOnly) {
        if (m_bInDamage || IsMarkedForDeletion()) return 0;
        m_bInDamage = true;
        m_flEventDamage = info.GetDamage(); m_iEventDamageType = info.GetDamageType();
        Callback("OnTakeDamage", info.GetAttacker());
        m_bInDamage = false;
        // Script-only entities choose their own damage and health behavior.
        return 1;
    }
    if (!m_bSentBall) return BaseClass::OnTakeDamage(info);
    VPhysicsTakeDamage(info);
    return 1;
}
void CGabeSent::VPhysicsCollision(int index, gamevcollisionevent_t* event)
{
    BaseClass::VPhysicsCollision(index, event);
    if (m_bSentScriptOnly && m_bSentEnabled && event && index >= 0 && index < 2 && !IsMarkedForDeletion()) {
        // Defer script callbacks outside the physics simulation. Keep the strongest pending collision.
        if (!m_bCollisionPending || event->collisionSpeed > m_flCollisionSpeed) {
            m_flCollisionSpeed = event->collisionSpeed;
            m_hCollisionOther = event->pObjects[1 - index] ? static_cast<CBaseEntity*>(event->pObjects[1 - index]->GetGameData()) : NULL;
            m_bCollisionPending = true;
        }
        return;
    }
    if (!m_bSentBall || !m_bSentEnabled || !event || IsMarkedForDeletion()) return;
    IPhysicsObject* p = event->pObjects[index];
    if (!p || !p->IsMoveable() || (p->GetGameFlags() & FVPHYSICS_PLAYER_HELD)) return;
    float speed = MAX(event->preVelocity[index].Length(), event->collisionSpeed);
    Vector velocity;
    p->GetVelocity(&velocity, NULL);
    float current = VectorNormalize(velocity);
    if (current > 0.01f && speed > 30.0f)
    {
        velocity *= MIN(2500.0f, MAX(current, speed) * m_flBounce);
        p->SetVelocity(&velocity, NULL);
    }
    if (speed > 60 && gpGlobals->curtime - m_flLastBounce > 0.2f)
    {
        m_flLastBounce = gpGlobals->curtime;
        if (m_iszSound != NULL_STRING) EmitSound(STRING(m_iszSound));
    }
}
void CGabeSent::Event_Killed(const CTakeDamageInfo& info)
{
    m_takedamage = DAMAGE_NO;
    if (m_bScriptDeath) Callback(m_bSentScriptOnly ? "OnDeath" : "OnGabeDeath", info.GetAttacker());
    UTIL_Remove(this);
}


BEGIN_ENT_SCRIPTDESC(CGabeSent, CBaseAnimating, "GabeMod scripted entity primitives")
DEFINE_SCRIPTFUNC_NAMED(APIActivator, "GetActivator", "SENT primitive: GetActivator")
DEFINE_SCRIPTFUNC_NAMED(APICollisionSpeed, "GetCollisionSpeed", "SENT primitive: GetCollisionSpeed")
DEFINE_SCRIPTFUNC_NAMED(APIEventDamage, "GetEventDamage", "SENT primitive: GetEventDamage")
DEFINE_SCRIPTFUNC_NAMED(APIEventDamageType, "GetEventDamageType", "SENT primitive: GetEventDamageType")
DEFINE_SCRIPTFUNC_NAMED(APISetInterval, "SetThinkInterval", "SENT primitive: SetThinkInterval")
DEFINE_SCRIPTFUNC_NAMED(APISetLifetime, "SetLifetime", "SENT primitive: SetLifetime")
DEFINE_SCRIPTFUNC_NAMED(APISetEnabled, "SetEnabled", "SENT primitive: SetEnabled")
DEFINE_SCRIPTFUNC_NAMED(APIEnabled, "IsEnabled", "SENT primitive: IsEnabled")
DEFINE_SCRIPTFUNC_NAMED(APISetColor, "SetColor", "SENT primitive: SetColor")
DEFINE_SCRIPTFUNC_NAMED(APIForce, "ApplyForce", "SENT primitive: ApplyForce")
DEFINE_SCRIPTFUNC_NAMED(APIVelocity, "SetPhysicsVelocity", "SENT primitive: SetPhysicsVelocity")
DEFINE_SCRIPTFUNC_NAMED(APIFreeze, "FreezePhysics", "SENT primitive: FreezePhysics")
DEFINE_SCRIPTFUNC_NAMED(APIGravity, "EnableGravity", "SENT primitive: EnableGravity")
DEFINE_SCRIPTFUNC_NAMED(APIMass, "SetPhysicsMass", "SENT primitive: SetPhysicsMass")
DEFINE_SCRIPTFUNC_NAMED(APIGetMass, "GetPhysicsMass", "SENT primitive: GetPhysicsMass")
DEFINE_SCRIPTFUNC_NAMED(APIHeal, "HealPlayer", "SENT primitive: HealPlayer")
DEFINE_SCRIPTFUNC_NAMED(APIRemove, "RemoveSelf", "SENT primitive: RemoveSelf")
DEFINE_SCRIPTFUNC_NAMED(APIMessage, "MessagePlayer", "SENT primitive: MessagePlayer")
DEFINE_SCRIPTFUNC_NAMED(APIFindPlayer, "FindNearestPlayer", "SENT primitive: FindNearestPlayer")
DEFINE_SCRIPTFUNC_NAMED(APISetAngularVelocity, "SetPhysicsAngularVelocity", "SENT primitive: SetPhysicsAngularVelocity")
DEFINE_SCRIPTFUNC_NAMED(APISetCooldown, "SetUseCooldown", "SENT primitive: SetUseCooldown")
DEFINE_SCRIPTFUNC_NAMED(APISetDamageable, "SetDamageable", "SENT primitive: SetDamageable")
END_SCRIPTDESC();
void CGabeSent::APISetColor(int r, int g, int b, int a)
{
    SetRenderColor(clamp(r, 0, 255), clamp(g, 0, 255), clamp(b, 0, 255), clamp(a, 0, 255));
    SetRenderMode(a < 255 ? kRenderTransColor : kRenderNormal);
}
static bool SentLimitVector(Vector& v, float limit)
{
    if (!v.IsValid()) return false;
    float length = v.Length(); if (length > limit) v *= limit / length;
    return true;
}
bool CGabeSent::APIForce(Vector v) { IPhysicsObject* p = VPhysicsGetObject(); if (!p || !p->IsMoveable() || !SentLimitVector(v, 100000)) return false; p->ApplyForceCenter(v); p->Wake(); return true; }
bool CGabeSent::APIVelocity(Vector v) { IPhysicsObject* p = VPhysicsGetObject(); if (!p || !p->IsMoveable() || !SentLimitVector(v, 4000)) return false; p->SetVelocity(&v, NULL); p->Wake(); return true; }
bool CGabeSent::APISetAngularVelocity(Vector v) { IPhysicsObject* p = VPhysicsGetObject(); if (!p || !p->IsMoveable() || !SentLimitVector(v, 3600)) return false; p->SetVelocity(NULL, &v); p->Wake(); return true; }
bool CGabeSent::APIFreeze(bool frozen) { IPhysicsObject* p = VPhysicsGetObject(); if (!p) return false; p->EnableMotion(!frozen); if (!frozen) p->Wake(); return true; }
bool CGabeSent::APIGravity(bool enabled) { IPhysicsObject* p = VPhysicsGetObject(); if (!p) return false; p->EnableGravity(enabled); if (p->IsMoveable()) p->Wake(); return true; }
bool CGabeSent::APIMass(float mass) { IPhysicsObject* p = VPhysicsGetObject(); if (!p) return false; p->SetMass(clamp(mass, 1.0f, 5000.0f)); return true; }
float CGabeSent::APIGetMass() { IPhysicsObject* p = VPhysicsGetObject(); return p ? p->GetMass() : 0.0f; }
bool CGabeSent::APIHeal(HSCRIPT target, int amount, bool overheal) { CBasePlayer* p = ToBasePlayer(ToEnt(target)); if (!p || !p->IsAlive()) return false; amount = clamp(amount, 0, 1000); if (overheal) p->SetHealth(MIN(100000, p->GetHealth() + amount)); else p->TakeHealth(amount, DMG_GENERIC); return true; }
void CGabeSent::APIMessage(HSCRIPT target, const char* text) { CBasePlayer* p = ToBasePlayer(ToEnt(target)); if (p && text) ClientPrint(p, HUD_PRINTTALK, text); }
HSCRIPT CGabeSent::APIFindPlayer(float radius) { CBasePlayer* best = NULL; float range = clamp(radius, 0.0f, 4096.0f); float bestDist = range * range; for (int i = 1; i <= gpGlobals->maxClients; ++i) { CBasePlayer* p = UTIL_PlayerByIndex(i); if (!p || !p->IsAlive()) continue; float d = (p->GetAbsOrigin() - GetAbsOrigin()).LengthSqr(); if (d < bestDist) { best = p; bestDist = d; } } return best ? ToHScript(best) : NULL; }

// Optional multiplayer-friendly spawnmenu entry point. Native ent_create also works.
static ConVar gabe_sent_allowall("gabe_sent_allowall", "0", FCVAR_ARCHIVE, "Allow non-admin players to spawn installed scripted entities.");
CON_COMMAND(gabe_sent_spawn, "Spawn an installed scripted entity: gabe_sent_spawn <name>.txt")
{
    CBasePlayer* player = UTIL_GetCommandClient();
    if (!player || args.ArgC() != 2 || !SentSafeFile(args[1])) { Msg("Usage: gabe_sent_spawn <name>.txt\n"); return; }
    if (!gabe_sent_allowall.GetBool() && !UTIL_IsCommandIssuedByServerAdmin()) { ClientPrint(player, HUD_PRINTTALK, "Scripted entity spawning is restricted."); return; }
    Vector start = player->EyePosition(); trace_t tr;
    UTIL_TraceLine(start, start + player->EyeDirection3D() * 1024.0f, MASK_SOLID, player, COLLISION_GROUP_NONE, &tr);
    if (!tr.DidHit() || tr.startsolid || tr.allsolid || (tr.surface.flags & SURF_SKY)) return;
    if (!GabePermissionAllowed(player, sbox_sents, "Scripted entities", true, true)) return;
    if (!GabePermissionAllowed(player, sbox_spawning, "Entity spawning", true, true)) return;
    if (!GabeLimit_Check(player, GL_SENT)) return;
    CGabeSent* e = static_cast<CGabeSent*>(CreateEntityByName("gabe_sent"));
    if (!e) return;
    e->KeyValue("script", args[1]); e->SetAbsOrigin(tr.endpos + tr.plane.normal * 16.0f);
    EHANDLE handle = e;
    if (DispatchSpawn(e) < 0 || !handle.Get() || e->IsMarkedForDeletion()) return;
    Vector mins, maxs; e->CollisionProp()->WorldSpaceAABB(&mins, &maxs);
    mins -= e->GetAbsOrigin(); maxs -= e->GetAbsOrigin();
    Vector n = tr.plane.normal;
    Vector support(n.x >= 0 ? mins.x : maxs.x, n.y >= 0 ? mins.y : maxs.y, n.z >= 0 ? mins.z : maxs.z);
    Vector pos = tr.endpos + n * (2 - DotProduct(support, n));
    bool placed = false;
    for (int i = 0; i <= 32; ++i)
    {
        Vector candidate = pos + n * (i * 4.0f); trace_t check;
        UTIL_TraceHull(candidate, candidate, mins, maxs, MASK_SOLID, e, COLLISION_GROUP_NONE, &check);
        if (check.startsolid || check.allsolid) continue;
        Vector zero = vec3_origin; e->Teleport(&candidate, NULL, &zero); placed = true; break;
    }
    if (!placed) { UTIL_Remove(e); ClientPrint(player, HUD_PRINTTALK, "No room for scripted entity."); return; }
    e->Activate();
    if (handle.Get() && !e->IsMarkedForDeletion()) { GabeLimit_Track(player, e, GL_SENT); GabeUndo_AddEntity(player, e, e->DisplayName()); }
}

#endif // CLIENT_DLL
