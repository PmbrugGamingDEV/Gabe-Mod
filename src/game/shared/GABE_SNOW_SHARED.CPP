// Gabe-Mod dynamic weather v4. Compile this file in BOTH DLLs.
#include "cbase.h"
#include "gabe_snow_shared.h"
#include "gabe_snow_math.h"
#include "igamesystem.h"
#ifndef CLIENT_DLL
#include "entitylist.h"
#include "player.h"
#include "gabe_achievements.h"
#include "engine/IEngineTrace.h"
#include "engine/IEngineSound.h"
#include "recipientfilter.h"
#include "vphysics_interface.h"
#include "physics_shared.h"
#endif
#include "tier0/memdbgon.h"

// Server-controllable replicated values. No FCVAR_NOTIFY on changing depth.
ConVar gabe_snow("gabe_snow","0",FCVAR_REPLICATED|FCVAR_NOTIFY,"Enable snowfall.",true,0,true,1);
ConVar gabe_snow_rate("gabe_snow_rate","0.20",FCVAR_REPLICATED,"Accumulation units/sec.",true,0,true,10);
ConVar gabe_snow_maxdepth("gabe_snow_maxdepth","16",FCVAR_REPLICATED,"Maximum depth.",true,0,true,48);
ConVar gabe_snow_temperature("gabe_snow_temperature","-4",FCVAR_REPLICATED,"Temperature in Celsius.",true,-50,true,50);
ConVar gabe_snow_meltrate("gabe_snow_meltrate","0.15",FCVAR_REPLICATED,"Melting units/sec.",true,0,true,10);
ConVar gabe_snow_depth("gabe_snow_depth","0",FCVAR_REPLICATED,"Current undisturbed snow depth.",true,0,true,48);
ConVar gabe_snow_intensity("gabe_snow_intensity","1.2",FCVAR_REPLICATED,"Snowfall particle multiplier.",true,0,true,3);
ConVar gabe_snow_fallspeed("gabe_snow_fallspeed","65",FCVAR_REPLICATED,"Snowfall speed.",true,10,true,300);
ConVar gabe_snow_windspeed("gabe_snow_windspeed","12",FCVAR_REPLICATED,"Snow wind speed.",true,0,true,150);
ConVar gabe_snow_winddir("gabe_snow_winddir","0",FCVAR_REPLICATED,"Wind yaw.",true,0,true,360);
ConVar gabe_snow_tracks("gabe_snow_tracks","1",FCVAR_REPLICATED,"Player/NPC footprint deformation.",true,0,true,1);
ConVar gabe_snow_physics("gabe_snow_physics","1",FCVAR_REPLICATED,"Physics collision geometry deforms snow.",true,0,true,1);
ConVar gabe_snow_footsteps("gabe_snow_footsteps","1",FCVAR_REPLICATED,"Snow crunch sounds.",true,0,true,1);
ConVar gabe_snow_refill("gabe_snow_refill","0.8",FCVAR_REPLICATED,"Track refill rate in units/sec during snowfall.",true,0,true,10);
ConVar gabe_snow_melt_when_off("gabe_snow_melt_when_off","1",FCVAR_REPLICATED,"Melt snow when snowfall stops.",true,0,true,1);

ConVar gabe_weather_mode("gabe_weather_mode","-1",FCVAR_REPLICATED,"-1 legacy, 0 clear, 1 rain, 2 snow, 3 hail.",true,-1,true,3);
ConVar gabe_weather_intensity("gabe_weather_intensity","1",FCVAR_REPLICATED,"Rain/hail density multiplier.",true,0,true,3);
ConVar gabe_weather_rain_speed("gabe_weather_rain_speed","600",FCVAR_REPLICATED,"Rain fall speed.",true,100,true,1500);
ConVar gabe_weather_hail_speed("gabe_weather_hail_speed","850",FCVAR_REPLICATED,"Hail fall speed.",true,200,true,1500);
ConVar gabe_weather_hail_size("gabe_weather_hail_size","2",FCVAR_REPLICATED,"Hail diameter in Source units.",true,0.5,true,6);
ConVar gabe_weather_gust("gabe_weather_gust","0",FCVAR_REPLICATED,"Additional peak wind speed.",true,0,true,150);
ConVar gabe_weather_gust_period("gabe_weather_gust_period","8",FCVAR_REPLICATED,"Gust cycle seconds.",true,1,true,60);
ConVar gabe_weather_wind_physics("gabe_weather_wind_physics","0",FCVAR_REPLICATED,"Apply wind to exposed physics bodies.",true,0,true,1);
ConVar gabe_weather_hail_physics("gabe_weather_hail_physics","1",FCVAR_REPLICATED,"Server-simulated hail with hull collisions and prop impulses.",true,0,true,1);
ConVar gabe_weather_hail_rate("gabe_weather_hail_rate","60",FCVAR_REPLICATED,"Physical hail spawn attempts per second at intensity 1.",true,1,true,120);
ConVar gabe_weather_hail_bounce("gabe_weather_hail_bounce","0.42",FCVAR_REPLICATED,"Hail restitution.",true,0,true,0.85);
ConVar gabe_weather_hail_force("gabe_weather_hail_force","1",FCVAR_REPLICATED,"Hail impact impulse multiplier.",true,0,true,8);
ConVar gabe_weather_puddles("gabe_weather_puddles","1",FCVAR_REPLICATED,"Enable rain puddles.",true,0,true,1);
ConVar gabe_weather_puddle_amount("gabe_weather_puddle_amount","0",FCVAR_REPLICATED,"Current water coverage factor.",true,0,true,1);
ConVar gabe_weather_puddle_rate("gabe_weather_puddle_rate","0.04",FCVAR_REPLICATED,"Puddle buildup per second at intensity 1.",true,0,true,1);
ConVar gabe_weather_puddle_evap("gabe_weather_puddle_evap","0.012",FCVAR_REPLICATED,"Puddle drying rate per second.",true,0,true,1);
ConVar gabe_weather_puddle_depth("gabe_weather_puddle_depth","1.5",FCVAR_REPLICATED,"Maximum visual standing-water depth in units.",true,0.2,true,4);
int Gabe_WeatherMode() { return gabe_weather_mode.GetInt(); }
bool Gabe_IsSnowing() { return Gabe_WeatherMode()==GABE_WEATHER_SNOW || (Gabe_WeatherMode()==GABE_WEATHER_LEGACY && gabe_snow.GetBool()); }
Vector Gabe_WeatherWind(float time)
{
    Vector wind; AngleVectors(QAngle(0,gabe_snow_winddir.GetFloat(),0),&wind);
    float gust=0.5f+0.5f*sinf(time*2.0f*M_PI/gabe_weather_gust_period.GetFloat());
    return wind*(gabe_snow_windspeed.GetFloat()+gust*gabe_weather_gust.GetFloat());
}

#ifndef CLIENT_DLL

static ConVar gabe_snow_physics_budget("gabe_snow_physics_budget","48",0,
    "Maximum physics body tests per 0.1 sec.",true,1,true,128);
static const char *const g_SnowSounds[] = {
    "gabe/snow/crunch1.wav", "gabe/snow/crunch2.wav",
    "gabe/snow/crunch3.wav", "gabe/snow/crunch4.wav"
};

// Only network immutable numeric data. No physics pointer survives a tick.
// Stamp shape = ellipse forward radius, side radius, angle in radians.
// Stamp meta = cut depth, refill counter at creation, kind (1 foot, 2 body).
class CGabeSnowController : public CBaseEntity
{
public:
    DECLARE_CLASS(CGabeSnowController,CBaseEntity);
    DECLARE_SERVERCLASS();
    CGabeSnowController();
    virtual void Spawn();
    virtual int UpdateTransmitState() { return SetTransmitState(FL_EDICT_ALWAYS); }
    void ClearStamps();
    void SetPage(int page) {m_iPage=page;}
    int FindMerge(CBaseEntity *owner,int key,const Vector &pos,const Vector &shape);
    void Stamp(CBaseEntity *owner, int key, const Vector &pos, const Vector &shape,
               float cut, int kind, bool merge);
    void AdvanceRefill(float dt);
    float RefillCounter() const { return m_flRefill.Get(); }
private:
    CNetworkArray(Vector,m_StampPos,GABE_SNOW_PAGE_STAMPS);
    CNetworkArray(Vector,m_StampShape,GABE_SNOW_PAGE_STAMPS);
    CNetworkArray(Vector,m_StampMeta,GABE_SNOW_PAGE_STAMPS);
    CNetworkVar(float,m_flRefill);
    CNetworkVar(int,m_iPage);
    EHANDLE m_hOwner[GABE_SNOW_PAGE_STAMPS];
    int m_iKey[GABE_SNOW_PAGE_STAMPS];
    int m_iCursor;
};
LINK_ENTITY_TO_CLASS(gabe_snow_controller,CGabeSnowController);

IMPLEMENT_SERVERCLASS_ST(CGabeSnowController,DT_GabeSnowController)
    SendPropArray3(SENDINFO_ARRAY3(m_StampPos),SendPropVector(SENDINFO_ARRAY(m_StampPos),-1,SPROP_COORD)),
    SendPropArray3(SENDINFO_ARRAY3(m_StampShape),SendPropVector(SENDINFO_ARRAY(m_StampShape),-1,SPROP_NOSCALE)),
    SendPropArray3(SENDINFO_ARRAY3(m_StampMeta),SendPropVector(SENDINFO_ARRAY(m_StampMeta),-1,SPROP_NOSCALE)),
    SendPropFloat(SENDINFO(m_flRefill),0,SPROP_NOSCALE),
    SendPropInt(SENDINFO(m_iPage),2,SPROP_UNSIGNED),
END_SEND_TABLE()

CGabeSnowController::CGabeSnowController() : m_iCursor(0)
{
    m_flRefill = 0.0f;
    m_iPage = 3;
    Vector zero(0,0,0);
    for (int i=0;i<GABE_SNOW_PAGE_STAMPS;++i)
    {
        m_StampPos.Set(i,zero); m_StampShape.Set(i,zero); m_StampMeta.Set(i,zero);
        m_iKey[i]=-1; m_hOwner[i]=NULL;
    }
}

void CGabeSnowController::Spawn()
{
    // No model, no solid, no AI, no world precache-time entity creation.
    SetSolid(SOLID_NONE);
    SetMoveType(MOVETYPE_NONE);
}

void CGabeSnowController::ClearStamps()
{
    const Vector zero(0,0,0);
    for (int i=0;i<GABE_SNOW_PAGE_STAMPS;++i)
    {
        if (m_StampMeta[i].x > 0)
        {
            m_StampMeta.Set(i,zero);
            m_StampShape.Set(i,zero);
            m_StampPos.Set(i,zero);
        }
        m_hOwner[i]=NULL; m_iKey[i]=-1;
    }
    m_flRefill=0.0f; m_iCursor=0;
}

void CGabeSnowController::AdvanceRefill(float dt)
{
    if (!Gabe_IsSnowing() || gabe_snow_temperature.GetFloat()>0 ||
        gabe_snow_intensity.GetFloat()<=0)
        return;
    float delta=gabe_snow_refill.GetFloat()*dt;
    if (delta<=0) return;
    m_flRefill=m_flRefill.Get()+delta;
    // Rebase on long-running servers to retain floating point precision.
    if (m_flRefill.Get()>8192.0f)
    {
        for (int i=0;i<GABE_SNOW_PAGE_STAMPS;++i)
        {
            Vector meta=m_StampMeta[i];
            if (meta.x<=0) continue;
            meta.x=MAX(0.0f,meta.x-(m_flRefill.Get()-meta.y));
            meta.y=0;
            m_StampMeta.Set(i,meta);
        }
        m_flRefill=0.0f;
    }
}

int CGabeSnowController::FindMerge(CBaseEntity *owner,int key,
    const Vector &pos,const Vector &shape)
{
    float tolerance=MAX(2.0f,MIN(shape.x,shape.y)*0.55f);
    for(int i=0;i<GABE_SNOW_PAGE_STAMPS;++i)
        if(m_hOwner[i].Get()==owner&&m_iKey[i]==key&&m_StampMeta[i].x>0 &&
           m_StampPos[i].DistToSqr(pos)<=tolerance*tolerance)
            return i;
    return -1;
}

void CGabeSnowController::Stamp(CBaseEntity *owner,int key,const Vector &pos,
    const Vector &shape,float cut,int kind,bool merge)
{
    if (cut<0.06f) return;
    const float refill=m_flRefill.Get();
    int slot=-1;
    if(merge)
    {
        slot=FindMerge(owner,key,pos,shape);
        if(slot>=0)
        {
            float remaining=GabeSnowMath::RemainingCut(m_StampMeta[slot].x,refill,m_StampMeta[slot].y);
            if(fabsf(remaining-cut)<0.12f&&m_StampPos[slot].DistToSqr(pos)<1.0f&&
               m_StampShape[slot].DistToSqr(shape)<0.25f)return;
        }
    }

    if (slot<0)
    {
        // Prefer blank or buried tracks; otherwise replace the oldest slot.
        for (int j=0;j<GABE_SNOW_PAGE_STAMPS;++j)
        {
            int i=(m_iCursor+j)%GABE_SNOW_PAGE_STAMPS;
            if (m_StampMeta[i].x<=0 || m_StampMeta[i].x<=refill-m_StampMeta[i].y)
            { slot=i; break; }
        }
        if (slot<0) slot=m_iCursor;
        m_iCursor=(slot+1)%GABE_SNOW_PAGE_STAMPS;
    }
    m_StampPos.Set(slot,pos);
    m_StampShape.Set(slot,shape);
    m_StampMeta.Set(slot,Vector(cut,refill,float(kind)));
    m_hOwner[slot]=merge?owner:NULL;
    m_iKey[slot]=merge?key:-1;
}

// Split the pool across two always-transmitted entities to keep each
// send table below legacy Source property-count limits.
static CHandle<CGabeSnowController> g_hSnowPages[GABE_SNOW_PAGES];
static int g_nextPage=0;

static void SnowStamp(CBaseEntity *owner,int key,const Vector &pos,const Vector &shape,
    float cut,int kind,bool merge)
{
    CGabeSnowController *page=NULL;
    if(merge)
        for(int i=0;i<GABE_SNOW_PAGES;++i)
            if(g_hSnowPages[i].Get()&&g_hSnowPages[i]->FindMerge(owner,key,pos,shape)>=0)
            {page=g_hSnowPages[i].Get();break;}
    if(!page)
    {
        for(int i=0;i<GABE_SNOW_PAGES;++i)
        {
            int n=g_nextPage;
            g_nextPage=(g_nextPage+1)%GABE_SNOW_PAGES;
            if(g_hSnowPages[n].Get()){page=g_hSnowPages[n].Get();break;}
        }
    }
    if(page)page->Stamp(owner,key,pos,shape,cut,kind,merge);
}
static void ClearAllSnowStamps()
{
    for(int i=0;i<GABE_SNOW_PAGES;++i)
        if(g_hSnowPages[i].Get())g_hSnowPages[i]->ClearStamps();
}


static bool SnowGround(const Vector &start,float down,trace_t &tr)
{
    Ray_t ray;
    CTraceFilterWorldOnly filter;
    ray.Init(start,start-Vector(0,0,down));
    enginetrace->TraceRay(ray,MASK_SOLID_BRUSHONLY|CONTENTS_WATER|CONTENTS_SLIME,&filter,&tr);
    if (tr.startsolid||tr.allsolid||tr.fraction>=1||tr.plane.normal.z<0.60f ||
        (tr.contents&(CONTENTS_WATER|CONTENTS_SLIME)) ||
        (tr.surface.flags&(SURF_SKY|SURF_SKY2D|SURF_NODRAW))) return false;
    const Vector above=tr.endpos+Vector(0,0,1.0f);
    trace_t sky;
    ray.Init(above,above+Vector(0,0,MAX_TRACE_LENGTH));
    enginetrace->TraceRay(ray,MASK_SOLID_BRUSHONLY,&filter,&sky);
    return !sky.startsolid&&!sky.allsolid&&sky.fraction<1 &&
        (sky.surface.flags&(SURF_SKY|SURF_SKY2D));
}

static void SnowCrunch(CBaseEntity *ent,const Vector &pos)
{
    if(!gabe_snow_footsteps.GetBool()) return;
    CPASAttenuationFilter filter(ent);
    EmitSound_t ep;
    ep.m_nChannel=CHAN_AUTO;
    ep.m_pSoundName=g_SnowSounds[random->RandomInt(0,ARRAYSIZE(g_SnowSounds)-1)];
    ep.m_flVolume=0.38f;
    ep.m_SoundLevel=SNDLVL_70dB;
    ep.m_nPitch=random->RandomInt(91,109);
    ep.m_pOrigin=&pos;
    CBaseEntity::EmitSound(filter,ent->entindex(),ep);
}

// Samples the ACTUAL CPhysCollide from underneath to estimate how far the
// collision geometry penetrates the snow, not just the entity's render bbox.
// Bounded 4x4 samples per physics body, including individual ragdoll solids.
static void SamplePhysicsBody(CBaseEntity *ent,
    int bodyIndex,IPhysicsObject *obj,float depth)
{
    if (!obj || !physcollision || obj->IsStatic()) return;
    const CPhysCollide *collide=obj->GetCollide();
    Vector pos,mins,maxs;
    QAngle ang;
    obj->GetPosition(&pos,&ang);
    const float sphere=obj->GetSphereRadius();
    if (collide)
        physcollision->CollideGetAABB(&mins,&maxs,collide,pos,ang);
    else if(sphere>0)
    { mins=pos-Vector(sphere,sphere,sphere); maxs=pos+Vector(sphere,sphere,sphere); }
    else return;

    // Sample each collision volume above its lowest world-space point.
    const Vector center((mins.x+maxs.x)*0.5f,(mins.y+maxs.y)*0.5f,mins.z+depth+8);
    // Do not reject here on an invalid central column: a long body may
    // touch snow only at the edges, or span a cliff. All samples test BSP.
    const int nx=clamp((int)ceilf((maxs.x-mins.x)/14.0f),1,4);
    const int ny=clamp((int)ceilf((maxs.y-mins.y)/14.0f),1,4);
    const float sx=(maxs.x-mins.x)/nx, sy=(maxs.y-mins.y)/ny;
    const float rx=clamp(sx*0.78f,3.0f,45.0f);
    const float ry=clamp(sy*0.78f,3.0f,45.0f);
    for(int iy=0;iy<ny;++iy)
    for(int ix=0;ix<nx;++ix)
    {
        Vector sample(mins.x+(ix+0.5f)*sx,mins.y+(iy+0.5f)*sy,center.z);
        trace_t ground;
        if(!SnowGround(sample,depth*2.0f+20.0f,ground)) continue;
        float lower=0;
        if(collide)
        {
            trace_t hit;
            Ray_t ray;
            // Start below the geometry and rise through the snowpack. A
            // hit within its depth is a real collision-volume intersection.
            const Vector lo=ground.endpos+Vector(0,0,-1.0f);
            const Vector hi=ground.endpos+Vector(0,0,depth+2.0f);
            ray.Init(lo,hi);
            physcollision->TraceBox(ray,collide,pos,ang,&hit);
            if(!hit.startsolid && hit.fraction>=1) continue;
            lower=hit.startsolid?0.0f:MAX(0.0f,hit.endpos.z-ground.endpos.z);
        }
        else
        {
            float x=sample.x-pos.x, y=sample.y-pos.y;
            float r2=sphere*sphere-x*x-y*y;
            if(r2<0) continue;
            lower=MAX(0.0f,pos.z-sqrtf(r2)-ground.endpos.z);
        }
        float penetration=clamp(depth-lower,0.0f,depth);
        if(penetration<0.08f) continue;
        // Radius follows the size of the sampled collision volume.
        SnowStamp(ent,bodyIndex*16+iy*4+ix,ground.endpos,
          Vector(rx,ry,0),penetration*1.08f,2,true);
    }
}

// Each simulated stone owns a real server entity with a solid bounding box.
// The existing controller remains responsible for rendering and swept motion.
class CGabeHailstone : public CBaseEntity
{
public:
    DECLARE_CLASS(CGabeHailstone,CBaseEntity);
    void Spawn()
    {
        BaseClass::Spawn();
        SetMoveType(MOVETYPE_NONE);
        SetSolid(SOLID_BBOX);
        SetCollisionGroup(COLLISION_GROUP_NONE);
        AddEffects(EF_NODRAW);
        SetRadius(MAX(0.25f,gabe_weather_hail_size.GetFloat()*0.5f));
        m_takedamage=DAMAGE_NO;
        SetThink(&CGabeHailstone::Expire);
        SetNextThink(gpGlobals->curtime+3.5f);
    }
    void SetRadius(float radius)
    {
        Vector extent(radius,radius,radius);
        UTIL_SetSize(this,-extent,extent);
    }
    void Expire(){SetSolid(SOLID_NONE);UTIL_Remove(this);}
    virtual int UpdateTransmitState(){return SetTransmitState(FL_EDICT_DONTSEND);}
};
LINK_ENTITY_TO_CLASS(gabe_hailstone,CGabeHailstone);

class CGabeHailController : public CBaseEntity
{
public:
    DECLARE_CLASS(CGabeHailController,CBaseEntity);
    DECLARE_SERVERCLASS();
    CGabeHailController();
    virtual void Spawn() {SetSolid(SOLID_NONE);SetMoveType(MOVETYPE_NONE);}
    virtual int UpdateTransmitState(){return SetTransmitState(FL_EDICT_ALWAYS);}
    void UpdateHail(float now);
    virtual void UpdateOnRemove();
private:
    struct Stone
    {
        CHandle<CGabeHailstone> entity;
        Vector pos,vel;
        float radius,expires;
        int serial,bounces;
        bool active;
    };
    Stone m_stones[GABE_HAIL_MAX];
    CNetworkArray(Vector,m_HailPos,GABE_HAIL_MAX);
    CNetworkArray(Vector,m_HailState,GABE_HAIL_MAX); // radius, serial, reserved
    float m_last,m_nextNet,m_carry;
    int m_nextSerial,m_nextPlayer;
    bool SpawnStone(Stone &h,float now);
    void StepStone(Stone &h,float now,float dt);
    void Publish();
    void Retire(Stone &h);
};
LINK_ENTITY_TO_CLASS(gabe_hail_controller,CGabeHailController);
IMPLEMENT_SERVERCLASS_ST(CGabeHailController,DT_GabeHailController)
    SendPropArray3(SENDINFO_ARRAY3(m_HailPos),SendPropVector(SENDINFO_ARRAY(m_HailPos),-1,SPROP_COORD)),
    SendPropArray3(SENDINFO_ARRAY3(m_HailState),SendPropVector(SENDINFO_ARRAY(m_HailState),-1,SPROP_NOSCALE)),
END_SEND_TABLE()

CGabeHailController::CGabeHailController():m_last(0),m_nextNet(0),m_carry(0),m_nextSerial(1),m_nextPlayer(0)
{
    const Vector zero(0,0,0);
    for(int i=0;i<GABE_HAIL_MAX;++i)
    {
        m_stones[i].active=false;
        m_stones[i].entity=NULL;
        m_HailPos.Set(i,zero);m_HailState.Set(i,zero);
    }
}
static CHandle<CGabeHailController> g_hHail;

bool CGabeHailController::SpawnStone(Stone &h,float now)
{
    CBasePlayer *player=NULL;
    int count=gpGlobals->maxClients;
    for(int j=0;j<count;++j)
    {
        m_nextPlayer=(m_nextPlayer%count)+1;
        CBasePlayer *p=UTIL_PlayerByIndex(m_nextPlayer);
        if(p&&p->IsAlive()){player=p;break;}
    }
    if(!player)return false;
    Vector base=player->EyePosition();
    base.x+=random->RandomFloat(-440,440);
    base.y+=random->RandomFloat(-440,440);
    Ray_t ray; CTraceFilterWorldOnly filter;trace_t sky;
    ray.Init(base,base+Vector(0,0,MAX_TRACE_LENGTH));
    enginetrace->TraceRay(ray,MASK_SOLID_BRUSHONLY,&filter,&sky);
    if(sky.startsolid||sky.allsolid||sky.fraction>=1 ||
       !(sky.surface.flags&(SURF_SKY|SURF_SKY2D)))return false;
    float radius=MAX(0.25f,gabe_weather_hail_size.GetFloat()*0.5f*random->RandomFloat(0.75f,1.25f));
    Vector pos=base;
    pos.z=MIN(sky.endpos.z-radius-3.0f,base.z+random->RandomFloat(180,430));
    if(pos.z<base.z+24)return false;
    Vector extent(radius,radius,radius); trace_t blocked;
    UTIL_TraceHull(pos,pos,-extent,extent,MASK_SOLID,NULL,COLLISION_GROUP_NONE,&blocked);
    if(blocked.startsolid||blocked.allsolid)return false;
    CBaseEntity *ent=CreateEntityByName("gabe_hailstone");
    if(!ent)return false;
    ent->SetAbsOrigin(pos);
    if(DispatchSpawn(ent)<0)return false;
    CGabeHailstone *stone=static_cast<CGabeHailstone*>(ent);
    stone->SetRadius(radius);
    h.entity=stone;
    h.pos=pos;h.vel=Gabe_WeatherWind(now);
    h.vel.x+=random->RandomFloat(-35,35);h.vel.y+=random->RandomFloat(-35,35);
    h.vel.z=-gabe_weather_hail_speed.GetFloat()*random->RandomFloat(0.80f,1.0f);
    h.radius=radius;h.expires=now+3.5f;h.bounces=0;
    h.serial=m_nextSerial++;if(m_nextSerial>65530)m_nextSerial=1;
    h.active=true;return true;
}

static const char *const s_hailHits[]={"gabe/weather/hail_hit1.wav","gabe/weather/hail_hit2.wav","gabe/weather/hail_hit3.wav"};
static float s_nextHailSound=0;
static void HailImpactSound(const Vector &pos,float speed)
{
    if(speed<100||gpGlobals->curtime<s_nextHailSound)return;
    s_nextHailSound=gpGlobals->curtime+0.075f;
    CPASFilter filter(pos);
    EmitSound_t ep;
    ep.m_nChannel=CHAN_AUTO;ep.m_pSoundName=s_hailHits[random->RandomInt(0,2)];
    ep.m_flVolume=clamp(speed/1000.0f,0.1f,0.55f);ep.m_SoundLevel=SNDLVL_65dB;
    ep.m_nPitch=random->RandomInt(90,110);ep.m_pOrigin=&pos;
    CBaseEntity::EmitSound(filter,0,ep);
}

void CGabeHailController::StepStone(Stone &h,float now,float dt)
{
    if(!h.entity.Get() || h.entity->IsMarkedForDeletion() || now>=h.expires){Retire(h);return;}
    const Vector wind=Gabe_WeatherWind(now);
    h.vel.x+=(wind.x-h.vel.x)*MIN(dt*1.5f,1.0f);
    h.vel.y+=(wind.y-h.vel.y)*MIN(dt*1.5f,1.0f);
    h.vel.z=MAX(-gabe_weather_hail_speed.GetFloat(),h.vel.z-800.0f*dt);
    Vector extent(h.radius,h.radius,h.radius);
    float remain=dt;
    for(int hitCount=0;hitCount<2 && remain>0.0001f;++hitCount)
    {
        Vector end=h.pos+h.vel*remain;
        trace_t tr;
        UTIL_TraceHull(h.pos,end,-extent,extent,MASK_SOLID,h.entity.Get(),COLLISION_GROUP_NONE,&tr);
        if(tr.startsolid||tr.allsolid){Retire(h);return;}
        if(tr.fraction>=1.0f){h.pos=end;break;}
        if(tr.surface.flags&(SURF_SKY|SURF_SKY2D)){Retire(h);return;}
        h.pos=tr.endpos+tr.plane.normal*0.08f;
        IPhysicsObject *body=NULL;
        CBaseEntity *target=tr.m_pEnt;
        if(target&&!target->IsWorld()&&!target->IsPlayer()&&!target->IsNPC())
        {
            body=target->VPhysicsGetObject();
            if(tr.physicsbone>0)
            {
                IPhysicsObject *list[VPHYSICS_MAX_OBJECT_LIST_COUNT];
                int n=target->VPhysicsGetObjectList(list,ARRAYSIZE(list));
                if(tr.physicsbone<n&&tr.physicsbone<ARRAYSIZE(list))body=list[tr.physicsbone];
            }
        }
        Vector targetVel(0,0,0);
        if(body&&body->IsMoveable())body->GetVelocityAtPoint(tr.endpos,&targetVel);
        Vector relative=h.vel-targetVel;
        float inward=DotProduct(relative,tr.plane.normal);
        if(inward>=0){Retire(h);return;}
        HailImpactSound(tr.endpos,-inward);
        float restitution=gabe_weather_hail_bounce.GetFloat();
        if(body&&body->IsMoveable())
        {
            float impulse=GabeSnowMath::HailImpulse(-inward,h.radius,restitution,gabe_weather_hail_force.GetFloat());
            if(impulse>0.001f)
            {body->Wake();body->ApplyForceOffset(-tr.plane.normal*impulse,tr.endpos);}
        }
        Vector tangent=relative-tr.plane.normal*inward;
        h.vel=tangent*0.72f-tr.plane.normal*(inward*restitution)+targetVel;
        // End a stone after repeated bounces or losing most of its energy.
        if(++h.bounces>=5||h.vel.LengthSqr()<900.0f){Retire(h);return;}
        remain*=1.0f-tr.fraction;
    }
    if(h.entity.Get())h.entity->SetAbsOrigin(h.pos);
}

void CGabeHailController::Retire(Stone &h)
{
    if(h.entity.Get()&&!h.entity->IsMarkedForDeletion())h.entity->Expire();
    h.entity=NULL;
    h.active=false;
}

void CGabeHailController::UpdateOnRemove()
{
    for(int i=0;i<GABE_HAIL_MAX;++i)Retire(m_stones[i]);
    BaseClass::UpdateOnRemove();
}

void CGabeHailController::Publish()
{
    for(int i=0;i<GABE_HAIL_MAX;++i)
    {
        Stone &h=m_stones[i];
        if(h.active)
        {
            m_HailPos.Set(i,h.pos);
            m_HailState.Set(i,Vector(h.radius,float(h.serial),0));
        }
        else if(m_HailState[i].x!=0) m_HailState.Set(i,Vector(0,0,0));
    }
}

void CGabeHailController::UpdateHail(float now)
{
    if(now<m_last)
    {
        for(int i=0;i<GABE_HAIL_MAX;++i)Retire(m_stones[i]);
        m_nextNet=now;m_carry=0;m_last=now;Publish();return;
    }
    float dt=clamp(now-m_last,0.0f,0.075f);m_last=now;
    if(dt<=0)return;
    if(!gabe_weather_hail_physics.GetBool())
    {
        for(int i=0;i<GABE_HAIL_MAX;++i)Retire(m_stones[i]);
        m_carry=0;
    }
    else
    {
        for(int i=0;i<GABE_HAIL_MAX;++i)
            if(m_stones[i].active)StepStone(m_stones[i],now,dt);
        if(Gabe_WeatherMode()==GABE_WEATHER_HAIL)
        {
            m_carry=MIN(24.0f,m_carry+dt*gabe_weather_hail_rate.GetFloat()*gabe_weather_intensity.GetFloat());
            int attempts=MIN(24,(int)m_carry);m_carry-=attempts;
            for(int i=0;i<GABE_HAIL_MAX&&attempts>0;++i)
            {
                if(m_stones[i].active)continue;
                --attempts;SpawnStone(m_stones[i],now);
            }
        }
        else m_carry=0;
    }
    if(now>=m_nextNet){Publish();m_nextNet=now+0.05f;}
}

class CGabeSnowSystem : public CAutoGameSystemPerFrame
{
public:
    CGabeSnowSystem():CAutoGameSystemPerFrame("GabeSnowSystem"),
      m_bActive(false),m_lastDepth(0),m_lastTrack(0),m_bodyOffset(0),m_hCursor(NULL) {}
    virtual void LevelInitPostEntity()
    {
        gabe_snow_depth.SetValue(0.0f);
        gabe_weather_puddle_amount.SetValue(0.0f);
        g_hHail=NULL;
        CBaseEntity *hail=CreateEntityByName("gabe_hail_controller");
        if(hail&&DispatchSpawn(hail)>=0)g_hHail=static_cast<CGabeHailController*>(hail);
        m_lastDepth=m_lastTrack=gpGlobals->curtime;
        m_hCursor=NULL; m_bodyOffset=0;
        for (int i=0;i<MAX_EDICTS;++i) m_step[i].h=NULL;
        for (int i=0;i<ARRAYSIZE(g_SnowSounds);++i)
            enginesound->PrecacheSound(g_SnowSounds[i],true);
        s_nextHailSound=0;
        for(int i=0;i<ARRAYSIZE(s_hailHits);++i)enginesound->PrecacheSound(s_hailHits[i],true);
        g_nextPage=0;
        for(int i=0;i<GABE_SNOW_PAGES;++i)
        {
            g_hSnowPages[i]=NULL;
            CBaseEntity *ent=CreateEntityByName("gabe_snow_controller");
            if(!ent)continue;
            CGabeSnowController *page=static_cast<CGabeSnowController *>(ent);
            page->SetPage(i);
            if(DispatchSpawn(page)<0)continue;
            g_hSnowPages[i]=page;
        }
        m_bActive=true;
    }
    virtual void LevelShutdownPreEntity()
    {
        m_bActive=false;
        g_hHail=NULL;gabe_weather_puddle_amount.SetValue(0.0f);
        for(int i=0;i<GABE_SNOW_PAGES;++i)g_hSnowPages[i]=NULL;
        m_hCursor=NULL; m_bodyOffset=0;
        gabe_snow_depth.SetValue(0.0f);
    }
    virtual void FrameUpdatePostEntityThink()
    {
        if(!m_bActive) return;
        float now=gpGlobals->curtime;
        if(g_hHail.Get())g_hHail->UpdateHail(now);
        if(now<m_lastDepth||now<m_lastTrack)
        {m_lastDepth=m_lastTrack=now;return;}
        bool havePage=false;
        for(int i=0;i<GABE_SNOW_PAGES;++i)if(g_hSnowPages[i].Get())havePage=true;
        if(now-m_lastDepth>=0.25f)
        {
            float dt=MIN(now-m_lastDepth,1.0f); m_lastDepth=now;
            float old=gabe_snow_depth.GetFloat(), depth=old;
            if(gabe_snow_temperature.GetFloat()>0 ||
               (!Gabe_IsSnowing()&&gabe_snow_melt_when_off.GetBool()))
                depth-=gabe_snow_meltrate.GetFloat()*dt;
            else if(Gabe_IsSnowing() && gabe_snow_intensity.GetFloat()>0)
                depth+=gabe_snow_rate.GetFloat()*dt*gabe_snow_intensity.GetFloat();
            depth=clamp(depth,0.0f,gabe_snow_maxdepth.GetFloat());
            if(fabsf(depth-old)>0.00001f) gabe_snow_depth.SetValue(depth);
            float water=GabeSnowMath::PuddleAmount(gabe_weather_puddle_amount.GetFloat(),dt,
                gabe_weather_puddles.GetBool(),Gabe_WeatherMode()==GABE_WEATHER_RAIN,
                gabe_weather_intensity.GetFloat(),gabe_weather_puddle_rate.GetFloat(),
                gabe_weather_puddle_evap.GetFloat(),
                gabe_snow_temperature.GetFloat()>0?MAX(0.0f,old-depth):0.0f);
            if(fabsf(water-gabe_weather_puddle_amount.GetFloat())>0.00001f)
                gabe_weather_puddle_amount.SetValue(water);
            if(old<=0.04f || depth<=0.04f)ClearAllSnowStamps();
            else for(int i=0;i<GABE_SNOW_PAGES;++i)
                if(g_hSnowPages[i].Get())g_hSnowPages[i]->AdvanceRefill(dt*gabe_snow_intensity.GetFloat());
        }
        if(!havePage||now-m_lastTrack<0.10f) return;
        m_lastTrack=now;
        float depth=gabe_snow_depth.GetFloat();
        if(depth<0.20f && !gabe_weather_wind_physics.GetBool()) return;
        for(int i=1;i<=gpGlobals->maxClients;++i)
        {
            CBasePlayer *player=UTIL_PlayerByIndex(i);
            if(depth>=0.20f && player&&player->IsAlive()) Walk(player,depth);
        }
        // Bounded cursor-based pass; NPCs and physics entities share it.
        int bodyBudget=gabe_snow_physics_budget.GetInt();
        CBaseEntity *ent=m_hCursor.Get();
        if(!ent) {ent=gEntList.FirstEnt();m_bodyOffset=0;}
        int examined=0;
        while(ent&&examined++<160)
        {
            if(depth>=0.20f && ent->IsNPC()&&ent->IsAlive()) Walk(ent,depth);
            if(((depth>=0.20f && gabe_snow_physics.GetBool()) || gabe_weather_wind_physics.GetBool()) && !ent->IsPlayer() && !ent->IsNPC() &&
               ent->GetMoveType()==MOVETYPE_VPHYSICS)
            {
                IPhysicsObject *objects[VPHYSICS_MAX_OBJECT_LIST_COUNT];
                int n=clamp(ent->VPhysicsGetObjectList(objects,ARRAYSIZE(objects)),0,(int)ARRAYSIZE(objects));
                int body=m_bodyOffset;
                while(body<n&&bodyBudget>0)
                {
                    if(depth>=0.20f && gabe_snow_physics.GetBool()) SamplePhysicsBody(ent,body,objects[body],depth);
                    IPhysicsObject *obj=objects[body];
                    if(gabe_weather_wind_physics.GetBool() && obj && obj->IsMoveable())
                    {
                        Vector pos; QAngle ang; obj->GetPosition(&pos,&ang);
                        trace_t sky; Ray_t ray; CTraceFilterWorldOnly filter;
                        ray.Init(pos,pos+Vector(0,0,MAX_TRACE_LENGTH));
                        enginetrace->TraceRay(ray,MASK_SOLID_BRUSHONLY,&filter,&sky);
                        if(!sky.startsolid && sky.fraction<1 && (sky.surface.flags&(SURF_SKY|SURF_SKY2D)))
                        {
                            Vector wind=Gabe_WeatherWind(now), vel, angular;
                            obj->GetVelocity(&vel,&angular); vel.z=0;
                            Vector force=(wind-vel)*MIN(obj->GetMass(),100.0f)*0.15f;
                            if(wind.LengthSqr()>1.0f) obj->ApplyForceCenter(force);
                        }
                    }
                    ++body; --bodyBudget;
                }
                if(body<n)
                { m_hCursor=ent; m_bodyOffset=body; return; }
            }
            m_bodyOffset=0;
            ent=gEntList.NextEnt(ent);
            if(bodyBudget<=0) break;
        }
        m_hCursor=ent;
    }
private:
    struct StepState
    {
        EHANDLE h; Vector last; bool right; bool grounded;
    };
    StepState m_step[MAX_EDICTS];
    bool m_bActive;
    float m_lastDepth,m_lastTrack;
    int m_bodyOffset;
    EHANDLE m_hCursor;

    void Walk(CBaseEntity *ent,float depth)
    {
        if(!gabe_snow_tracks.GetBool()&&!gabe_snow_footsteps.GetBool())return;
        int index=ent->entindex();
        if(index<=0||index>=MAX_EDICTS)return;
        StepState &state=m_step[index];
        Vector org=ent->GetAbsOrigin();
        if(state.h.Get()!=ent)
        {state.h=ent;state.last=org;state.right=false;state.grounded=false;}
        if(!(ent->GetFlags()&FL_ONGROUND))
        {state.grounded=false;state.last=org;return;}
        Vector movement=org-state.last; movement.z=0;
        float distance=movement.Length();
        if(!state.grounded)
        {state.grounded=true;state.last=org;return;}
        if(distance<20.0f) return;
        if(distance>140.0f){state.last=org;return;} // don't stamp across teleports
        Vector dir=movement/distance;
        Vector side(-dir.y,dir.x,0);
        float yaw=atan2f(dir.y,dir.x);
        state.right=!state.right; state.last=org;
        Vector foot=org+side*(state.right?5.5f:-5.5f)+dir*2.0f;
        trace_t ground;
        if(!SnowGround(foot+Vector(0,0,8),24.0f,ground))return;
        if(fabsf(ground.endpos.z-org.z)>8.0f) return;
        if(gabe_snow_tracks.GetBool())
        {
            // Two overlapping lobes: heel and toe form a boot-shaped dent.
            SnowStamp(ent,0,ground.endpos-dir*2.0f,
              Vector(3.1f,2.7f,yaw),depth*0.78f,1,false);
            SnowStamp(ent,0,ground.endpos+dir*2.9f,
              Vector(4.2f,3.1f,yaw),depth*0.96f,1,false);
        }
        SnowCrunch(ent,ground.endpos);
    }
};
static CGabeSnowSystem g_SnowSystem;

// Only the host, dedicated console or RCON may modify server weather.
// Numeric command arguments use a whitelist, never arbitrary commands.
CON_COMMAND_F(gabe_snow_set,"Set a server snow parameter (admin only).",FCVAR_GAMEDLL)
{
    if(!UTIL_IsCommandIssuedByServerAdmin())
    { Warning("Snow settings require the server host or RCON.\n");return;}
    if(args.ArgC()!=3) return;
    ConVar *vars[]={&gabe_snow,&gabe_snow_rate,&gabe_snow_maxdepth,&gabe_snow_temperature,
      &gabe_snow_meltrate,&gabe_snow_depth,&gabe_snow_intensity,&gabe_snow_fallspeed,
      &gabe_snow_windspeed,&gabe_snow_winddir,&gabe_snow_tracks,&gabe_snow_physics,
      &gabe_snow_footsteps,&gabe_snow_refill,&gabe_snow_melt_when_off,
      &gabe_weather_mode,&gabe_weather_intensity,&gabe_weather_rain_speed,&gabe_weather_hail_speed,
      &gabe_weather_hail_size,&gabe_weather_gust,&gabe_weather_gust_period,&gabe_weather_wind_physics,
      &gabe_weather_hail_physics,&gabe_weather_hail_rate,&gabe_weather_hail_bounce,&gabe_weather_hail_force,
      &gabe_weather_puddles,&gabe_weather_puddle_amount,&gabe_weather_puddle_rate,&gabe_weather_puddle_evap,&gabe_weather_puddle_depth};
    char *end=NULL;
    double value=strtod(args[2],&end);
    if(end==args[2]||*end||value!=value||value<-100000||value>100000)return;
    for(int i=0;i<ARRAYSIZE(vars);++i)
      if(!Q_stricmp(args[1],vars[i]->GetName()))
      {
          const bool wasSnowing = Gabe_IsSnowing();
          vars[i]->SetValue((float)value);
          if (!wasSnowing && Gabe_IsSnowing())
              GabeAchievementProgress(UTIL_GetCommandClient(), GABE_ENABLE_SNOW);
          return;
      }
}
CON_COMMAND_F(gabe_snow_clear,"Clear snow and all tracks (admin only).",FCVAR_GAMEDLL)
{
    if(!UTIL_IsCommandIssuedByServerAdmin())return;
    gabe_snow_depth.SetValue(0.0f);
    ClearAllSnowStamps();
}
CON_COMMAND_F(gabe_weather_puddle_clear,"Clear standing water (admin only).",FCVAR_GAMEDLL)
{
    if(UTIL_IsCommandIssuedByServerAdmin())gabe_weather_puddle_amount.SetValue(0.0f);
}
#endif // !CLIENT_DLL
