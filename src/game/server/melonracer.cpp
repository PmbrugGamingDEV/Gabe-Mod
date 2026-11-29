#include "cbase.h"
#include "igamesystem.h"
#include "triggers.h"
#include "props.h"
#include "physics.h"
#include "in_buttons.h"
#include "vphysics_interface.h"
#include "usermessages.h"
#include "tier0/memdbgon.h"

// Server-only classic-style MelonRacer for HL2MP.
ConVar gabeplus_melonracer("gabeplus_melonracer", "0", FCVAR_NOTIFY);
ConVar mr_laps("mr_laps", "3", FCVAR_NOTIFY, "Laps per race", true, 1, true, 20);
ConVar mr_speed("mr_speed", "420", FCVAR_NONE, "Maximum driven horizontal speed", true, 50, true, 1500);
ConVar mr_accel("mr_accel", "900", FCVAR_NONE, "Drive acceleration", true, 100, true, 4000);
ConVar mr_jump("mr_jump", "230", FCVAR_NONE, "Jump velocity", true, 0, true, 600);
ConVar mr_checkpoint_radius("mr_checkpoint_radius", "96", FCVAR_NONE, "Checkpoint sphere radius", true, 24, true, 512);
ConVar mr_camera_distance("mr_camera_distance", "140", FCVAR_NONE, "Camera distance", true, 60, true, 400);
ConVar mr_break_speed("mr_break_speed", "650", FCVAR_NONE, "Relative collision speed that breaks a racing melon", true, 100, true, 3000);
ConVar mr_melon_health("mr_melon_health", "20", FCVAR_NONE, "Melon health", true, 1, true, 1000);
ConVar mr_respawn_delay("mr_respawn_delay", "1.0", FCVAR_NONE, "Seconds before recovery", true, 0, true, 10);
static const char* MR_MODEL = "models/props_junk/watermelon01.mdl";
static const int MR_MAX = 64;

class CMRCheckpoint : public CBaseTrigger
{
public:
    DECLARE_CLASS(CMRCheckpoint, CBaseTrigger);
    DECLARE_DATADESC();
    void Spawn();
    void RaceTouch(CBaseEntity* other);
    void StartTouch(CBaseEntity* other) { BaseClass::StartTouch(other); if (PassesTriggerFilters(other)) RaceTouch(other); }
    void Passed(CBaseEntity* melon) { m_OnPassed.FireOutput(melon, this); }
    int m_iOrder;
    string_t m_iszRespawn;
    COutputEvent m_OnPassed;
};
LINK_ENTITY_TO_CLASS(mr_checkpoint, CMRCheckpoint);
BEGIN_DATADESC(CMRCheckpoint)
DEFINE_KEYFIELD(m_iOrder, FIELD_INTEGER, "order"),
DEFINE_KEYFIELD(m_iszRespawn, FIELD_STRING, "respawn"),
DEFINE_OUTPUT(m_OnPassed, "OnPassed"),
END_DATADESC()
void CMRCheckpoint::Spawn()
{
    BaseClass::Spawn();
    // SF_TRIGGER_ALLOW_ALL: physics props must enter the trigger.
    AddSpawnFlags(64);
    InitTrigger();

}

class CMRSpawn : public CPointEntity { public: DECLARE_CLASS(CMRSpawn, CPointEntity); };
class CMRRespawn : public CPointEntity { public: DECLARE_CLASS(CMRRespawn, CPointEntity); };
LINK_ENTITY_TO_CLASS(mr_spawn, CMRSpawn);
LINK_ENTITY_TO_CLASS(mr_respawn, CMRRespawn);

class CMRMelon : public CPhysicsProp
{
public:
    DECLARE_CLASS(CMRMelon, CPhysicsProp);
    void VPhysicsCollision(int index, gamevcollisionevent_t* event);
    bool m_bRaceImpact;
    void Spawn() { m_bRaceImpact = false; BaseClass::Spawn(); }
};
LINK_ENTITY_TO_CLASS(mr_melon, CMRMelon);

struct MRRacer
{
    EHANDLE player, melon;
    Vector start, safe, last;
    int lap, next, buttons, place;
    float jumpAt, hudAt, finish, respawnAt, lapStart, lastLap, bestLap;
    bool active;
    MRRacer() { Clear(); }
    void Clear() { player = NULL; melon = NULL; start.Init(0, 0, 0); safe.Init(0, 0, 0); last.Init(0, 0, 0); lap = 0; next = 0; buttons = 0; place = 0; jumpAt = 0; hudAt = 0; finish = 0; lapStart = 0; lastLap = 0; bestLap = 0; respawnAt = -1; active = false; }
};

class CMelonRace : public CAutoGameSystemPerFrame
{
public:
    CMelonRace() : CAutoGameSystemPerFrame("GabeMelonRace") { Reset(); }
    void Reset() { count = 0; starts = 0; brushTrack = false; for (int j = 0; j < MR_MAX; ++j) checkpointEntities[j] = NULL; running = false; startAt = 0; finished = 0; totalLaps = 3; for (int i = 0; i < MR_MAX; ++i) racers[i].Clear(); }
    virtual void LevelInitPreEntity() { Reset(); CBaseEntity::PrecacheModel(MR_MODEL); }
    virtual void LevelShutdownPreEntity() { Reset(); }
    virtual void FrameUpdatePostEntityThink();
    void Start();
    void Stop();
    void AddMarker(CBasePlayer* p, bool grid);
    void ClearTrack() { if (!running) { count = 0; starts = 0; brushTrack = false; for (int i = 0; i < MR_MAX; ++i) checkpointEntities[i] = NULL; } }
    void ReadMap();
    void Leave(MRRacer& r, bool respawn);
    bool Join(CBasePlayer* p, int slot, int grid);
    bool SpawnMelon(MRRacer& r, const Vector& pos);
    void Update(MRRacer& r, CBasePlayer* p);
    void Recover(MRRacer& r);
    void HitCheckpoint(CMRCheckpoint* cp, CBaseEntity* melon);
    void Advance(MRRacer& r, CBaseEntity* melon, const Vector& safe, CMRCheckpoint* cp);
    int Rank(const MRRacer& r);
    void SendHUD(MRRacer& r, CBasePlayer* p);
private:
    MRRacer racers[MR_MAX];
    Vector checkpoints[MR_MAX], gridPoints[MR_MAX];
    EHANDLE checkpointEntities[MR_MAX];
    bool brushTrack;
    int count, starts, finished, totalLaps;
    bool running;
    float startAt;
};
static CMelonRace g_MelonRace;

void CMelonRace::ReadMap()
{
    char name[64];
    if (!count) {
        CBaseEntity* e = NULL;
        int highest = 0, found = 0;
        bool valid = true;
        while ((e = gEntList.FindEntityByClassname(e, "mr_checkpoint")) != NULL) {
            CMRCheckpoint* cp = static_cast<CMRCheckpoint*>(e);
            int n = cp->m_iOrder - 1;
            if (n < 0 || n >= MR_MAX || checkpointEntities[n].Get()) { valid = false; continue; }
            checkpointEntities[n] = cp;
            checkpoints[n] = cp->WorldSpaceCenter();
            if (n + 1 > highest) highest = n + 1;
            ++found;
        }
        if (highest || !valid) {
            if (!valid || found != highest) {
                Msg("MelonRacer: checkpoint orders must be unique and contiguous from 1.\n");
                for (int i = 0; i < MR_MAX; ++i) checkpointEntities[i] = NULL;
                return;
            }
            count = highest; brushTrack = true;
        }
    }
    if (!count) for (int i = 1; i <= MR_MAX; ++i) {
        Q_snprintf(name, sizeof(name), "mr_cp_%d", i);
        CBaseEntity* e = gEntList.FindEntityByName(NULL, name);
        if (!e) break;
        checkpoints[count++] = e->GetAbsOrigin();
    }
    if (!starts) {
        CBaseEntity* e = NULL;
        while (starts < MR_MAX && (e = gEntList.FindEntityByClassname(e, "mr_spawn")) != NULL)
            gridPoints[starts++] = e->GetAbsOrigin();
    }
    if (!starts) for (int i = 1; i <= MR_MAX; ++i) {
        Q_snprintf(name, sizeof(name), "mr_start_%d", i);
        CBaseEntity* e = gEntList.FindEntityByName(NULL, name);
        if (!e) break;
        gridPoints[starts++] = e->GetAbsOrigin();
    }
}
void CMelonRace::AddMarker(CBasePlayer* p, bool grid)
{
    if (!p || running || brushTrack) return;
    int& n = grid ? starts : count;
    if (n >= MR_MAX) return;
    Vector pos = p->GetAbsOrigin(); pos.z += 20;
    if (grid) gridPoints[n] = pos; else checkpoints[n] = pos;
    ++n;
    Msg("MelonRacer: %s %d at %.0f %.0f %.0f\n", grid ? "start" : "checkpoint", n, pos.x, pos.y, pos.z);
}
bool CMelonRace::SpawnMelon(MRRacer& r, const Vector& pos)
{
    CBaseEntity* e = CreateEntityByName("mr_melon");
    if (!e) return false;
    e->KeyValue("model", MR_MODEL);
    e->KeyValue("spawnflags", "0");
    e->SetAbsOrigin(pos);
    e->KeyValue("forcetoenablemotion", "0");
    if (DispatchSpawn(e) < 0) return false;
    e->Activate();
    IPhysicsObject* obj = e->VPhysicsGetObject();
    if (!obj) { UTIL_Remove(e); return false; }
    e->m_takedamage = DAMAGE_YES;
    e->SetHealth(mr_melon_health.GetInt());
    obj->Wake();
    r.melon = e; r.last = pos; r.respawnAt = -1;
    return true;
}
bool CMelonRace::Join(CBasePlayer* p, int slot, int grid)
{
    MRRacer& r = racers[slot]; r.Clear(); r.player = p;
    r.start = gridPoints[grid % starts];
    r.safe = r.start;
    if (!SpawnMelon(r, r.start)) { r.Clear(); return false; }
    p->RemoveAllItems(false);
    p->AddEffects(EF_NODRAW);
    p->SetSolid(SOLID_NONE);
    p->SetMoveType(MOVETYPE_NONE);
    p->m_takedamage = DAMAGE_NO;
    r.active = true;
    return true;
}
void CMelonRace::Leave(MRRacer& r, bool respawn)
{
    CBasePlayer* p = ToBasePlayer(r.player.Get());
    if (r.melon.Get()) UTIL_Remove(r.melon.Get());
    if (p && r.active) {
        CSingleUserRecipientFilter filter(p); filter.MakeReliable();
        UserMessageBegin(filter, "MelonRaceHUD"); WRITE_BYTE(0); MessageEnd();
        p->RemoveEffects(EF_NODRAW);
        p->SetSolid(SOLID_BBOX);
        p->SetMoveType(MOVETYPE_WALK);
        p->m_takedamage = DAMAGE_YES;
        if (respawn && p->IsAlive()) p->Spawn();
    }
    r.Clear();
}
void CMelonRace::Stop()
{
    running = false;
    for (int i = 0; i < MR_MAX; ++i) if (racers[i].active) Leave(racers[i], true);
    Msg("MelonRacer: race stopped.\n");
}
void CMelonRace::Start()
{
    if (!gabeplus_melonracer.GetBool()) { Msg("Enable gabeplus_melonracer first.\n"); return; }
    if (running) Stop();
    ReadMap();
    if (count < 2 || !starts) { Msg("MelonRacer needs at least two checkpoints and one start.\n"); return; }
    finished = 0; totalLaps = mr_laps.GetInt();
    int n = 0;
    for (int i = 1; i <= gpGlobals->maxClients && i <= MR_MAX; ++i) {
        CBasePlayer* p = UTIL_PlayerByIndex(i);
        if (!p || !p->IsAlive() || p->GetTeamNumber() == TEAM_SPECTATOR) continue;
        if (n >= starts) { ClientPrint(p, HUD_PRINTTALK, "MelonRacer: no free grid spot."); continue; }
        if (Join(p, i - 1, n)) ++n;
    }
    if (!n) { Msg("MelonRacer: no eligible racers.\n"); return; }
    startAt = gpGlobals->curtime + 3.0f; running = true;
    for (int i = 0; i < MR_MAX; ++i) if (racers[i].active) racers[i].lapStart = startAt;
    Msg("MelonRacer: %d racers, %d laps.\n", n, totalLaps);
}
void CMelonRace::Recover(MRRacer& r)
{
    if (r.melon.Get()) UTIL_Remove(r.melon.Get());
    r.melon = NULL;
    r.respawnAt = gpGlobals->curtime + mr_respawn_delay.GetFloat();
}
void CMRMelon::VPhysicsCollision(int index, gamevcollisionevent_t* event)
{
    BaseClass::VPhysicsCollision(index, event);
    // Defer damage until the game-system update, outside VPhysics.
    if (event->collisionSpeed >= mr_break_speed.GetFloat()) m_bRaceImpact = true;
}
void CMRCheckpoint::RaceTouch(CBaseEntity* other)
{
    if (other) g_MelonRace.HitCheckpoint(this, other);
}
void CMelonRace::HitCheckpoint(CMRCheckpoint* cp, CBaseEntity* melon)
{
    if (!running || !brushTrack || gpGlobals->curtime < startAt) return;
    for (int i = 0; i < MR_MAX; ++i) {
        MRRacer& r = racers[i];
        if (!r.active || r.place || r.melon.Get() != melon || checkpointEntities[r.next].Get() != cp) continue;
        Vector safe = melon->GetAbsOrigin();
        if (cp->m_iszRespawn != NULL_STRING) {
            CBaseEntity* marker = gEntList.FindEntityByName(NULL, STRING(cp->m_iszRespawn));
            if (marker) safe = marker->GetAbsOrigin();
        }
        Advance(r, melon, safe, cp);
        return;
    }
}
void CMelonRace::Advance(MRRacer& r, CBaseEntity* melon, const Vector& safe, CMRCheckpoint* cp)
{
    r.safe = safe; ++r.next;
    if (r.next >= count) {
        r.next = 0; ++r.lap;
        r.lastLap = gpGlobals->curtime - r.lapStart;
        if (r.bestLap <= 0 || r.lastLap < r.bestLap) r.bestLap = r.lastLap;
        r.lapStart = gpGlobals->curtime;
        if (r.lap >= totalLaps) {
            r.place = ++finished; r.finish = gpGlobals->curtime - startAt;
            CBasePlayer* p = ToBasePlayer(r.player.Get());
            if (p) { char msg[160]; Q_snprintf(msg, sizeof(msg), "%s finished #%d in %.2f seconds!", p->GetPlayerName(), r.place, r.finish); UTIL_ClientPrintAll(HUD_PRINTTALK, msg); }
        }
    }
    if (cp) cp->Passed(melon);
}
int CMelonRace::Rank(const MRRacer& r)
{
    if (r.place) return r.place;
    int rank = 1;
    int progress = r.lap * count + r.next;
    for (int i = 0; i < MR_MAX; ++i) {
        const MRRacer& o = racers[i];
        if (!o.active || &o == &r) continue;
        int other = o.lap * count + o.next;
        if (o.place || other > progress) ++rank;
        else if (other == progress && o.melon.Get() && r.melon.Get()) {
            float a = (o.melon.Get()->GetAbsOrigin() - checkpoints[r.next]).LengthSqr();
            float b = (r.melon.Get()->GetAbsOrigin() - checkpoints[r.next]).LengthSqr();
            if (a < b) ++rank;
        }
    }
    return rank;
}
void CMelonRace::Update(MRRacer& r, CBasePlayer* p)
{
    CBaseEntity* e = r.melon.Get();
    if (!e || e->GetHealth() <= 0 || e->IsMarkedForDeletion()) {
        if (r.respawnAt < 0) {
            if (e && !e->IsMarkedForDeletion()) UTIL_Remove(e);
            r.melon = NULL; r.respawnAt = gpGlobals->curtime + mr_respawn_delay.GetFloat();

        }
        if (gpGlobals->curtime >= r.respawnAt && !SpawnMelon(r, r.safe)) r.respawnAt = gpGlobals->curtime + 1.0f;
        return;
    }
    CMRMelon* melon = static_cast<CMRMelon*>(e);
    if (melon->m_bRaceImpact) {
        melon->m_bRaceImpact = false;
        CTakeDamageInfo info(e, e, e->GetHealth() + 1, DMG_CRUSH);
        e->TakeDamage(info);
        if (!e->IsMarkedForDeletion() && e->GetHealth() > 0) UTIL_Remove(e);
        r.melon = NULL; r.respawnAt = gpGlobals->curtime + mr_respawn_delay.GetFloat();

        return;
    }
    IPhysicsObject* obj = e->VPhysicsGetObject();
    if (!obj) { Recover(r); return; }
    Vector pos = e->GetAbsOrigin();
    if (pos.z < r.safe.z - 1500 || pos.z < -15000) { Recover(r); return; }
    int keys = p->m_nButtons;
    int pressed = keys & ~r.buttons; r.buttons = keys;
    QAngle eye = p->EyeAngles();
    QAngle flat(0, eye.y, 0);
    Vector fwd, right; AngleVectors(flat, &fwd, &right, NULL);
    Vector velocity; AngularImpulse spin; obj->GetVelocity(&velocity, &spin);
    float now = gpGlobals->curtime;
    if (now < startAt) { Vector zero(0, 0, 0); AngularImpulse still(0, 0, 0); obj->SetVelocity(&zero, &still); }
    else if (!r.place) {
        Vector wish(0, 0, 0);
        if (keys & IN_FORWARD) wish += fwd;
        if (keys & IN_BACK) wish -= fwd;
        if (keys & IN_MOVERIGHT) wish += right;
        if (keys & IN_MOVELEFT) wish -= right;
        if (VectorNormalize(wish) > 0.01f) {
            Vector planar(velocity.x, velocity.y, 0);
            float along = DotProduct(planar, wish);
            if (along < mr_speed.GetFloat()) {
                Vector force = wish * (obj->GetMass() * mr_accel.GetFloat());
                obj->Wake(); obj->ApplyForceCenter(force);
            }
        }
        if (keys & IN_DUCK) { Vector brake(-velocity.x * obj->GetMass() * 6, -velocity.y * obj->GetMass() * 6, 0); obj->ApplyForceCenter(brake); }
        if ((pressed & IN_JUMP) && now >= r.jumpAt) {
            trace_t tr; Vector down = pos; down.z -= 24;
            UTIL_TraceLine(pos, down, MASK_SOLID, e, COLLISION_GROUP_NONE, &tr);
            if (tr.fraction < 1.0f && !tr.startsolid && tr.plane.normal.z>0.45f) {
                velocity.z = mr_jump.GetFloat(); obj->SetVelocity(&velocity, NULL); r.jumpAt = now + 0.5f;
            }
        }
        if (pressed & IN_RELOAD) { Recover(r); return; }
        // Legacy console/point tracks still use swept sphere checkpoints.
        if (!brushTrack) {
            Vector delta = pos - r.last; Vector to = checkpoints[r.next] - r.last;
            float denom = delta.LengthSqr(); float t = denom > 0.001f ? DotProduct(to, delta) / denom : 0;
            if (t < 0) t = 0; if (t > 1) t = 1;
            Vector nearest = r.last + delta * t;
            float radius = mr_checkpoint_radius.GetFloat();
            if ((nearest - checkpoints[r.next]).LengthSqr() <= radius * radius) Advance(r, e, pos, NULL);
        }
    }
    r.last = pos;
    // Hidden player acts as camera carrier; mouse angles remain player-controlled.
    Vector forward; AngleVectors(eye, &forward);
    Vector target = pos; target.z += 18;
    Vector desired = target - forward * mr_camera_distance.GetFloat();
    trace_t cam; UTIL_TraceHull(target, desired, Vector(-4, -4, -4), Vector(4, 4, 4), MASK_SOLID_BRUSHONLY, e, COLLISION_GROUP_NONE, &cam);
    Vector camera = cam.endpos; Vector origin = camera - p->GetViewOffset();
    Vector zero(0, 0, 0); p->Teleport(&origin, NULL, &zero);
}

// Wire format: active byte, state byte, rank/lap/laps/cp/count/countdown bytes,
// five floats (elapsed, lap, last, best, speed), recovery float, row count,
// then up to five rows: rank byte, local byte, player name string.
void CMelonRace::SendHUD(MRRacer& r, CBasePlayer* p)
{
    float now = gpGlobals->curtime;
    if (now < r.hudAt) return;
    r.hudAt = now + 0.15f;
    int state = r.place ? 3 : (now < startAt ? 1 : (!r.melon.Get() ? 2 : 0));
    float speed = 0;
    if (r.melon.Get() && r.melon.Get()->VPhysicsGetObject()) {
        Vector vel; r.melon.Get()->VPhysicsGetObject()->GetVelocity(&vel, NULL);
        speed = vel.Length2D();
    }
    int order[MR_MAX], n = 0;
    for (int i = 0; i < MR_MAX; ++i) if (racers[i].active && racers[i].player.Get()) {
        int j = n++;
        while (j > 0 && Rank(racers[order[j - 1]]) > Rank(racers[i])) { order[j] = order[j - 1]; --j; }
        order[j] = i;
    }
    if (n > 5) n = 5;
    CSingleUserRecipientFilter filter(p);
    UserMessageBegin(filter, "MelonRaceHUD");
    WRITE_BYTE(1); WRITE_BYTE(state); WRITE_BYTE(Rank(r));
    WRITE_BYTE(r.place ? totalLaps : r.lap + 1); WRITE_BYTE(totalLaps);
    WRITE_BYTE(r.place ? count : r.next + 1); WRITE_BYTE(count);
    WRITE_BYTE(now < startAt ? (int)ceilf(startAt - now) : 0);
    WRITE_FLOAT(r.place ? r.finish : MAX(0.0f, now - startAt));
    WRITE_FLOAT(r.place ? r.lastLap : MAX(0.0f, now - r.lapStart));
    WRITE_FLOAT(r.lastLap); WRITE_FLOAT(r.bestLap); WRITE_FLOAT(speed);
    WRITE_FLOAT(MAX(0.0f, r.respawnAt - now));
    WRITE_BYTE(n);
    for (int j = 0; j < n; ++j) {
        MRRacer& o = racers[order[j]];
        CBasePlayer* other = ToBasePlayer(o.player.Get());
        char name[32]; Q_strncpy(name, other ? other->GetPlayerName() : "Racer", sizeof(name));
        WRITE_BYTE(Rank(o)); WRITE_BYTE(&o == &r ? 1 : 0); WRITE_STRING(name);
    }
    MessageEnd();
}

void CMelonRace::FrameUpdatePostEntityThink()
{
    if (!running) return;
    if (!gabeplus_melonracer.GetBool()) { Stop(); return; }
    for (int i = 0; i < MR_MAX; ++i) {
        MRRacer& r = racers[i]; if (!r.active) continue;
        CBasePlayer* p = ToBasePlayer(r.player.Get());
        if (!p || !p->IsAlive() || p->GetTeamNumber() == TEAM_SPECTATOR) { Leave(r, false); continue; }
        Update(r, p);
        SendHUD(r, p);
    }
}
CON_COMMAND(mr_start, "Start MelonRacer with the current track") { if (UTIL_IsCommandIssuedByServerAdmin()) g_MelonRace.Start(); }
CON_COMMAND(mr_stop, "Stop MelonRacer and respawn racers") { if (UTIL_IsCommandIssuedByServerAdmin()) g_MelonRace.Stop(); }
CON_COMMAND(mr_addstart, "Add a grid position at your feet") { if (UTIL_IsCommandIssuedByServerAdmin()) g_MelonRace.AddMarker(UTIL_GetCommandClient(), true); }
CON_COMMAND(mr_addcheckpoint, "Add the next checkpoint at your feet") { if (UTIL_IsCommandIssuedByServerAdmin()) g_MelonRace.AddMarker(UTIL_GetCommandClient(), false); }
CON_COMMAND(mr_cleartrack, "Clear the in-memory race track") { if (UTIL_IsCommandIssuedByServerAdmin()) g_MelonRace.ClearTrack(); }
