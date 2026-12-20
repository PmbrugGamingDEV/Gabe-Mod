// GabeMod: script-defined native NextBots (2D sprite or animated model).
#include "cbase.h"
#include "gabe_nextbot.h"
#include "gabe_limits.h"
#include "gabe_permissions.h"
#include "gabe_undo.h"
#include "NextBot/NextBot.h"
#include "NextBot/NextBotGroundLocomotion.h"
#include "NextBot/NextBotBodyInterface.h"
#include "NextBot/Path/NextBotPathFollow.h"
#include "nav_mesh.h"
#include "nav_area.h"
#include "sprite.h"
#include "engine/IEngineSound.h"
#include "recipientfilter.h"
#include "igamesystem.h"
#include "gabe_nextbot_motion.h"
#include <float.h>
#include "memdbgon.h"

ConVar gabe_nextbot_sound_pitch(
    "gabe_nextbot_sound_pitch",
    "100",
    FCVAR_ARCHIVE,
    "Override NextBot sound pitch. 100 uses the script value.",
    true, 0,
    true, 255
);

class CGabeNextBotCost : public IPathCost
{
public:
    CGabeNextBotCost(ILocomotion *loco) : m_loco(loco) {}
    virtual float operator()(CNavArea *area, CNavArea *from, const CNavLadder *ladder,
        const CFuncElevator *elevator, float length) const
    {
        if (!from) return 0;
        if (!m_loco->IsAreaTraversable(area) || ladder || elevator) return -1;
        float dz=from->ComputeAdjacentConnectionHeightChange(area);
        if (dz>=m_loco->GetMaxJumpHeight() || dz < -m_loco->GetDeathDropHeight()) return -1;
        if (dz>m_loco->GetStepHeight() && !m_loco->IsAbleToClimb()) return -1;
        float distance=length>0 ? length : (area->GetCenter()-from->GetCenter()).Length();
        return from->GetCostSoFar()+distance*(dz>=m_loco->GetStepHeight()?5:1);
    }
private:
    ILocomotion *m_loco;
};

class CGabeNextBot : public NextBotCombatCharacter
{
public:
    DECLARE_CLASS(CGabeNextBot,NextBotCombatCharacter);
    DECLARE_DATADESC();
    virtual int ObjectCaps() { return BaseClass::ObjectCaps() | FCAP_DONT_SAVE; }
    CGabeNextBot() : m_loco(new CGabeNextBotLoco(this)), m_body(new CGabeNextBotBody(this)), m_nextSound(0), m_soundLength(0),
        m_nextPath(0), m_nextScan(0), m_nextAttack(0), m_nextWander(0), m_hasWander(false),
        m_anim(ACT_INVALID), m_ready(false), m_audioStarted(false),
        m_hasCover(false),m_coverHoldUntil(0),m_nextCoverSearch(0),m_coverAllowed(0),
        m_retreatUntil(0),m_nextCoverCheck(0),m_nextLocalJump(0),m_coverTravelDeadline(0),m_pathGoalValid(false),
        m_followMoving(false),m_moveX(-1),m_moveY(-1),m_playback(1.0f)
    { memset(&m_def,0,sizeof(m_def)); memset(&m_original,0,sizeof(m_original)); }
    ~CGabeNextBot() { delete m_body; delete m_loco; }
    void Configure(const GabeNextBotDef &d,CBasePlayer *creator)
    { m_def=m_original=d; m_creator=creator; m_ready=true; m_loco->Configure(d); }
    virtual CGabeNextBotLoco *GetLocomotionInterface() const { return m_loco; }
    virtual IBody *GetBodyInterface() const { return m_body; }
    virtual void Precache()
    {
        BaseClass::Precache();
        if (!m_ready) return;
        PrecacheModel(m_def.model);
        if (m_def.is2D) PrecacheModel(m_def.sprite);
        if (m_def.sound[0]) PrecacheSound(m_def.sound);
    }
    virtual void Spawn()
    {
        if (!m_ready) { UTIL_Remove(this); return; }
        Precache();
        SetModel(m_def.model);
        SetHealth(m_def.health);
        BaseClass::Spawn();
        SetMaxHealth(m_def.health);
        SetCollisionBounds(GNB_MINS,GNB_MAXS);
        AddSolidFlags(FSOLID_NOT_STANDABLE);
        SetViewOffset(Vector(0,0,60));
        m_path.SetMinLookAheadDistance(clamp(m_def.speed*0.30f,80.0f,200.0f));
        m_path.SetGoalTolerance(12.0f);
        if (!m_def.is2D) { m_moveX=LookupPoseParameter("move_x"); m_moveY=LookupPoseParameter("move_y"); }
        if (m_def.is2D)
        {
            AddEffects(EF_NODRAW);
            CSprite *sprite=CSprite::SpriteCreate(m_def.sprite,GetAbsOrigin()+Vector(0,0,m_def.spriteHeight),false);
            if (!sprite) { UTIL_Remove(this); return; }
            sprite->SetRenderMode(kRenderTransAlpha);
            sprite->SetColor(255,255,255);
            sprite->SetBrightness(255);
            sprite->SetScale(m_def.scale);
            sprite->SetParent(this);
            sprite->SetLocalOrigin(Vector(0,0,m_def.spriteHeight));
            sprite->TurnOn();
            m_sprite=sprite;
        }
        if (m_def.sound[0])
        {
            m_soundLength = (m_def.soundlength > 0.0f)
                ? m_def.soundlength
                : enginesound->GetSoundDuration(m_def.sound);
            if (!(m_soundLength>0.0f && m_soundLength<=3600.0f))
            {
                Warning("[NextBots] Cannot determine WAV duration for %s; audio disabled.\n",m_def.sound);
                m_def.sound[0]=0;
            }
        }
        // Context think is independent of AI pause, so audio stays spatial/looped.
        SetContextThink(&CGabeNextBot::AudioThink,gpGlobals->curtime+TICK_INTERVAL,"GabeNextBotAudio");
    }
    virtual void UpdateOnRemove()
    {
        StopAudio();
        if (m_sprite.Get()) UTIL_Remove(m_sprite.Get());
        BaseClass::UpdateOnRemove();
    }
    virtual void Event_Killed(const CTakeDamageInfo &info)
    {
        BaseClass::Event_Killed(info);
        m_takedamage=DAMAGE_NO;
        m_path.Invalidate();
        StopAudio();
        UTIL_Remove(this);
    }
    void StopAudio()
    {
        if (m_def.sound[0] && m_audioStarted) enginesound->StopSound(entindex(),CHAN_STATIC,m_def.sound);
        m_audioStarted=false;
    }
    void AudioThink()
    {
        if (!IsAlive() || IsMarkedForDeletion()) return;
        if (!m_creator.Get()) { UTIL_Remove(this); return; }
        // Re-emit normal PCM clips at their measured duration, also admitting
        // players who entered the audible area since the previous repetition.
        if (m_def.sound[0] && m_def.volume>0 && gpGlobals->curtime>=m_nextSound &&
            (!m_audioStarted || m_def.loopSound))
        {
            StopAudio();
            // Send the moving emitter to every current client; the engine still attenuates it in 3D.
            // This avoids a silent chase when a player enters the audible radius mid-clip.
            CBroadcastRecipientFilter filter;
            int pitch = gabe_nextbot_sound_pitch.GetInt();

            if (pitch == 0)
                pitch = m_def.soundPitch;

            pitch = clamp(pitch, 1, 255);

            enginesound->EmitSound(
                filter,
                entindex(),
                CHAN_STATIC,
                m_def.sound,
                m_def.volume,
                ATTN_NORM,
                0,
                pitch
            );

            m_audioStarted = true;

            m_nextSound = gpGlobals->curtime + m_soundLength;
        }
        SetContextThink(&CGabeNextBot::AudioThink,gpGlobals->curtime+TICK_INTERVAL,"GabeNextBotAudio");
    }
    // Cover is genuine map geometry, not invisibility. Check both eye/head and
    // torso so low debris cannot falsely count as a hiding spot.
    bool CoveredAt(const Vector &pos,CBasePlayer *threat) const
    {
        if (!threat || !threat->IsAlive()) return false;
        Vector eye=threat->EyePosition();
        const float top=m_def.is2D?MAX(62.0f,1.75f*m_def.spriteHeight*m_def.scale/m_original.scale):62.0f;
        const float offsets[]={34.0f,top};
        for (int i=0;i<2;++i)
        {
            trace_t tr;
            UTIL_TraceLine(eye,pos+Vector(0,0,offsets[i]),MASK_BLOCKLOS,threat,COLLISION_GROUP_NONE,&tr);
            if (tr.startsolid || !tr.DidHit() || tr.fraction>0.98f || tr.m_pEnt==this) return false;
        }
        return true;
    }
    bool HasNav() const
    { return TheNavMesh && TheNavMesh->GetNavAreaCount()>0 && GetLastKnownArea(); }

    struct CoverChoice { Vector pos; float score; };
    // Bounded candidate collection: nearby baked hiding spots and nav centers,
    // plus nearby runtime props sampled separately. A handful of path tests
    // follow, rather than a path computation for every area on the map.
    class CoverSearch
    {
    public:
        CoverSearch(CGabeNextBot *bot,CBasePlayer *threat) :
            m_bot(bot),m_threat(threat),m_count(0),m_tested(0),m_areas(0) {}
        void Add(const Vector &guess,bool floorProbe)
        {
            if (m_tested>=80) return;
            ++m_tested;
            Vector pos=guess;
            if (floorProbe && !GNB_Floor(m_bot,guess,64,96,pos)) return;
            if (!floorProbe) { pos.z+=2; if (!GNB_ClearHull(m_bot,pos,pos)) return; }
            const float dist=(pos-m_bot->GetAbsOrigin()).Length();
            const float threatDist=(pos-m_threat->GetAbsOrigin()).Length();
            if (dist>m_bot->m_def.coverRadius || threatDist<120 || !m_bot->CoveredAt(pos,m_threat)) return;
            // Avoid cover occupied by another bot, or multiple nearly identical points.
            for (int i=0;i<m_count;++i)
                if ((m_choices[i].pos-pos).LengthSqr()<28*28) return;
            float score=dist+MAX(0.0f,240-threatDist)*2.0f;
            int index=0;
            while (index<m_count && m_choices[index].score<score) ++index;
            if (index>=8) return;
            if (m_count<8) ++m_count;
            for (int i=m_count-1;i>index;--i) m_choices[i]=m_choices[i-1];
            m_choices[index].pos=pos; m_choices[index].score=score;
        }
        bool operator()(CNavArea *area)
        {
            if (++m_areas>64 || m_tested>=56) return false;
            if (!m_bot->m_loco->IsAreaTraversable(area)) return true;
            const HidingSpotVector *spots=area->GetHidingSpots();
            // Prefer authored hiding spots, but consider the center too.
            if (spots)
                for (int i=0;i<spots->Count() && i<6 && m_tested<56;++i)
                    Add((*spots)[i]->GetPosition(),false);
            if (m_tested<56) Add(area->GetCenter(),false);
            return true;
        }
        CGabeNextBot *m_bot; CBasePlayer *m_threat;
        CoverChoice m_choices[8]; int m_count,m_tested,m_areas;
    };
    void ClearRoute()
    {
        m_path.Invalidate(); m_pathGoalValid=false; m_nextPath=0;
    }
    void ClearCover()
    {
        m_hasCover=false; m_coverHoldUntil=0; m_nextCoverCheck=0; m_coverTravelDeadline=0; ClearRoute();
    }
    bool FindCover(CBasePlayer *threat)
    {
        CoverSearch search(this,threat);
        // Staying still is ideal if we are already behind solid cover.
        if ((GetAbsOrigin()-threat->GetAbsOrigin()).Length2D()>128 &&
            CoveredAt(GetAbsOrigin(),threat))
        {
            m_cover=GetAbsOrigin(); m_hasCover=true; m_coverHoldUntil=0; m_coverTravelDeadline=0;
            m_nextCoverCheck=gpGlobals->curtime+0.5f; ClearRoute(); return true;
        }
        // Runtime props may produce new hiding spots not stored in the navmesh.
        const float rings[]={96,192,320};
        for (int r=0;r<3;++r)
            for (int k=0;k<8;++k)
            {
                const float angle=k*0.78539816f;
                search.Add(GetAbsOrigin()+Vector(cosf(angle)*rings[r],sinf(angle)*rings[r],0),true);
            }
        if (HasNav())
            TheNavMesh->ForAllAreasInRadius(search,GetAbsOrigin(),m_def.coverRadius);
        if (!search.m_count) return false;
        CGabeNextBotCost cost(m_loco);
        float best=FLT_MAX; Vector selected=vec3_origin;
        bool found=false; Path bestPath;
        const bool nav=HasNav();
        for (int i=0;i<search.m_count && i<4;++i)
        {
            const Vector &point=search.m_choices[i].pos;
            if (nav)
            {
                Path candidate;
                if (!candidate.Compute(this,point,cost,MIN(6000.0f,m_def.coverRadius*4),false,true) ||
                    !candidate.IsValid()) continue;
                if (candidate.GetLength()<best)
                { best=candidate.GetLength(); selected=point; bestPath.Copy(this,candidate); found=true; }
            }
            else if (DirectClear(point,0) && search.m_choices[i].score<best)
            { best=search.m_choices[i].score; selected=point; found=true; }
        }
        if (!found) return false;
        ClearRoute();
        if (nav) { m_path.Copy(this,bestPath); m_pathGoal=selected; m_pathGoalValid=true; m_nextPath=gpGlobals->curtime+1.0f; }
        m_cover=selected; m_hasCover=true; m_coverHoldUntil=0;
        m_coverTravelDeadline=gpGlobals->curtime+clamp(best/MAX(40.0f,m_def.speed)+4.0f,5.0f,25.0f);
        m_nextCoverCheck=gpGlobals->curtime+0.5f;
        return true;
    }
    // Test a short/complete horizontal walk with the same native traversability
    // and gap logic used by PathFollower. Large vertical changes need a jump.
    bool DirectClear(const Vector &goal,float maxDistance) const
    {
        const Vector feet=GetAbsOrigin();
        Vector delta=goal-feet;
        if (fabsf(delta.z)>m_loco->GetStepHeight()+8) return false;
        if (maxDistance>0 && delta.Length2D()>maxDistance) return false;
        return m_loco->IsPotentiallyTraversable(feet,goal,ILocomotion::IMMEDIATELY) &&
            !m_loco->HasPotentialGap(feet,goal);
    }
    void MoveTowards(const Vector &goal,float stop,float speedScale)
    {
        const float now=gpGlobals->curtime;
        if (!m_loco->IsOnGround() || m_loco->IsClimbingOrJumping()) return;
        const float distance=(goal-GetAbsOrigin()).Length2D();
        const float remaining=MAX(0.0f,distance-stop);
        float braking=sqrtf(2.0f*m_loco->GetMaxDeceleration()*remaining);
        m_loco->Run();
        m_loco->LimitSpeed(MIN(m_def.speed*speedScale,braking));
        m_path.SetMinLookAheadDistance(clamp(m_def.speed*0.30f,80.0f,200.0f));

        // Prefer a clear direct route close to the target. A straight hallway
        // does not require constant navmesh rebuilding.
        if (distance>stop && distance<640.0f && DirectClear(goal,640))
        {
            if (m_path.IsValid()) ClearRoute();
            m_loco->FaceTowards(goal); m_loco->Approach(goal); return;
        }

        // Do not brake to zero when the target is horizontally near but
        // separated by a wall or floor. Finish the route around the blockage.
        braking=MAX(braking,m_def.speed*0.5f);
        m_loco->LimitSpeed(MIN(m_def.speed*speedScale,braking));
        const bool nav=HasNav();
        if (m_loco->IsStuck())
        {
            // Try a physically checked jump first, then replan. Never teleport.
            Vector ahead=m_path.GetCurrentGoal() ? m_path.GetCurrentGoal()->pos : goal;
            if (m_loco->TryJumpTowards(ahead))
            { m_loco->ClearStuckStatus("jump recovery"); ClearRoute(); return; }
            m_loco->ClearStuckStatus("replan");
            ClearRoute(); m_nextPath=now+0.15f;
            if (m_def.behavior==GNB_WANDER) m_hasWander=false;
        }
        if (nav)
        {
            float threshold=clamp(m_def.speed*0.08f,24.0f,64.0f);
            if (now>=m_nextPath && (!m_path.IsValid() || !m_pathGoalValid ||
                (goal-m_pathGoal).LengthSqr()>threshold*threshold))
            {
                CGabeNextBotCost cost(m_loco);
                // Keep the last successful route when a moving target briefly
                // lacks a reachable path, instead of restarting every tick.
                Path candidate;
                bool complete=candidate.Compute(this,goal,cost,16000.0f,false,true);
                if (complete && candidate.IsValid())
                {
                    m_path.Copy(this,candidate); m_pathGoal=goal; m_pathGoalValid=true;
                    m_nextPath=now+RandomFloat(0.18f,0.28f);
                }
                else m_nextPath=now+0.35f;
            }
            if (m_path.IsValid())
            {
                if (!m_loco->IsAbleToJumpAcrossGaps() &&
                    m_path.IsDiscontinuityAhead(this,Path::JUMP_OVER_GAP,MAX(50.0f,m_loco->GetVelocity().Length2D()*0.25f)))
                { m_loco->StopForHazard(); ClearRoute(); m_nextPath=now+1.0f; return; }
                m_path.Update(this);
                if (m_loco->ConsumeRejectedJump())
                { m_loco->StopForHazard(); ClearRoute(); m_nextPath=now+0.65f; }
                return;
            }
        }
        // Local fallback (including maps with no navmesh). Probe short legal
        // steps and try alternate headings around obstacles rather than pushing.
        Vector dir=goal-GetAbsOrigin(); dir.z=0;
        float length=dir.NormalizeInPlace();
        if (length<=4) return;
        Vector step=GetAbsOrigin()+dir*MIN(56.0f,length);
        if (DirectClear(step,0))
        { m_loco->FaceTowards(step); m_loco->Approach(step); return; }
        if (now>=m_nextLocalJump && length>24)
        {
            m_nextLocalJump=now+0.4f;
            if (m_loco->TryJumpTowards(goal)) return;
        }
        Vector left(-dir.y,dir.x,0);
        const float directionBias[]={0.7f,-0.7f,1.5f,-1.5f};
        for (int i=0;i<4;++i)
        {
            Vector heading=dir+left*directionBias[i]; heading.NormalizeInPlace();
            Vector alternative=GetAbsOrigin()+heading*48;
            if (DirectClear(alternative,0))
            { m_loco->LimitSpeed(MIN(m_def.speed*0.85f,braking)); m_loco->FaceTowards(alternative); m_loco->Approach(alternative); return; }
        }
        m_loco->Stop();
    }

    virtual int OnTakeDamage_Alive(const CTakeDamageInfo &info)
    {
        const int result=BaseClass::OnTakeDamage_Alive(info);
        CBasePlayer *attacker=ToBasePlayer(info.GetAttacker());
        if (IsAlive() && attacker && attacker->IsAlive() && info.GetDamage()>0 &&
            m_def.hideWhenHurt && (m_def.behavior==GNB_CHASE || m_def.behavior==GNB_AMBUSH) &&
            GetHealth() <= GetMaxHealth()*m_def.hideHealth && gpGlobals->curtime>=m_coverAllowed)
        {
            if (m_target.Get()!=attacker) ClearCover();
            m_target=attacker; m_nextScan=gpGlobals->curtime+1.5f;
            m_retreatUntil=gpGlobals->curtime+m_def.hideTime+5.0f;
            m_nextCoverSearch=0;
        }
        return result;
    }
    virtual void Update()
    {
        if (!IsAlive() || !m_ready) return;
        if (!m_creator.Get()) { UTIL_Remove(this); return; }
        const float now=gpGlobals->curtime;
        Vector goal=GetAbsOrigin();
        float stop=16.0f, speedScale=1.0f;
        bool moving=false;
        CBasePlayer *target=NULL;

        if (m_def.behavior==GNB_FOLLOW) target=ToBasePlayer(m_creator.Get());
        else if (m_def.behavior==GNB_CHASE || m_def.behavior==GNB_HIDE || m_def.behavior==GNB_AMBUSH)
        {
            if (now>=m_nextScan || (m_target.Get() && !m_target.Get()->IsAlive()))
            {
                m_nextScan=now+RandomFloat(0.12f,0.2f);
                CBasePlayer *old=ToBasePlayer(m_target.Get()), *best=NULL;
                float bestDist=m_def.noticeRange*m_def.noticeRange;
                // Keep the old target unless another is substantially closer.
                if (old && old->IsAlive())
                {
                    float d=(old->GetAbsOrigin()-GetAbsOrigin()).LengthSqr();
                    if (d<bestDist) { best=old; bestDist=d*0.72f; }
                }
                for (int i=1;i<=gpGlobals->maxClients;++i)
                {
                    CBasePlayer *p=UTIL_PlayerByIndex(i);
                    if (!p || !p->IsAlive() || p==old) continue;
                    float d=(p->GetAbsOrigin()-GetAbsOrigin()).LengthSqr();
                    if (d<bestDist) { best=p; bestDist=d; }
                }
                if (best!=old) { ClearCover(); m_nextCoverSearch=0; }
                m_target=best;
            }
            target=ToBasePlayer(m_target.Get());
        }

        if (target && target->IsAlive())
        {
            bool wantsHide=m_def.behavior==GNB_HIDE || m_retreatUntil>now ||
                (m_def.behavior==GNB_AMBUSH && now>=m_coverAllowed);
            if (wantsHide)
            {
                if (m_hasCover && now>=m_nextCoverCheck)
                {
                    m_nextCoverCheck=now+0.5f;
                    // Revalidate the spot when a player moves around a wall or a prop moves.
                    if (!CoveredAt(m_cover,target)) { ClearCover(); m_nextCoverSearch=now+0.1f; }
                }
                if (!m_hasCover && now>=m_nextCoverSearch && m_loco->IsOnGround())
                {
                    m_nextCoverSearch=now+RandomFloat(0.85f,1.2f);
                    FindCover(target);
                }
                if (m_hasCover)
                {
                    goal=m_cover; stop=20;
                    bool arrived=(goal-GetAbsOrigin()).Length2D()<=stop &&
                        fabsf(goal.z-GetAbsOrigin().z)<30;
                    if (!arrived)
                    {
                        moving=true;
                        if (m_coverHoldUntil>0) m_coverHoldUntil=0;
                        if (m_coverTravelDeadline>0 && now>=m_coverTravelDeadline)
                        {
                            ClearCover(); m_nextCoverSearch=now+0.25f; moving=false;
                        }
                    }
                    else
                    {
                        if (!m_coverHoldUntil) m_coverHoldUntil=now+m_def.hideTime;
                        m_loco->FaceTowards(target->GetAbsOrigin());
                        if (m_def.behavior!=GNB_HIDE && now>=m_coverHoldUntil)
                        {
                            ClearCover(); m_retreatUntil=0;
                            m_coverAllowed=now+RandomFloat(5.0f,8.0f);
                            wantsHide=false;
                        }
                    }
                }
                else if (m_def.behavior!=GNB_HIDE && m_retreatUntil<=now)
                {
                    // An ambusher without any cover gets a normal chase interval.
                    m_coverAllowed=now+3.0f; wantsHide=false;
                }
                else
                {
                    // No complete cover route: move away toward a nearby legal
                    // floor point, retaining normal collision and gap checks.
                    Vector away=GetAbsOrigin()-target->GetAbsOrigin(); away.z=0;
                    if (away.NormalizeInPlace()>0.1f)
                    {
                        Vector retreat;
                        if (GNB_Floor(this,GetAbsOrigin()+away*100,24,32,retreat) && DirectClear(retreat,0))
                        { goal=retreat; stop=12; speedScale=0.7f; moving=true; }
                    }
                }
            }
            else if (m_hasCover) ClearCover();

            if (!wantsHide)
            {
                goal=target->GetAbsOrigin();
                const bool follow=m_def.behavior==GNB_FOLLOW;
                stop=follow?96.0f:m_def.attackRange*0.85f;
                float dist=(goal-GetAbsOrigin()).Length();
                trace_t tr;
                UTIL_TraceLine(WorldSpaceCenter(),target->WorldSpaceCenter(),MASK_SHOT,this,COLLISION_GROUP_NONE,&tr);
                bool visible=tr.m_pEnt==target || tr.fraction>=0.99f;
                // Arrival hysteresis prevents run/idle toggling every movement tick.
                float startRange=stop+(follow?28.0f:MIN(16.0f,m_def.attackRange*0.15f));
                if (dist>startRange || !visible) m_followMoving=true;
                else if (dist<=stop) m_followMoving=false;
                moving=m_followMoving;
                if (!moving) m_loco->FaceTowards(goal);
                if (!follow && visible && dist<=m_def.attackRange &&
                    now>=m_nextAttack && m_def.damage>0)
                {
                    m_nextAttack=now+m_def.attackInterval;
                    target->TakeDamage(CTakeDamageInfo(this,this,m_def.damage,DMG_CLUB));
                }
            }
        }
        else if (m_def.behavior==GNB_WANDER)
        {
            if (!m_hasWander || now>=m_nextWander || (m_wander-GetAbsOrigin()).LengthSqr()<48*48)
            {
                m_nextWander=now+RandomFloat(5,9);
                m_wander=GetAbsOrigin()+Vector(RandomFloat(-500,500),RandomFloat(-500,500),0);
                if (HasNav())
                {
                    CNavArea *area=TheNavMesh->GetNearestNavArea(m_wander,true,350,true);
                    if (area) m_wander=area->GetCenter();
                }
                m_hasWander=true; ClearRoute();
            }
            goal=m_wander; moving=true; speedScale=0.65f; stop=28;
        }
        else if (m_hasCover) ClearCover();

        if (moving) MoveTowards(goal,stop,speedScale);
        else
        {
            if (m_path.IsValid()) ClearRoute();
            m_loco->Stop(); m_loco->LimitSpeed(0);
        }
        INextBot::Update();
        UpdateModelAnimation();
    }
    void UpdateModelAnimation()
    {
        if (m_def.is2D) return;
        Vector vel=m_loco->GetVelocity();
        float speed=vel.Length2D();
        bool air=!m_loco->IsOnGround() || m_loco->IsClimbingOrJumping();
        Activity act=air?ACT_JUMP:((speed>(m_anim==ACT_RUN || m_anim==ACT_WALK?8.0f:20.0f)) ?
            (speed>m_def.speed*0.60f?ACT_RUN:ACT_WALK) : ACT_IDLE);
        if (act!=m_anim)
        {
            int seq=SelectWeightedSequence(act);
            if (seq<0 && act==ACT_RUN) seq=SelectWeightedSequence(ACT_WALK);
            if (seq<0 && act==ACT_JUMP) seq=SelectWeightedSequence(ACT_IDLE);
            if (seq<0 && act==ACT_WALK) seq=SelectWeightedSequence(ACT_RUN);
            if (seq>=0) { ResetSequence(seq); SetCycle(0); }
            m_anim=act;
            m_body->StartActivity(act);
        }
        if (!air && (act==ACT_RUN || act==ACT_WALK))
        {
            Vector front,right;
            AngleVectors(GetAbsAngles(),&front,&right,NULL);
            if (m_moveX>=0) SetPoseParameter(m_moveX,clamp(DotProduct(vel,front)/MAX(1.0f,speed),-1.0f,1.0f));
            if (m_moveY>=0) SetPoseParameter(m_moveY,clamp(-DotProduct(vel,right)/MAX(1.0f,speed),-1.0f,1.0f));
            float seqSpeed=GetSequenceGroundSpeed(GetSequence());
            float desired=seqSpeed>1?clamp(speed/seqSpeed,0.2f,3.0f):1.0f;
            m_playback+=0.25f*(desired-m_playback); SetPlaybackRate(m_playback);
        }
        else
        {
            if (m_moveX>=0) SetPoseParameter(m_moveX,0);
            if (m_moveY>=0) SetPoseParameter(m_moveY,0);
            m_playback=1; SetPlaybackRate(1);
        }
        StudioFrameAdvance();
    }
    bool Apply(CBasePlayer *player,GabeNextBotProperty prop,float value,bool reset)
    {
        if (m_creator.Get()!=player || !IsAlive())
        { ClientPrint(player,HUD_PRINTCENTER,"You can only customize your own living NextBots."); return false; }
        char result[128];
        switch(prop)
        {
        case GNB_SPEED: m_def.speed=reset?m_original.speed:clamp(value,20.0f,1000.0f);
            m_loco->m_speed=m_def.speed; Q_snprintf(result,sizeof(result),"Speed: %.0f",m_def.speed); break;
        case GNB_HEALTH: m_def.health=reset?m_original.health:clamp((int)value,1,10000);
            SetMaxHealth(m_def.health); SetHealth(m_def.health); Q_snprintf(result,sizeof(result),"Health: %d",m_def.health); break;
        case GNB_BEHAVIOR: m_def.behavior=reset?m_original.behavior:clamp((int)value,0,(int)GNB_BEHAVIOR_COUNT-1);
            m_target=NULL; m_nextScan=0; m_hasWander=false; m_followMoving=false; ClearCover(); m_retreatUntil=0; m_coverAllowed=0; m_nextCoverSearch=0;
            Q_snprintf(result,sizeof(result),"Behavior: %s",GabeNextBotBehaviorName(m_def.behavior)); break;
        case GNB_DAMAGE: m_def.damage=reset?m_original.damage:clamp(value,0.0f,200.0f);
            Q_snprintf(result,sizeof(result),"Damage: %.0f",m_def.damage); break;
        case GNB_VOLUME: StopAudio(); m_def.volume=reset?m_original.volume:clamp(value/100.0f,0.0f,1.0f);
            m_nextSound=0; Q_snprintf(result,sizeof(result),"Volume: %.0f%%",m_def.volume*100); break;
        case GNB_SIZE:
            if (!m_def.is2D || !m_sprite.Get()) { ClientPrint(player,HUD_PRINTCENTER,"Sprite Size applies only to 2D NextBots."); return false; }
            m_def.scale=reset?m_original.scale:clamp(value/100.0f,0.1f,4.0f);
            static_cast<CSprite*>(m_sprite.Get())->SetScale(m_def.scale);
            m_sprite.Get()->SetLocalOrigin(Vector(0,0,clamp(m_original.spriteHeight*m_def.scale/m_original.scale,8.0f,512.0f)));
            Q_snprintf(result,sizeof(result),"Sprite scale: %.2f",m_def.scale); break;
        default: return false;
        }
        ClientPrint(player,HUD_PRINTCENTER,result);
        return true;
    }
private:
    GabeNextBotDef m_def,m_original;
    CGabeNextBotLoco *m_loco;
    CGabeNextBotBody *m_body;
    PathFollower m_path;
    EHANDLE m_creator,m_sprite,m_target;
    float m_nextSound,m_soundLength,m_nextPath,m_nextScan,m_nextAttack,m_nextWander;
    Vector m_wander;
    bool m_hasWander;
    Activity m_anim;
    bool m_ready,m_audioStarted;
    bool m_hasCover;
    float m_coverHoldUntil,m_nextCoverSearch,m_coverAllowed,m_retreatUntil,m_nextCoverCheck,m_nextLocalJump,m_coverTravelDeadline;
    bool m_pathGoalValid,m_followMoving;
    int m_moveX,m_moveY;
    float m_playback;
    Vector m_cover,m_pathGoal;
};

BEGIN_DATADESC(CGabeNextBot)
    DEFINE_THINKFUNC(AudioThink),
END_DATADESC()

LINK_ENTITY_TO_CLASS(gabe_nextbot,CGabeNextBot);

bool GabeNextBotTool(CBasePlayer *player,CBaseEntity *ent,GabeNextBotProperty property,float value,bool reset)
{
    if (!player || !GabePermissionAllowed(player,sbox_multitool,"Multitool")) return false;
    if (!ent || !FClassnameIs(ent,"gabe_nextbot"))
    { ClientPrint(player,HUD_PRINTCENTER,"Aim at a GabeMod NextBot."); return false; }
    return static_cast<CGabeNextBot*>(ent)->Apply(player,property,value,reset);
}

// Precache definitions at map start. Custom assets must also be installed
// on every client (the companion client importer does this at level init).
class CGabeNextBotAssets : public CAutoGameSystem
{
public:
    CGabeNextBotAssets() : CAutoGameSystem("GabeNextBotAssets") {}
    virtual void LevelInitPreEntity()
    {
        FileFindHandle_t h;
        const char *file=filesystem->FindFirstEx("settings/nextbots/*.txt","MOD",&h);
        if (!file) return;
        int count=0;
        while(file && count<128)
        {
            GabeNextBotDef d;
            if (!filesystem->FindIsDirectory(h) && GabeNextBotLoad(file,d,true))
            {
                CBaseEntity::PrecacheModel(d.model);
                if (d.is2D) CBaseEntity::PrecacheModel(d.sprite);
                if (d.sound[0]) CBaseEntity::PrecacheSound(d.sound);
                ++count;
            }
            file=filesystem->FindNext(h);
        }
        filesystem->FindClose(h);
    }
};
static CGabeNextBotAssets g_GabeNextBotAssets;

CON_COMMAND_F(gabe_nextbot_spawn,"Spawn a scripted GabeMod NextBot: gabe_nextbot_spawn <id>",FCVAR_GAMEDLL)
{
    CBasePlayer *player=UTIL_GetCommandClient();
    if (!player || !player->IsAlive() || !GabePermissionAllowed(player,sbox_spawnmenu,"Spawnmenu",true,true) ||
        !GabeLimit_Check(player,GL_NPC)) return;
    static float lastSpawn[MAX_PLAYERS+1]={0};
    int slot=player->entindex();
    if (slot<1 || slot>MAX_PLAYERS) return;
    float now=gpGlobals->curtime;
    if (now>=lastSpawn[slot] && now-lastSpawn[slot]<0.35f) return;
    lastSpawn[slot]=now;
    GabeNextBotDef d;
    if (args.ArgC()!=2 || !GabeNextBotLoad(args[1],d,true))
    { ClientPrint(player,HUD_PRINTCENTER,"Invalid NextBot definition or missing assets."); return; }
    Vector forward; player->EyeVectors(&forward);
    trace_t tr;
    UTIL_TraceLine(player->EyePosition(),player->EyePosition()+forward*2048,MASK_SOLID,player,COLLISION_GROUP_NONE,&tr);
    if (!tr.DidHit() || tr.startsolid || tr.plane.normal.z<0.55f || (tr.surface.flags&SURF_SKY))
    { ClientPrint(player,HUD_PRINTCENTER,"Aim at a clear floor to spawn a NextBot."); return; }
    Vector origin=tr.endpos+Vector(0,0,2);
    trace_t check; UTIL_TraceHull(origin,origin,GNB_MINS,GNB_MAXS,MASK_NPCSOLID,NULL,COLLISION_GROUP_PLAYER,&check);
    if (check.startsolid || check.allsolid)
    { ClientPrint(player,HUD_PRINTCENTER,"Not enough room for a NextBot."); return; }
    CGabeNextBot *bot=static_cast<CGabeNextBot*>(CreateEntityByName("gabe_nextbot"));
    if (!bot) return;
    bot->Configure(d,player); bot->SetAbsOrigin(origin);
    EHANDLE handle=bot;
    if (DispatchSpawn(bot)<0 || !handle.Get() || bot->IsMarkedForDeletion()) return;
    bot->Activate();
    GabeLimit_Track(player,bot,GL_NPC);
    GabeUndo_AddEntity(player,bot,"NextBot");
}
