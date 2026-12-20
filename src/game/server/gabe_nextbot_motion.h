// Native NextBot steering and checked leaps. Included after cbase and native interfaces.
#ifndef GABE_NEXTBOT_MOTION_H
#define GABE_NEXTBOT_MOTION_H

static const Vector GNB_MINS(-13,-13,0), GNB_MAXS(13,13,68);

// The stock IBody rejects StartActivity, which silently prevents native Jump().
// A lightweight body accepts activities even for sprites; physics drives motion.
class CGabeNextBotBody : public IBody
{
public:
    CGabeNextBotBody(INextBot *bot) : IBody(bot), m_activity(ACT_IDLE) {}
    virtual void Reset() { IBody::Reset(); m_activity=ACT_IDLE; }
    virtual bool StartActivity(Activity act, unsigned int flags=0)
    {
        m_activity=act;
        return true;
    }
    virtual Activity GetActivity() const { return m_activity; }
    virtual bool IsActivity(Activity act) const { return m_activity==act; }
    virtual bool HasActivityType(unsigned int flags) const { return false; }
    virtual unsigned int GetCollisionGroup() const { return COLLISION_GROUP_PLAYER; }
private:
    Activity m_activity;
};

inline bool GNB_ClearHull(CBaseEntity *bot,const Vector &from,const Vector &to)
{
    trace_t tr;
    UTIL_TraceHull(from,to,GNB_MINS,GNB_MAXS,MASK_NPCSOLID,bot,COLLISION_GROUP_PLAYER,&tr);
    return !tr.startsolid && !tr.allsolid && tr.fraction>=0.999f;
}

// Project a point to walkable ground; reject no-floor and occupied landing positions.
inline bool GNB_Floor(CBaseEntity *bot,const Vector &guess,float up,float down,Vector &floor)
{
    trace_t tr;
    UTIL_TraceHull(guess+Vector(0,0,up),guess-Vector(0,0,down),
        GNB_MINS,Vector(13,13,2),MASK_NPCSOLID,bot,COLLISION_GROUP_PLAYER,&tr);
    if (!tr.DidHit() || tr.startsolid || tr.allsolid || tr.plane.normal.z<0.65f ||
        (tr.surface.flags&SURF_SKY) || (tr.m_pEnt && (tr.m_pEnt->IsPlayer() || tr.m_pEnt->IsNPC() || tr.m_pEnt->IsNextBot()))) return false;
    floor=tr.endpos+Vector(0,0,2);
    return GNB_ClearHull(bot,floor,floor);
}

class CGabeNextBotLoco : public NextBotGroundLocomotion
{
public:
    CGabeNextBotLoco(INextBot *bot) : NextBotGroundLocomotion(bot),
        m_speed(280),m_accel(850),m_decel(1050),m_turnRate(260),m_jumpHeight(96),
        m_jumpCooldown(1.1f),m_cap(1000),m_nextJump(0),m_weight(0),
        m_canJump(true),m_integrating(false),m_rejectedJump(false)
    { m_wish.Init(); }
    void Configure(const GabeNextBotDef &d)
    {
        m_speed=d.speed; m_accel=d.acceleration; m_decel=d.deceleration;
        m_turnRate=d.turnRate; m_jumpHeight=d.jumpHeight; m_jumpCooldown=d.jumpCooldown;
        m_canJump=d.canJump;
    }
    virtual void Reset()
    {
        NextBotGroundLocomotion::Reset();
        m_wish.Init(); m_weight=0; m_nextJump=0; m_rejectedJump=false; m_cap=m_speed; m_integrating=false;
    }
    virtual float GetRunSpeed() const { return m_speed; }
    virtual float GetWalkSpeed() const { return m_speed*0.65f; }
    virtual float GetSpeedLimit() const { return m_speed; }
    virtual float GetMaxAcceleration() const { return m_integrating ? 0.0f : m_accel; }
    virtual float GetMaxDeceleration() const { return m_decel; }
    virtual float GetMaxJumpHeight() const { return m_jumpHeight; }
    virtual bool IsAbleToClimb() const { return m_canJump; }
    virtual bool IsAbleToJumpAcrossGaps() const { return m_canJump; }
    void LimitSpeed(float speed) { m_cap=clamp(speed,0.0f,m_speed); }
    virtual void Stop()
    {
        NextBotGroundLocomotion::Stop();
        m_wish.Init(); m_weight=0;
    }
    bool ConsumeRejectedJump() { bool v=m_rejectedJump; m_rejectedJump=false; return v; }
    void StopForHazard()
    {
        Stop(); m_weight=0; m_wish.Init();
        Vector v=GetVelocity(); v.x=v.y=0; SetVelocity(v);
    }

    // PathFollower still handles route curvature and local avoidance; record its
    // desired steering instead of abruptly changing our velocity with every turn.
    virtual void Approach(const Vector &pos,float weight=1.0f)
    {
        Vector direction=pos-GetFeet(); direction.z=0;
        if (weight>0 && direction.NormalizeInPlace()>0.01f)
        { m_wish+=direction*weight; m_weight+=weight; }
    }
    virtual void Update()
    {
        float dt=GetUpdateInterval();
        if (dt<=0) return;
        Vector velocity=GetVelocity();
        if (IsOnGround() && !IsClimbingOrJumping())
        {
            Vector desired=vec3_origin;
            if (m_weight>0 && m_wish.NormalizeInPlace()>0.01f)
                desired=m_wish*clamp(GetDesiredSpeed(),0.0f,m_cap);
            Vector current(velocity.x,velocity.y,0);
            Vector change=desired-current;
            const float rate=(DotProduct(desired,current)<current.LengthSqr())?m_decel:m_accel;
            float amount=change.NormalizeInPlace();
            current+=change*MIN(amount,rate*MIN(dt,0.15f));
            // Mark the braking motion as a native movement request; otherwise
            // native locomotion snaps horizontal velocity to zero immediately.
            if (current.LengthSqr()>1.0f)
                NextBotGroundLocomotion::Approach(GetFeet()+current*0.1f);
            else current.Init();
            velocity.x=current.x; velocity.y=current.y;
            // Leave vertical velocity, floor resolution and collision to the SDK.
            SetVelocity(velocity);
        }
        m_weight=0; m_wish.Init(); m_cap=m_speed;
        m_integrating=true;
        NextBotGroundLocomotion::Update();
        m_integrating=false;
    }
    // Native success/failure handlers otherwise erase all speed at each path
    // boundary; allow our explicit braking to handle stops naturally.
    virtual void OnMoveToSuccess(const Path *path) {}
    virtual void OnMoveToFailure(const Path *path,MoveToFailureType reason) {}

    bool CanJumpNow() const
    {
        return m_canJump && IsOnGround() && !IsClimbingOrJumping() && gpGlobals->curtime>=m_nextJump;
    }
    bool LaunchTo(const Vector &guess)
    {
        if (!CanJumpNow()) return false;
        CBaseEntity *bot=GetBot()->GetEntity();
        Vector start=GetFeet(), landing;
        if (!GNB_Floor(bot,guess,12,24,landing)) return false;
        Vector delta=landing-start;
        if (delta.z>m_jumpHeight-14 || delta.z < -MIN(GetDeathDropHeight(),100.0f)) return false;
        const float gravity=1000.0f; // same value used by native NextBotGroundLocomotion
        const float apex=MIN(m_jumpHeight,MAX(m_jumpHeight*0.75f,delta.z+24.0f));
        const float vz=sqrtf(2.0f*gravity*apex);
        const float discriminant=vz*vz-2.0f*gravity*delta.z;
        if (discriminant<=0) return false;
        const float time=(vz+sqrtf(discriminant))/gravity;
        if (time<0.15f || time>1.8f) return false;
        Vector launch(delta.x/time,delta.y/time,vz);
        if (launch.Length2D()>clamp(m_speed*1.35f,180.0f,850.0f)) return false;
        // Check the swept hull along a parabolic arc, not just the endpoint.
        // Add clearance for the native discrete gravity integrator.
        Vector previous=start+Vector(0,0,2);
        const int segments=clamp((int)(time/0.04f+0.5f),12,36);
        for (int i=1;i<=segments;++i)
        {
            float t=time*(float)i/(float)segments;
            Vector pos=start+launch*t-Vector(0,0,0.5f*gravity*t*t)+Vector(0,0,2);
            if (!GNB_ClearHull(bot,previous,pos)) return false;
            previous=pos;
        }
        NextBotGroundLocomotion::Jump();
        if (!IsClimbingOrJumping()) return false;
        // The engine uses semi-implicit Euler integration; compensate its
        // expected half-step loss in altitude. Native collision still resolves
        // ceilings/platforms if the server's update interval varies.
        launch.z+=0.5f*gravity*clamp(GetUpdateInterval(),0.0f,0.1f);
        SetVelocity(launch);
        // Base DidJustJump() checks the entity's vertical velocity, not just
        // the locomotor; sync immediately so it cannot snap back to ground.
        bot->SetAbsVelocity(launch);
        SetAcceleration(vec3_origin);
        m_nextJump=gpGlobals->curtime+m_jumpCooldown;
        m_weight=0; m_wish.Init();
        return true;
    }
    virtual bool ClimbUpToLedge(const Vector &landing,const Vector &forward,const CBaseEntity *obstacle)
    {
        // Nudge the landing just onto the platform, away from its lip.
        Vector dir=forward; dir.z=0; dir.NormalizeInPlace();
        return LaunchTo(landing+dir*16) || LaunchTo(landing);
    }
    virtual void JumpAcrossGap(const Vector &landing,const Vector &forward)
    {
        if (!LaunchTo(landing)) m_rejectedJump=true;
    }
    virtual void Jump()
    {
        Vector direction=GetVelocity(); direction.z=0;
        if (direction.NormalizeInPlace()<1.0f) direction=GetGroundMotionVector();
        direction.z=0; direction.NormalizeInPlace();
        TryJumpTowards(GetFeet()+direction*128);
    }
    // Local recovery for low props and short gaps (also useful without a navmesh).
    bool TryJumpTowards(const Vector &goal)
    {
        if (!CanJumpNow()) return false;
        Vector dir=goal-GetFeet(); dir.z=0;
        const float distance=dir.NormalizeInPlace();
        if (distance<24) return false;
        const float ranges[]={72,112,160,220};
        for (int i=0;i<4;++i)
        {
            Vector spot;
            if (!GNB_Floor(GetBot()->GetEntity(),GetFeet()+dir*MIN(ranges[i],distance),
                m_jumpHeight-8,MIN(80.0f,m_jumpHeight),spot)) continue;
            // Try candidates beyond the obstruction, not a jump in place.
            if ((spot-GetFeet()).Length2D()<36) continue;
            if (LaunchTo(spot)) return true;
        }
        m_nextJump=gpGlobals->curtime+0.3f; // failed geometry probes are throttled
        return false;
    }
    float m_speed;
private:
    virtual float GetMaxYawRate() const { return m_turnRate; }
    // The steering controller already resolves sideways velocity smoothly.
    virtual float GetFrictionSideways() const { return m_integrating ? 0.0f : 3.0f; }
    float m_accel,m_decel,m_turnRate,m_jumpHeight,m_jumpCooldown,m_cap,m_nextJump,m_weight;
    bool m_canJump,m_integrating,m_rejectedJump;
    Vector m_wish;
};

#endif
