// Gabe-Mod dynamic weather v9 (seasons, cloud profiles and variable wind). Compile this file in BOTH DLLs.
#include "cbase.h"
#include "gabe_snow_shared.h"
#include "gabe_snow_math.h"
#include "gabe_weather_wind.h"
#include "igamesystem.h"
#include "basehlcombatweapon_shared.h"
#include "in_buttons.h"
#ifndef CLIENT_DLL
#include "entitylist.h"
#include "player.h"
#include "engine/IEngineTrace.h"
#include "engine/IEngineSound.h"
#include "recipientfilter.h"
#include "vphysics_interface.h"
#include "physics_shared.h"
#endif
#ifndef CLIENT_DLL
#include "gabe_achievements.h"
#endif
#include "tier0/memdbgon.h"

// Server-controllable replicated values. No FCVAR_NOTIFY on changing depth.
ConVar gabe_snow("gabe_snow", "0", FCVAR_REPLICATED | FCVAR_NOTIFY, "Enable snowfall.", true, 0, false, 0);
ConVar gabe_snow_rate("gabe_snow_rate", "0.20", FCVAR_REPLICATED, "Accumulation units/sec.", true, 0, false, 0);
ConVar gabe_snow_maxdepth("gabe_snow_maxdepth", "16", FCVAR_REPLICATED, "Maximum depth.", true, 0, false, 0);
ConVar gabe_snow_temperature("gabe_snow_temperature", "-4", FCVAR_REPLICATED, "Temperature in Celsius.", true, -50, false, 0);
ConVar gabe_snow_meltrate("gabe_snow_meltrate", "0.15", FCVAR_REPLICATED, "Melting units/sec.", true, 0, false, 0);
ConVar gabe_snow_depth("gabe_snow_depth", "0", FCVAR_REPLICATED, "Current undisturbed snow depth.", true, 0, false, 0);
ConVar gabe_snow_intensity("gabe_snow_intensity", "1.2", FCVAR_REPLICATED, "Snowfall particle multiplier.", true, 0, false, 0);
ConVar gabe_snow_fallspeed("gabe_snow_fallspeed", "65", FCVAR_REPLICATED, "Snowfall speed.", true, 10, false, 0);
ConVar gabe_snow_windspeed("gabe_snow_windspeed", "211.2", FCVAR_REPLICATED,
    "Sustained wind in Source units/sec (17.6 = 1 mph; 2904 = 165 mph).", true, 0, true, GabeWind::MaxUnits);
ConVar gabe_snow_winddir("gabe_snow_winddir", "0", FCVAR_REPLICATED, "Wind yaw.", true, 0, false, 0);
ConVar gabe_snow_tracks("gabe_snow_tracks", "1", FCVAR_REPLICATED, "Player/NPC footprint deformation.", true, 0, false, 0);
ConVar gabe_snow_physics("gabe_snow_physics", "1", FCVAR_REPLICATED, "Physics collision geometry deforms snow.", true, 0, false, 0);
ConVar gabe_snow_footsteps("gabe_snow_footsteps", "1", FCVAR_REPLICATED, "Snow crunch sounds.", true, 0, false, 0);
ConVar gabe_snow_refill("gabe_snow_refill", "0.8", FCVAR_REPLICATED, "Track refill rate in units/sec during snowfall.", true, 0, false, 0);
ConVar gabe_snow_melt_when_off("gabe_snow_melt_when_off", "1", FCVAR_REPLICATED, "Melt snow when snowfall stops.", true, 0, false, 0);

ConVar gabe_weather_mode("gabe_weather_mode", "-1", FCVAR_REPLICATED, "-1 legacy, 0 clear, 1 rain, 2 snow, 3 hail.", true, -1, false, 0);
ConVar gabe_weather_intensity("gabe_weather_intensity", "1", FCVAR_REPLICATED, "Rain/hail density multiplier.", true, 0, false, 0);
ConVar gabe_weather_rain_speed("gabe_weather_rain_speed", "600", FCVAR_REPLICATED, "Rain fall speed.", true, 100, false, 0);
ConVar gabe_weather_hail_speed("gabe_weather_hail_speed", "850", FCVAR_REPLICATED, "Hail fall speed.", true, 200, false, 0);
ConVar gabe_weather_hail_size("gabe_weather_hail_size", "2", FCVAR_REPLICATED, "Hail diameter in Source units.", true, 0.5, false, 0);
ConVar gabe_weather_gust("gabe_weather_gust", "0", FCVAR_REPLICATED,
    "Maximum extra random gust in Source units/sec (17.6 = 1 mph).", true, 0, true, GabeWind::MaxUnits);
ConVar gabe_weather_gust_period("gabe_weather_gust_period", "8", FCVAR_REPLICATED,
    "Nominal spacing between randomly timed gusts in seconds.", true, 1, true, 120);
// Replicate once per map; clients sample the same time-dependent wind field.
static ConVar gabe_weather_wind_seed("gabe_weather_wind_seed", "1", FCVAR_REPLICATED,
    "Shared wind pattern seed.", true, 1, true, 1000000);
ConVar gabe_weather_wind_physics("gabe_weather_wind_physics", "0", FCVAR_REPLICATED, "Apply wind to exposed physics bodies.", true, 0, false, 0);
ConVar gabe_weather_hail_physics("gabe_weather_hail_physics", "1", FCVAR_REPLICATED, "Server-simulated hail with hull collisions and prop impulses.", true, 0, false, 0);
ConVar gabe_weather_hail_rate("gabe_weather_hail_rate", "60", FCVAR_REPLICATED, "Physical hail spawn attempts per second at intensity 1.", true, 1, false, 0);
ConVar gabe_weather_hail_bounce("gabe_weather_hail_bounce", "0.42", FCVAR_REPLICATED, "Hail restitution.", true, 0, false, 0);
ConVar gabe_weather_hail_force("gabe_weather_hail_force", "1", FCVAR_REPLICATED, "Hail impact impulse multiplier.", true, 0, false, 0);
ConVar gabe_weather_puddles("gabe_weather_puddles", "1", FCVAR_REPLICATED, "Enable rain puddles.", true, 0, false, 0);
ConVar gabe_weather_puddle_amount("gabe_weather_puddle_amount", "0", FCVAR_REPLICATED, "Current water coverage factor.", true, 0, false, 0);
ConVar gabe_weather_puddle_rate("gabe_weather_puddle_rate", "0.04", FCVAR_REPLICATED, "Puddle buildup per second at intensity 1.", true, 0, false, 0);
ConVar gabe_weather_puddle_evap("gabe_weather_puddle_evap", "0.012", FCVAR_REPLICATED, "Puddle drying rate per second.", true, 0, false, 0);
ConVar gabe_weather_puddle_depth("gabe_weather_puddle_depth", "1.5", FCVAR_REPLICATED, "Maximum visual standing-water depth in units.", true, 0.2, false, 0);
// Dynamic Weather V5. State stays server-authoritative; the existing
// precipitation renderer still sees only CLEAR, RAIN, SNOW or HAIL.
ConVar gabe_weather_auto("gabe_weather_auto", "1", FCVAR_REPLICATED, "Automatic changing weather.", true, 0, false, 0);
ConVar gabe_weather_timescale("gabe_weather_timescale", "1", FCVAR_REPLICATED, "Weather time multiplier.", true, 0.1, false, 0);
ConVar gabe_weather_lightning("gabe_weather_lightning", "1", FCVAR_REPLICATED, "Allow lightning during thunderstorms.", true, 0, false, 0);
ConVar gabe_weather_thunderstorm("gabe_weather_thunderstorm", "0", FCVAR_REPLICATED, "Current thunderstorm state; manual control when auto is off.", true, 0, false, 0);
ConVar gabe_weather_humidity("gabe_weather_humidity", "55", FCVAR_REPLICATED, "Current relative humidity percent.", true, 0, false, 0);
ConVar gabe_weather_pressure("gabe_weather_pressure", "1013", FCVAR_REPLICATED, "Current simulated air pressure (hPa).", true, 950, false, 0);
ConVar gabe_weather_clouds("gabe_weather_clouds", "15", FCVAR_REPLICATED, "Simulated cloud coverage percent.", true, 0, false, 0);
ConVar gabe_weather_forecast("gabe_weather_forecast", "0", FCVAR_REPLICATED, "Next scheduled weather mode.", true, 0, false, 0);
ConVar gabe_weather_forecast_storm("gabe_weather_forecast_storm", "0", FCVAR_REPLICATED, "Next scheduled weather includes lightning.", true, 0, false, 0);
ConVar gabe_weather_forecast_eta("gabe_weather_forecast_eta", "0", FCVAR_REPLICATED, "Seconds until next forecast conditions.", true, 0, false, 0);
ConVar gabe_weather_propcover("gabe_weather_propcover", "1", FCVAR_REPLICATED, "Render snow on outdoor static and moving solid models.", true, 0, false, 0);
ConVar gabe_weather_season_temperature("gabe_weather_season_temperature", "-2", FCVAR_REPLICATED, "Baseline temperature in custom climate mode.", true, -35, false, 0);
ConVar gabe_weather_season("gabe_weather_season", "4", FCVAR_REPLICATED | FCVAR_ARCHIVE,
    "-1 custom, 0 spring, 1 summer, 2 autumn, 3 winter, 4 cycle.", true, -1, true, 4);
ConVar gabe_weather_season_length("gabe_weather_season_length", "1500", FCVAR_REPLICATED | FCVAR_ARCHIVE,
    "Simulated seconds per summer or winter.", true, 60, true, 3600);
ConVar gabe_weather_season_shoulder_length("gabe_weather_season_shoulder_length", "1000", FCVAR_REPLICATED | FCVAR_ARCHIVE,
    "Simulated seconds per spring or autumn.", true, 60, true, 3600);
ConVar gabe_weather_season_current("gabe_weather_season_current", "3", FCVAR_REPLICATED,
    "Current server season (-1 custom, 0 spring through 3 winter).", true, -1, true, 3);
ConVar gabe_weather_season_eta("gabe_weather_season_eta", "0", FCVAR_REPLICATED,
    "Real seconds until the next season (0 if paused or fixed).", true, 0, false, 0);

ConVar gabe_weather_cloud_type(
    "gabe_weather_cloud_type", "-1", FCVAR_REPLICATED,
    "Cloud type:\n"
    "-1 = Automatic\n"
    "0 = Cirrus\n"
    "1 = Cumulus\n"
    "2 = Altocumulus\n"
    "3 = Stratocumulus\n"
    "4 = Stratus\n"
    "5 = Nimbostratus\n"
    "6 = Cumulonimbus\n"
    "7 = Cirrus fibratus\n"
    "8 = Cirrus uncinus\n"
    "9 = Cirrus spissatus\n"
    "10 = Cirrus castellanus\n"
    "11 = Cirrus floccus\n"
    "12 = Cirrostratus fibratus\n"
    "13 = Cirrostratus nebulosus\n"
    "14 = Cirrocumulus stratiformis\n"
    "15 = Cirrocumulus lenticularis\n"
    "16 = Cirrocumulus castellanus\n"
    "17 = Cirrocumulus floccus\n"
    "18 = Altocumulus stratiformis\n"
    "19 = Altocumulus lenticularis\n"
    "20 = Altocumulus castellanus\n"
    "21 = Altocumulus floccus\n"
    "22 = Altocumulus volutus\n"
    "23 = Altocumulus undulatus\n"
    "24 = Altocumulus lacunosus\n"
    "25 = Altostratus translucidus\n"
    "26 = Altostratus opacus\n"
    "27 = Altostratus undulatus\n",
    true, -1, true, GABE_CLOUD_COUNT - 1
);

ConVar gabe_weather_forecast_kind("gabe_weather_forecast_kind", "0", FCVAR_REPLICATED, "Next detailed weather type.", true, 0, true, GABE_KIND_COUNT-1);
ConVar gabe_weather_forecast_cloud("gabe_weather_forecast_cloud", "0", FCVAR_REPLICATED, "Next automatic cloud type.", true, 0, true, GABE_CLOUD_COUNT-1);
ConVar gabe_weather_cloud_render("gabe_weather_cloud_render", "1", FCVAR_REPLICATED, "Draw drifting cloud geometry beneath exposed sky surfaces.", true, 0, false, 0);
ConVar gabe_weather_cloud_height("gabe_weather_cloud_height", "1400", FCVAR_REPLICATED, "Preferred height above the viewpoint for cloud layers.", true, 128, false, 0);
ConVar gabe_weather_hail_vphysics("gabe_weather_hail_vphysics", "1", FCVAR_REPLICATED, "Use actual VPhysics spheres for new physical hailstones.", true, 0, false, 0);
ConVar gabe_weather_surface_physics("gabe_weather_surface_physics", "1", FCVAR_REPLICATED, "Server authoritative puddles and slush interaction.", true, 0, false, 0);
ConVar gabe_weather_slush_amount("gabe_weather_slush_amount", "0", FCVAR_REPLICATED, "Current simulated slush coverage.", true, 0, false, 0);
ConVar gabe_weather_ice_amount("gabe_weather_ice_amount", "0", FCVAR_REPLICATED, "Current solid water-surface ice fraction.", true, 0, false, 0);
ConVar gabe_weather_puddle_ice("gabe_weather_puddle_ice", "0", FCVAR_REPLICATED, "Current frozen puddle fraction.", true, 0, false, 0);
ConVar gabe_weather_freeze_rate("gabe_weather_freeze_rate", "0.035", FCVAR_REPLICATED, "Freezing per second per temperature factor.", true, 0, false, 0);
ConVar gabe_weather_thaw_rate("gabe_weather_thaw_rate", "0.05", FCVAR_REPLICATED, "Thaw per second per temperature factor.", true, 0, false, 0);
ConVar gabe_weather_slush_drag("gabe_weather_slush_drag", "0.6", FCVAR_REPLICATED, "Horizontal slush resistance.", true, 0, false, 0);
ConVar gabe_weather_puddle_drag("gabe_weather_puddle_drag", "0.18", FCVAR_REPLICATED, "Horizontal standing-water resistance.", true, 0, false, 0);
ConVar gabe_weather_ice_collision("gabe_weather_ice_collision", "1", FCVAR_REPLICATED, "Create solid frozen water tiles on outdoor BSP water.", true, 0, false, 0);
ConVar gabe_weather_surface_radius("gabe_weather_surface_radius", "512", FCVAR_REPLICATED, "Radius of surface simulation near active players.", true, 192, false, 0);

ConVar gabe_weather_enabled(
    "gabe_weather_enabled", "1",
    FCVAR_REPLICATED | FCVAR_ARCHIVE | FCVAR_NOTIFY,
    "Master switch for dynamic weather",
    true, 0, true, 1
);


int Gabe_WeatherMode() { 
    if (!Gabe_WeatherEnabled())
        return GABE_WEATHER_CLEAR; 
    return gabe_weather_mode.GetInt(); }
bool Gabe_IsSnowing() {
    if (!Gabe_WeatherEnabled())
        return false;
    return Gabe_WeatherMode() == GABE_WEATHER_SNOW || (Gabe_WeatherMode() == GABE_WEATHER_LEGACY && gabe_snow.GetBool()); }
Vector Gabe_WeatherWind(float time)
{
    if (!Gabe_WeatherEnabled())
        return Vector(0, 0, 0);

    const GabeWind::Sample sample = GabeWind::Evaluate(time,
        gabe_snow_windspeed.GetFloat(), gabe_weather_gust.GetFloat(),
        gabe_snow_winddir.GetFloat(), gabe_weather_gust_period.GetFloat(),
        (unsigned int)gabe_weather_wind_seed.GetInt());
    Vector wind;
    AngleVectors(QAngle(0, sample.yaw, 0), &wind);
    return wind * sample.speed;
}

#ifndef CLIENT_DLL

static ConVar gabe_snow_physics_budget("gabe_snow_physics_budget", "48", 0,
    "Maximum physics body tests per 0.1 sec.", true, 1, false, 0);
static const char* const g_SnowSounds[] = {
    "gabe/snow/crunch1.wav", "gabe/snow/crunch2.wav",
    "gabe/snow/crunch3.wav", "gabe/snow/crunch4.wav"
};

// Only network immutable numeric data. No physics pointer survives a tick.
// Stamp shape = ellipse forward radius, side radius, angle in radians.
// Stamp meta = cut depth, refill counter at creation, kind (1 foot, 2 body).
class CGabeSnowController : public CBaseEntity
{
public:
    DECLARE_CLASS(CGabeSnowController, CBaseEntity);
    DECLARE_SERVERCLASS();
    CGabeSnowController();
    virtual void Spawn();
    virtual int UpdateTransmitState() { return SetTransmitState(FL_EDICT_ALWAYS); }
    void ClearStamps();
    void SetPage(int page) { m_iPage = page; }
    int FindMerge(CBaseEntity* owner, int key, const Vector& pos, const Vector& shape);
    void Stamp(CBaseEntity* owner, int key, const Vector& pos, const Vector& shape,
        float cut, int kind, bool merge);
    void AdvanceRefill(float dt);
    float RefillCounter() const { return m_flRefill.Get(); }
private:
    CNetworkArray(Vector, m_StampPos, GABE_SNOW_PAGE_STAMPS);
    CNetworkArray(Vector, m_StampShape, GABE_SNOW_PAGE_STAMPS);
    CNetworkArray(Vector, m_StampMeta, GABE_SNOW_PAGE_STAMPS);
    CNetworkVar(float, m_flRefill);
    CNetworkVar(int, m_iPage);
    EHANDLE m_hOwner[GABE_SNOW_PAGE_STAMPS];
    int m_iKey[GABE_SNOW_PAGE_STAMPS];
    int m_iCursor;
};
LINK_ENTITY_TO_CLASS(gabe_snow_controller, CGabeSnowController);

IMPLEMENT_SERVERCLASS_ST(CGabeSnowController, DT_GabeSnowController)
SendPropArray3(SENDINFO_ARRAY3(m_StampPos), SendPropVector(SENDINFO_ARRAY(m_StampPos), -1, SPROP_COORD)),
SendPropArray3(SENDINFO_ARRAY3(m_StampShape), SendPropVector(SENDINFO_ARRAY(m_StampShape), -1, SPROP_NOSCALE)),
SendPropArray3(SENDINFO_ARRAY3(m_StampMeta), SendPropVector(SENDINFO_ARRAY(m_StampMeta), -1, SPROP_NOSCALE)),
SendPropFloat(SENDINFO(m_flRefill), 0, SPROP_NOSCALE),
SendPropInt(SENDINFO(m_iPage), 2, SPROP_UNSIGNED),
END_SEND_TABLE()

CGabeSnowController::CGabeSnowController() : m_iCursor(0)
{
    m_flRefill = 0.0f;
    m_iPage = 3;
    Vector zero(0, 0, 0);
    for (int i = 0; i < GABE_SNOW_PAGE_STAMPS; ++i)
    {
        m_StampPos.Set(i, zero); m_StampShape.Set(i, zero); m_StampMeta.Set(i, zero);
        m_iKey[i] = -1; m_hOwner[i] = NULL;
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
    const Vector zero(0, 0, 0);
    for (int i = 0; i < GABE_SNOW_PAGE_STAMPS; ++i)
    {
        if (m_StampMeta[i].x > 0)
        {
            m_StampMeta.Set(i, zero);
            m_StampShape.Set(i, zero);
            m_StampPos.Set(i, zero);
        }
        m_hOwner[i] = NULL; m_iKey[i] = -1;
    }
    m_flRefill = 0.0f; m_iCursor = 0;
}

void CGabeSnowController::AdvanceRefill(float dt)
{
    if (!Gabe_IsSnowing() || gabe_snow_temperature.GetFloat() > 0 ||
        gabe_snow_intensity.GetFloat() <= 0)
        return;
    float delta = gabe_snow_refill.GetFloat() * dt;
    if (delta <= 0) return;
    m_flRefill = m_flRefill.Get() + delta;
    // Rebase on long-running servers to retain floating point precision.
    if (m_flRefill.Get() > 8192.0f)
    {
        for (int i = 0; i < GABE_SNOW_PAGE_STAMPS; ++i)
        {
            Vector meta = m_StampMeta[i];
            if (meta.x <= 0) continue;
            meta.x = MAX(0.0f, meta.x - (m_flRefill.Get() - meta.y));
            meta.y = 0;
            m_StampMeta.Set(i, meta);
        }
        m_flRefill = 0.0f;
    }
}

int CGabeSnowController::FindMerge(CBaseEntity* owner, int key,
    const Vector& pos, const Vector& shape)
{
    float tolerance = MAX(2.0f, MIN(shape.x, shape.y) * 0.55f);
    for (int i = 0; i < GABE_SNOW_PAGE_STAMPS; ++i)
        if (m_hOwner[i].Get() == owner && m_iKey[i] == key && m_StampMeta[i].x > 0 &&
            m_StampPos[i].DistToSqr(pos) <= tolerance * tolerance)
            return i;
    return -1;
}

void CGabeSnowController::Stamp(CBaseEntity* owner, int key, const Vector& pos,
    const Vector& shape, float cut, int kind, bool merge)
{
    if (cut < 0.06f) return;
    const float refill = m_flRefill.Get();
    int slot = -1;
    if (merge)
    {
        slot = FindMerge(owner, key, pos, shape);
        if (slot >= 0)
        {
            float remaining = GabeSnowMath::RemainingCut(m_StampMeta[slot].x, refill, m_StampMeta[slot].y);
            if (fabsf(remaining - cut) < 0.12f && m_StampPos[slot].DistToSqr(pos) < 1.0f &&
                m_StampShape[slot].DistToSqr(shape) < 0.25f)return;
        }
    }

    if (slot < 0)
    {
        // Prefer blank or buried tracks; otherwise replace the oldest slot.
        for (int j = 0; j < GABE_SNOW_PAGE_STAMPS; ++j)
        {
            int i = (m_iCursor + j) % GABE_SNOW_PAGE_STAMPS;
            if (m_StampMeta[i].x <= 0 || m_StampMeta[i].x <= refill - m_StampMeta[i].y)
            {
                slot = i; break;
            }
        }
        if (slot < 0) slot = m_iCursor;
        m_iCursor = (slot + 1) % GABE_SNOW_PAGE_STAMPS;
    }
    m_StampPos.Set(slot, pos);
    m_StampShape.Set(slot, shape);
    m_StampMeta.Set(slot, Vector(cut, refill, float(kind)));
    m_hOwner[slot] = merge ? owner : NULL;
    m_iKey[slot] = merge ? key : -1;
}

// Split the pool across two always-transmitted entities to keep each
// send table below legacy Source property-count limits.
static CHandle<CGabeSnowController> g_hSnowPages[GABE_SNOW_PAGES];
static int g_nextPage = 0;

static void SnowStamp(CBaseEntity* owner, int key, const Vector& pos, const Vector& shape,
    float cut, int kind, bool merge)
{
    CGabeSnowController* page = NULL;
    if (merge)
        for (int i = 0; i < GABE_SNOW_PAGES; ++i)
            if (g_hSnowPages[i].Get() && g_hSnowPages[i]->FindMerge(owner, key, pos, shape) >= 0)
            {
                page = g_hSnowPages[i].Get(); break;
            }
    if (!page)
    {
        for (int i = 0; i < GABE_SNOW_PAGES; ++i)
        {
            int n = g_nextPage;
            g_nextPage = (g_nextPage + 1) % GABE_SNOW_PAGES;
            if (g_hSnowPages[n].Get()) { page = g_hSnowPages[n].Get(); break; }
        }
    }
    if (page)page->Stamp(owner, key, pos, shape, cut, kind, merge);
}
static void ClearAllSnowStamps()
{
    for (int i = 0; i < GABE_SNOW_PAGES; ++i)
        if (g_hSnowPages[i].Get())g_hSnowPages[i]->ClearStamps();
}


static bool SnowGround(const Vector& start, float down, trace_t& tr)
{
    Ray_t ray;
    CTraceFilterWorldAndPropsOnly propFilter;
    CTraceFilterWorldOnly worldFilter;
    ITraceFilter* filter = gabe_weather_propcover.GetBool() ? static_cast<ITraceFilter*>(&propFilter) : static_cast<ITraceFilter*>(&worldFilter);
    const unsigned int mask = gabe_weather_propcover.GetBool() ? MASK_SOLID : MASK_SOLID_BRUSHONLY;
    ray.Init(start, start - Vector(0, 0, down));
    enginetrace->TraceRay(ray, mask | CONTENTS_WATER | CONTENTS_SLIME, filter, &tr);
    if (tr.startsolid || tr.allsolid || tr.fraction >= 1 || tr.plane.normal.z < 0.60f ||
        (tr.contents & (CONTENTS_WATER | CONTENTS_SLIME)) ||
        (tr.surface.flags & (SURF_SKY | SURF_SKY2D | SURF_NODRAW))) return false;
    const Vector above = tr.endpos + Vector(0, 0, 1.0f);
    trace_t sky;
    ray.Init(above, above + Vector(0, 0, MAX_TRACE_LENGTH));
    enginetrace->TraceRay(ray, mask, filter, &sky);
    return !sky.startsolid && !sky.allsolid && sky.fraction < 1 &&
        (sky.surface.flags & (SURF_SKY | SURF_SKY2D));
}

static void SnowCrunch(CBaseEntity* ent, const Vector& pos)
{
    if (!gabe_snow_footsteps.GetBool()) return;
    CPASAttenuationFilter filter(ent);
    EmitSound_t ep;
    ep.m_nChannel = CHAN_AUTO;
    ep.m_pSoundName = g_SnowSounds[random->RandomInt(0, ARRAYSIZE(g_SnowSounds) - 1)];
    ep.m_flVolume = 0.38f;
    ep.m_SoundLevel = SNDLVL_70dB;
    ep.m_nPitch = random->RandomInt(91, 109);
    ep.m_pOrigin = &pos;
    CBaseEntity::EmitSound(filter, ent->entindex(), ep);
}

// Samples the ACTUAL CPhysCollide from underneath to estimate how far the
// collision geometry penetrates the snow, not just the entity's render bbox.
// Bounded 4x4 samples per physics body, including individual ragdoll solids.
static void SamplePhysicsBody(CBaseEntity* ent,
    int bodyIndex, IPhysicsObject* obj, float depth)
{
    if (!obj || !physcollision || obj->IsStatic()) return;
    const CPhysCollide* collide = obj->GetCollide();
    Vector pos, mins, maxs;
    QAngle ang;
    obj->GetPosition(&pos, &ang);
    const float sphere = obj->GetSphereRadius();
    if (collide)
        physcollision->CollideGetAABB(&mins, &maxs, collide, pos, ang);
    else if (sphere > 0)
    {
        mins = pos - Vector(sphere, sphere, sphere); maxs = pos + Vector(sphere, sphere, sphere);
    }
    else return;

    // Sample each collision volume above its lowest world-space point.
    const Vector center((mins.x + maxs.x) * 0.5f, (mins.y + maxs.y) * 0.5f, mins.z + depth + 8);
    // Do not reject here on an invalid central column: a long body may
    // touch snow only at the edges, or span a cliff. All samples test BSP.
    const int nx = clamp((int)ceilf((maxs.x - mins.x) / 14.0f), 1, 4);
    const int ny = clamp((int)ceilf((maxs.y - mins.y) / 14.0f), 1, 4);
    const float sx = (maxs.x - mins.x) / nx, sy = (maxs.y - mins.y) / ny;
    const float rx = clamp(sx * 0.78f, 3.0f, 45.0f);
    const float ry = clamp(sy * 0.78f, 3.0f, 45.0f);
    for (int iy = 0; iy < ny; ++iy)
        for (int ix = 0; ix < nx; ++ix)
        {
            Vector sample(mins.x + (ix + 0.5f) * sx, mins.y + (iy + 0.5f) * sy, center.z);
            trace_t ground;
            if (!SnowGround(sample, depth * 2.0f + 20.0f, ground)) continue;
            float lower = 0;
            if (collide)
            {
                trace_t hit;
                Ray_t ray;
                // Start below the geometry and rise through the snowpack. A
                // hit within its depth is a real collision-volume intersection.
                const Vector lo = ground.endpos + Vector(0, 0, -1.0f);
                const Vector hi = ground.endpos + Vector(0, 0, depth + 2.0f);
                ray.Init(lo, hi);
                physcollision->TraceBox(ray, collide, pos, ang, &hit);
                if (!hit.startsolid && hit.fraction >= 1) continue;
                lower = hit.startsolid ? 0.0f : MAX(0.0f, hit.endpos.z - ground.endpos.z);
            }
            else
            {
                float x = sample.x - pos.x, y = sample.y - pos.y;
                float r2 = sphere * sphere - x * x - y * y;
                if (r2 < 0) continue;
                lower = MAX(0.0f, pos.z - sqrtf(r2) - ground.endpos.z);
            }
            float penetration = clamp(depth - lower, 0.0f, depth);
            if (penetration < 0.08f) continue;
            // Radius follows the size of the sampled collision volume.
            SnowStamp(ent, bodyIndex * 16 + iy * 4 + ix, ground.endpos,
                Vector(rx, ry, 0), penetration * 1.08f, 2, true);
        }
}

// Each simulated stone owns a real server entity with a solid bounding box.
// The existing controller remains responsible for rendering and swept motion.
class CGabeHailstone : public CBaseEntity
{
public:
    DECLARE_CLASS(CGabeHailstone, CBaseEntity);
    void Spawn()
    {
        BaseClass::Spawn();
        SetMoveType(MOVETYPE_NONE);
        SetSolid(SOLID_BBOX);
        SetCollisionGroup(COLLISION_GROUP_NONE);
        AddEffects(EF_NODRAW);
        SetRadius(MAX(0.25f, gabe_weather_hail_size.GetFloat() * 0.5f));
        m_takedamage = DAMAGE_NO;
        SetThink(&CGabeHailstone::Expire);
        SetNextThink(gpGlobals->curtime + 3.5f);
    }
    void SetRadius(float radius)
    {
        Vector extent(radius, radius, radius);
        UTIL_SetSize(this, -extent, extent);
    }
    bool StartSphere(float radius, const Vector& velocity)
    {
        if (!physenv)return false;
        objectparams_t params = g_PhysDefaultObjectParams;
        params.pGameData = static_cast<void*>(this);
        params.mass = clamp(radius * radius * radius * 0.10f * MAX(0.1f, gabe_weather_hail_force.GetFloat()), 0.08f, 2.0f);
        params.volume = 4.18879f * radius * radius * radius;
        params.enableCollisions = true;
        int ice = physprops->GetSurfaceIndex("ice");
        IPhysicsObject* body = physenv->CreateSphereObject(radius, MAX(0, ice), GetAbsOrigin(), GetAbsAngles(), &params, false);
        if (!body)return false;
        VPhysicsSetObject(body); SetMoveType(MOVETYPE_VPHYSICS);
        body->SetVelocity(&velocity, NULL); body->Wake();
        return true;
    }
    void Expire()
    {
        SetSolid(SOLID_NONE); VPhysicsDestroyObject(); UTIL_Remove(this);
    }
    virtual int UpdateTransmitState() { return SetTransmitState(FL_EDICT_DONTSEND); }
};
LINK_ENTITY_TO_CLASS(gabe_hailstone, CGabeHailstone);

class CGabeHailController : public CBaseEntity
{
public:
    DECLARE_CLASS(CGabeHailController, CBaseEntity);
    DECLARE_SERVERCLASS();
    CGabeHailController();
    virtual void Spawn() { SetSolid(SOLID_NONE); SetMoveType(MOVETYPE_NONE); }
    virtual int UpdateTransmitState() { return SetTransmitState(FL_EDICT_ALWAYS); }
    void ClearWeather(float now);
    void UpdateHail(float now);
    virtual void UpdateOnRemove();
private:
    struct Stone
    {
        CHandle<CGabeHailstone> entity;
        Vector pos, vel;
        float radius, expires;
        int serial, bounces;
        bool active, nativePhysics;
    };
    Stone m_stones[GABE_HAIL_MAX];
    CNetworkArray(Vector, m_HailPos, GABE_HAIL_MAX);
    CNetworkArray(Vector, m_HailState, GABE_HAIL_MAX); // radius, serial, reserved
    float m_last, m_nextNet, m_carry;
    int m_nextSerial, m_nextPlayer;
    bool SpawnStone(Stone& h, float now);
    void StepStone(Stone& h, float now, float dt);
    void Publish();
    void Retire(Stone& h);
};
LINK_ENTITY_TO_CLASS(gabe_hail_controller, CGabeHailController);
IMPLEMENT_SERVERCLASS_ST(CGabeHailController, DT_GabeHailController)
SendPropArray3(SENDINFO_ARRAY3(m_HailPos), SendPropVector(SENDINFO_ARRAY(m_HailPos), -1, SPROP_COORD)),
SendPropArray3(SENDINFO_ARRAY3(m_HailState), SendPropVector(SENDINFO_ARRAY(m_HailState), -1, SPROP_NOSCALE)),
END_SEND_TABLE()

CGabeHailController::CGabeHailController() :m_last(0), m_nextNet(0), m_carry(0), m_nextSerial(1), m_nextPlayer(0)
{
    const Vector zero(0, 0, 0);
    for (int i = 0; i < GABE_HAIL_MAX; ++i)
    {
        m_stones[i].active = false;
        m_stones[i].entity = NULL;
        m_HailPos.Set(i, zero); m_HailState.Set(i, zero);
    }
}
static CHandle<CGabeHailController> g_hHail;

bool CGabeHailController::SpawnStone(Stone& h, float now)
{
    CBasePlayer* player = NULL;
    int count = gpGlobals->maxClients;
    for (int j = 0; j < count; ++j)
    {
        m_nextPlayer = (m_nextPlayer % count) + 1;
        CBasePlayer* p = UTIL_PlayerByIndex(m_nextPlayer);
        if (p && p->IsAlive()) { player = p; break; }
    }
    if (!player)return false;
    Vector base = player->EyePosition();
    base.x += random->RandomFloat(-440, 440);
    base.y += random->RandomFloat(-440, 440);
    Ray_t ray; CTraceFilterWorldOnly filter; trace_t sky;
    ray.Init(base, base + Vector(0, 0, MAX_TRACE_LENGTH));
    enginetrace->TraceRay(ray, MASK_SOLID_BRUSHONLY, &filter, &sky);
    if (sky.startsolid || sky.allsolid || sky.fraction >= 1 ||
        !(sky.surface.flags & (SURF_SKY | SURF_SKY2D)))return false;
    float radius = MAX(0.25f, gabe_weather_hail_size.GetFloat() * 0.5f * random->RandomFloat(0.75f, 1.25f));
    Vector pos = base;
    pos.z = MIN(sky.endpos.z - radius - 3.0f, base.z + random->RandomFloat(180, 430));
    if (pos.z < base.z + 24)return false;
    Vector extent(radius, radius, radius); trace_t blocked;
    UTIL_TraceHull(pos, pos, -extent, extent, MASK_SOLID, NULL, COLLISION_GROUP_NONE, &blocked);
    if (blocked.startsolid || blocked.allsolid)return false;
    CBaseEntity* ent = CreateEntityByName("gabe_hailstone");
    if (!ent)return false;
    ent->SetAbsOrigin(pos);
    if (DispatchSpawn(ent) < 0)return false;
    CGabeHailstone* stone = static_cast<CGabeHailstone*>(ent);
    stone->SetRadius(radius);
    h.entity = stone;
    h.pos = pos; h.vel = Gabe_WeatherWind(now);
    h.vel.x += random->RandomFloat(-35, 35); h.vel.y += random->RandomFloat(-35, 35);
    h.vel.z = -gabe_weather_hail_speed.GetFloat() * random->RandomFloat(0.80f, 1.0f);
    h.radius = radius; h.expires = now + 3.5f; h.bounces = 0;
    h.serial = m_nextSerial++; if (m_nextSerial > 65530)m_nextSerial = 1;
    h.nativePhysics = gabe_weather_hail_vphysics.GetBool() && stone->StartSphere(radius, h.vel);
    h.active = true; return true;
}

static const char* const s_hailHits[] = { "gabe/weather/hail_hit1.wav","gabe/weather/hail_hit2.wav","gabe/weather/hail_hit3.wav" };
static float s_nextHailSound = 0;
static void HailImpactSound(const Vector& pos, float speed)
{
    if (speed < 100 || gpGlobals->curtime < s_nextHailSound)return;
    s_nextHailSound = gpGlobals->curtime + 0.075f;
    CPASFilter filter(pos);
    EmitSound_t ep;
    ep.m_nChannel = CHAN_AUTO; ep.m_pSoundName = s_hailHits[random->RandomInt(0, 2)];
    ep.m_flVolume = clamp(speed / 1000.0f, 0.1f, 0.55f); ep.m_SoundLevel = SNDLVL_65dB;
    ep.m_nPitch = random->RandomInt(90, 110); ep.m_pOrigin = &pos;
    CBaseEntity::EmitSound(filter, 0, ep);
}

void CGabeHailController::StepStone(Stone& h, float now, float dt)
{
    if (!h.entity.Get() || h.entity->IsMarkedForDeletion() || now >= h.expires) { Retire(h); return; }
    const Vector wind = Gabe_WeatherWind(now);
    if (h.nativePhysics)
    {
        IPhysicsObject* body = h.entity->VPhysicsGetObject();
        if (!body) { Retire(h); return; }
        Vector vel; AngularImpulse ang;
        body->GetVelocity(&vel, &ang); body->GetPosition(&h.pos, NULL);
        if ((vel - h.vel).Length() > 120.0f)HailImpactSound(h.pos, (vel - h.vel).Length());
        if (!body->IsAsleep())
        {
            vel.x += (wind.x - vel.x) * MIN(dt * 0.5f, 1.0f);
            vel.y += (wind.y - vel.y) * MIN(dt * 0.5f, 1.0f);
            vel.z = MAX(-gabe_weather_hail_speed.GetFloat(), vel.z);
            body->SetVelocity(&vel, &ang);
        }
        h.vel = vel; return;
    }
    h.vel.x += (wind.x - h.vel.x) * MIN(dt * 1.5f, 1.0f);
    h.vel.y += (wind.y - h.vel.y) * MIN(dt * 1.5f, 1.0f);
    h.vel.z = MAX(-gabe_weather_hail_speed.GetFloat(), h.vel.z - 800.0f * dt);
    Vector extent(h.radius, h.radius, h.radius);
    float remain = dt;
    for (int hitCount = 0; hitCount < 2 && remain>0.0001f; ++hitCount)
    {
        Vector end = h.pos + h.vel * remain;
        trace_t tr;
        UTIL_TraceHull(h.pos, end, -extent, extent, MASK_SOLID, h.entity.Get(), COLLISION_GROUP_NONE, &tr);
        if (tr.startsolid || tr.allsolid) { Retire(h); return; }
        if (tr.fraction >= 1.0f) { h.pos = end; break; }
        if (tr.surface.flags & (SURF_SKY | SURF_SKY2D)) { Retire(h); return; }
        h.pos = tr.endpos + tr.plane.normal * 0.08f;
        IPhysicsObject* body = NULL;
        CBaseEntity* target = tr.m_pEnt;
        if (target && !target->IsWorld() && !target->IsPlayer() && !target->IsNPC())
        {
            body = target->VPhysicsGetObject();
            if (tr.physicsbone > 0)
            {
                IPhysicsObject* list[VPHYSICS_MAX_OBJECT_LIST_COUNT];
                int n = target->VPhysicsGetObjectList(list, ARRAYSIZE(list));
                if (tr.physicsbone < n && tr.physicsbone < ARRAYSIZE(list))body = list[tr.physicsbone];
            }
        }
        Vector targetVel(0, 0, 0);
        if (body && body->IsMoveable())body->GetVelocityAtPoint(tr.endpos, &targetVel);
        Vector relative = h.vel - targetVel;
        float inward = DotProduct(relative, tr.plane.normal);
        if (inward >= 0) { Retire(h); return; }
        HailImpactSound(tr.endpos, -inward);
        float restitution = gabe_weather_hail_bounce.GetFloat();
        if (body && body->IsMoveable())
        {
            float impulse = GabeSnowMath::HailImpulse(-inward, h.radius, restitution, gabe_weather_hail_force.GetFloat());
            if (impulse > 0.001f)
            {
                body->Wake(); body->ApplyForceOffset(-tr.plane.normal * impulse, tr.endpos);
            }
        }
        Vector tangent = relative - tr.plane.normal * inward;
        h.vel = tangent * 0.72f - tr.plane.normal * (inward * restitution) + targetVel;
        // End a stone after repeated bounces or losing most of its energy.
        if (++h.bounces >= 5 || h.vel.LengthSqr() < 900.0f) { Retire(h); return; }
        remain *= 1.0f - tr.fraction;
    }
    if (h.entity.Get())h.entity->SetAbsOrigin(h.pos);
}

void CGabeHailController::Retire(Stone& h)
{
    if (h.entity.Get() && !h.entity->IsMarkedForDeletion())h.entity->Expire();
    h.entity = NULL;
    h.active = false;
}

void CGabeHailController::UpdateOnRemove()
{
    for (int i = 0; i < GABE_HAIL_MAX; ++i)Retire(m_stones[i]);
    BaseClass::UpdateOnRemove();
}

void CGabeHailController::Publish()
{
    for (int i = 0; i < GABE_HAIL_MAX; ++i)
    {
        Stone& h = m_stones[i];
        if (h.active)
        {
            m_HailPos.Set(i, h.pos);
            m_HailState.Set(i, Vector(h.radius, float(h.serial), 0));
        }
        else if (m_HailState[i].x != 0) m_HailState.Set(i, Vector(0, 0, 0));
    }
}

void CGabeHailController::ClearWeather(float now)
{
    for (int i = 0; i < GABE_HAIL_MAX; ++i)Retire(m_stones[i]);
    m_carry = 0;
    m_last = m_nextNet = now;
    Publish();
}

void CGabeHailController::UpdateHail(float now)
{
    if (now < m_last)
    {
        for (int i = 0; i < GABE_HAIL_MAX; ++i)Retire(m_stones[i]);
        m_nextNet = now; m_carry = 0; m_last = now; Publish(); return;
    }
    float dt = clamp(now - m_last, 0.0f, 0.075f); m_last = now;
    if (dt <= 0)return;
    if (!gabe_weather_hail_physics.GetBool())
    {
        for (int i = 0; i < GABE_HAIL_MAX; ++i)Retire(m_stones[i]);
        m_carry = 0;
    }
    else
    {
        for (int i = 0; i < GABE_HAIL_MAX; ++i)
            if (m_stones[i].active)StepStone(m_stones[i], now, dt);
        if (Gabe_WeatherMode() == GABE_WEATHER_HAIL)
        {
            m_carry = MIN(24.0f, m_carry + dt * gabe_weather_hail_rate.GetFloat() * gabe_weather_intensity.GetFloat());
            int attempts = MIN(24, (int)m_carry); m_carry -= attempts;
            for (int i = 0; i < GABE_HAIL_MAX && attempts>0; ++i)
            {
                if (m_stones[i].active)continue;
                --attempts; SpawnStone(m_stones[i], now);
            }
        }
        else m_carry = 0;
    }
    if (now >= m_nextNet) { Publish(); m_nextNet = now + 0.05f; }
}

// Replicate a strike as one atomic entity update, not unrelated ConVars.
// No damage, no permanent map lights, and no entity per lightning segment.
class CGabeWeatherLightning : public CBaseEntity
{
public:
    DECLARE_CLASS(CGabeWeatherLightning, CBaseEntity);
    DECLARE_SERVERCLASS();
    CGabeWeatherLightning() { m_vecStart = vec3_origin; m_vecEnd = vec3_origin; m_flTime = -100.0f; m_iSerial = 0; }
    virtual void Spawn() { SetMoveType(MOVETYPE_NONE); SetSolid(SOLID_NONE); }
    virtual int UpdateTransmitState() { return SetTransmitState(FL_EDICT_ALWAYS); }
    void Strike(const Vector& start, const Vector& end, float now)
    {
        m_vecStart = start; m_vecEnd = end; m_flTime = now;
        m_iSerial = (m_iSerial.Get() % 65535) + 1;
    }
private:
    CNetworkVector(m_vecStart);
    CNetworkVector(m_vecEnd);
    CNetworkVar(float, m_flTime);
    CNetworkVar(int, m_iSerial);
};
LINK_ENTITY_TO_CLASS(gabe_weather_lightning_controller, CGabeWeatherLightning);
IMPLEMENT_SERVERCLASS_ST(CGabeWeatherLightning, DT_GabeWeatherLightning)
SendPropVector(SENDINFO(m_vecStart), -1, SPROP_COORD),
SendPropVector(SENDINFO(m_vecEnd), -1, SPROP_COORD),
SendPropFloat(SENDINFO(m_flTime), 0, SPROP_NOSCALE),
SendPropInt(SENDINFO(m_iSerial), 16, SPROP_UNSIGNED),
END_SEND_TABLE()

class CGabeWeatherDirector
{
    struct State
    {
        int mode;
        bool storm;
        float intensity, temp, humidity, pressure, clouds, wind, gust, dir;
    };
public:
    CGabeWeatherDirector() :m_auto(false), m_last(0), m_elapsed(0), m_duration(1), m_nextStrike(0), m_nextReport(0), m_nextSeasonReport(0) {}
    void Init()
    {
        m_auto = false; m_last = gpGlobals->curtime; m_nextStrike = m_last + 3; m_nextReport = m_last; m_nextSeasonReport = m_last;
        m_hStrike = NULL;
        CBaseEntity* ent = CreateEntityByName("gabe_weather_lightning_controller");
        if (ent && DispatchSpawn(ent) >= 0)m_hStrike = static_cast<CGabeWeatherLightning*>(ent);
        enginesound->PrecacheSound("gabe/weather/thunder.wav", true);
    }
    void Shutdown()
    {
        m_auto = false; m_hStrike = NULL; gabe_weather_forecast_eta.SetValue(0); gabe_weather_season_eta.SetValue(0);
    }
    void Tick(float now)
    {
        float dt = clamp(now - m_last, 0.0f, 0.5f); m_last = now;
        const bool automatic = gabe_weather_auto.GetBool();
        const float scale = clamp(gabe_weather_timescale.GetFloat(), 0.1f, 100000.0f);
        const bool seasonChanged = m_season.Update(gabe_weather_season.GetInt(),
            gabe_weather_season_length.GetFloat(), gabe_weather_season_shoulder_length.GetFloat(), automatic ? double(dt) * scale : 0.0);
        if (seasonChanged || now >= m_nextSeasonReport)
        {
            if (gabe_weather_season_current.GetInt() != m_season.Current())
                gabe_weather_season_current.SetValue(m_season.Current());
            const int eta = automatic ? (int)ceil(m_season.Remaining() / scale) : 0;
            if (gabe_weather_season_eta.GetInt() != eta) gabe_weather_season_eta.SetValue(eta);
            m_nextSeasonReport = now + 1.0f;
        }
        if (automatic)
        {
            if (!m_auto || seasonChanged)
            {
                m_auto = true; m_from = Read();
                // Rebuild the forecast from actual current weather, not the stale target.
                // A season selection/rollover blends over a short weather phase.
                m_current = m_from; m_to = Choose(m_current); m_follow = Choose(m_to);
                m_elapsed = 0; m_duration = seasonChanged ? 30.0f : random->RandomFloat(65.0f, 130.0f);
                m_nextReport = now;
            }
            m_elapsed += dt * scale;
            if (m_elapsed >= m_duration)
            {
                m_current = m_to; m_from = m_current; m_to = m_follow; m_follow = Choose(m_to);
                m_elapsed = 0; m_duration = random->RandomFloat(75.0f, 180.0f);
            }
            // Hold most of a weather phase, then change smoothly near its end.
            if (now >= m_nextReport)
            {
                float transition = MIN(30.0f, m_duration * 0.5f);
                float t = clamp((m_elapsed - (m_duration - transition)) / transition, 0.0f, 1.0f);
                t = t * t * (3.0f - 2.0f * t);
                Publish(t);
                gabe_weather_forecast.SetValue(m_to.mode);
                gabe_weather_forecast_storm.SetValue(m_to.storm ? 1 : 0);
                const int kind = Gabe_WeatherKind(m_to.mode, m_to.storm, m_to.intensity, m_to.clouds, m_to.wind / GabeWind::UnitsPerMph);
                const int cloud = Gabe_ChooseCloud(m_to.mode, m_to.storm, m_to.clouds, m_to.intensity, m_to.humidity);
                if (gabe_weather_forecast_kind.GetInt() != kind) gabe_weather_forecast_kind.SetValue(kind);
                if (gabe_weather_forecast_cloud.GetInt() != cloud) gabe_weather_forecast_cloud.SetValue(cloud);
                gabe_weather_forecast_eta.SetValue(MAX(0.0f, (m_duration - m_elapsed) / scale));
                m_nextReport = now + 0.25f;
            }
        }
        else
        {
            if (m_auto)gabe_weather_forecast_eta.SetValue(0);
            m_auto = false;
        }
        if (gabe_weather_lightning.GetBool() && gabe_weather_thunderstorm.GetBool() && now >= m_nextStrike)
        {
            if (!TryStrike(now))m_nextStrike = now + 2.0f;
            else m_nextStrike = now + random->RandomFloat(6.0f, 18.0f);
        }
    }
    bool TryStrike(float now)
    {
        if (!Gabe_WeatherEnabled() || !m_hStrike.Get())return false;
        int alive[128], count = 0;
        for (int i = 1; i <= gpGlobals->maxClients && count < ARRAYSIZE(alive); ++i)
        {
            CBasePlayer* p = UTIL_PlayerByIndex(i);
            if (p && p->IsAlive())alive[count++] = i;
        }
        if (!count)return false;
        CBasePlayer* p = UTIL_PlayerByIndex(alive[random->RandomInt(0, count - 1)]);
        if (!p)return false;
        for (int i = 0; i < 12; ++i)
        {
            float angle = random->RandomFloat(0, 2 * M_PI);
            float distance = random->RandomFloat(350, 1800);
            Vector point = p->GetAbsOrigin() + Vector(cosf(angle) * distance, sinf(angle) * distance, 640);
            trace_t ground, sky; Ray_t ray; CTraceFilterWorldAndPropsOnly filter;
            ray.Init(point, point - Vector(0, 0, 4096));
            enginetrace->TraceRay(ray, MASK_SOLID, &filter, &ground);
            if (ground.startsolid || ground.allsolid || ground.fraction >= 1 ||
                ground.plane.normal.z < 0.2f || (ground.surface.flags & (SURF_SKY | SURF_SKY2D)))continue;
            Vector end = ground.endpos + Vector(0, 0, 3);
            ray.Init(end, end + Vector(0, 0, MAX_TRACE_LENGTH));
            enginetrace->TraceRay(ray, MASK_SOLID, &filter, &sky);
            if (sky.startsolid || sky.allsolid || sky.fraction >= 1 ||
                !(sky.surface.flags & (SURF_SKY | SURF_SKY2D)))continue;
            Vector start = sky.endpos - Vector(0, 0, 4);
            if (start.z - end.z < 64.0f)continue;
            m_hStrike->Strike(start, end, now);
            return true;
        }
        return false;
    }
private:
    State m_from, m_current, m_to, m_follow;
    bool m_auto;
    float m_last, m_elapsed, m_duration, m_nextStrike, m_nextReport, m_nextSeasonReport;
    GabeSeasonClock m_season;
    CHandle<CGabeWeatherLightning> m_hStrike;
    State Read()
    {
        State s;
        s.mode = Gabe_WeatherMode();
        if (s.mode < 0)s.mode = Gabe_IsSnowing() ? GABE_WEATHER_SNOW : GABE_WEATHER_CLEAR;
        s.storm = gabe_weather_thunderstorm.GetBool();
        s.intensity = s.mode == GABE_WEATHER_CLEAR ? 0.0f :
            (s.mode == GABE_WEATHER_SNOW ? gabe_snow_intensity.GetFloat() : gabe_weather_intensity.GetFloat());
        s.temp = gabe_snow_temperature.GetFloat(); s.humidity = gabe_weather_humidity.GetFloat();
        s.pressure = gabe_weather_pressure.GetFloat(); s.clouds = gabe_weather_clouds.GetFloat();
        s.wind = gabe_snow_windspeed.GetFloat(); s.gust = gabe_weather_gust.GetFloat(); s.dir = gabe_snow_winddir.GetFloat();
        return s;
    }
    State Choose(const State& previous)
    {
        State s = previous;
        const GabeSeasonProfile profile = Gabe_SeasonProfile(m_season.Current(), gabe_weather_season_temperature.GetFloat());
        s.temp = clamp(profile.temperature + random->RandomFloat(-profile.variation, profile.variation),
            -45.0f, 48.0f);
        float roll = random->RandomFloat(0, 1);
        // Correlated states: wet periods often continue, but eventually clear.
        float dry = previous.mode == GABE_WEATHER_CLEAR ? profile.dryAfterDry : profile.dryAfterWet;
        bool wet = roll >= dry;
        s.storm = wet && s.temp > 1 && random->RandomFloat(0, 1) < profile.stormChance;
        if (!wet)s.mode = GABE_WEATHER_CLEAR;
        else if (s.temp <= 0)s.mode = GABE_WEATHER_SNOW;
        else if (s.storm && random->RandomFloat(0, 1) < profile.hailChance)s.mode = GABE_WEATHER_HAIL;
        else s.mode = GABE_WEATHER_RAIN;
        s.intensity = wet ? random->RandomFloat(0.45f, s.storm ? 2.8f : 1.65f) : 0;
        s.humidity = wet ? random->RandomFloat(78, 100) : random->RandomFloat(33, 72);
        s.pressure = wet ? random->RandomFloat(981, 1010) : random->RandomFloat(1012, 1035);
        s.clouds = wet ? random->RandomFloat(78, 100) : random->RandomFloat(5, 55);
        // Choose sustained wind and gust ranges in mph. Extreme winds are rare.
        s.wind = random->RandomFloat(wet ? 5 : 1, s.storm ? 55 : (wet ? 28 : 15));
        s.gust = random->RandomFloat(0, s.storm ? 35 : (wet ? 15 : 6));
        if (s.storm)
        {
            const float severe = random->RandomFloat(0, 1);
            if (severe < 0.025f)
            {
                s.wind = random->RandomFloat(110, 145);
                s.gust = random->RandomFloat(25, 55);
            }
            else if (severe < 0.15f)
            {
                s.wind = random->RandomFloat(65, 105);
                s.gust = random->RandomFloat(15, 45);
            }
        }
        // Add distinct forecast regimes without changing precipitation mode IDs.
        // The original particle, surface and achievement logic remains authoritative.
        const float variety = random->RandomFloat(0, 1);
        if (!wet)
        {
            if (variety < 0.15f) { s.clouds = random->RandomFloat(2, 16); }
            else if (variety < 0.40f) { s.clouds = random->RandomFloat(20, 56); }
            else if (variety < 0.68f) { s.clouds = random->RandomFloat(76, 100); s.humidity = random->RandomFloat(65, 90); }
            else if (variety < 0.72f) { s.wind = random->RandomFloat(45, 80); s.gust = random->RandomFloat(15, 40); s.pressure = random->RandomFloat(985, 1005); }
        }
        else if (!s.storm && s.mode != GABE_WEATHER_HAIL)
        {
            if (variety < 0.22f)
            {
                s.intensity = random->RandomFloat(0.15f, 0.44f);
                s.clouds = random->RandomFloat(55, 82);
            }
            else if (variety < 0.43f)
            {
                s.clouds = random->RandomFloat(45, 74);
                s.intensity = random->RandomFloat(0.55f, 1.45f);
            }
            else if (variety < 0.70f)
            {
                s.intensity = random->RandomFloat(1.9f, 3.2f);
                s.clouds = random->RandomFloat(88, 100);
                if (s.mode == GABE_WEATHER_SNOW && variety < 0.52f)
                {
                    s.wind = random->RandomFloat(45, 75);
                    s.gust = random->RandomFloat(15, 35);
                }
            }
        }
        // State/ConVars remain in engine units. Apply seasonal multipliers
        // before the hard global limit; the combined sample is also capped.
        s.wind = clamp(s.wind * profile.windMultiplier * GabeWind::UnitsPerMph,
                       0.0f, GabeWind::MaxUnits);
        s.gust = clamp(s.gust * profile.windMultiplier * GabeWind::UnitsPerMph,
                       0.0f, GabeWind::MaxUnits);
        s.dir = AngleNormalizePositive(previous.dir + random->RandomFloat(-45, 45));
        return s;
    }
    static float Mix(float a, float b, float t) { return a + (b - a) * t; }
    static void Set(ConVar& var, float value)
    {
        // Avoid excessive replicated string changes.
        if (fabsf(var.GetFloat() - value) > 0.015f)var.SetValue(value);
    }
    void Publish(float t)
    {
        int mode = m_from.mode;
        float intensity = Mix(m_from.intensity, m_to.intensity, t);
        if (m_from.mode != m_to.mode)
        {
            // Fade old precipitation to zero, switch type, then fade in.
            mode = t < 0.5f ? m_from.mode : m_to.mode;
            intensity = t < 0.5f ? m_from.intensity * (1.0f - 2.0f * t) : m_to.intensity * (2.0f * t - 1.0f);
        }
        if (mode == GABE_WEATHER_CLEAR)intensity = 0;
        if (gabe_weather_mode.GetInt() != mode)gabe_weather_mode.SetValue(mode);
        Set(gabe_weather_intensity, intensity); Set(gabe_snow_intensity, intensity);
        Set(gabe_snow_temperature, Mix(m_from.temp, m_to.temp, t));
        Set(gabe_weather_humidity, Mix(m_from.humidity, m_to.humidity, t));
        Set(gabe_weather_pressure, Mix(m_from.pressure, m_to.pressure, t));
        Set(gabe_weather_clouds, Mix(m_from.clouds, m_to.clouds, t));
        Set(gabe_snow_windspeed, Mix(m_from.wind, m_to.wind, t));
        Set(gabe_weather_gust, Mix(m_from.gust, m_to.gust, t));
        Set(gabe_snow_winddir, AngleNormalizePositive(m_from.dir + AngleDiff(m_to.dir, m_from.dir) * t));
        bool storm = (t < 0.5f ? m_from.storm : m_to.storm) && intensity > 0.3f &&
            (mode == GABE_WEATHER_RAIN || mode == GABE_WEATHER_HAIL);
        if (gabe_weather_thunderstorm.GetBool() != storm)gabe_weather_thunderstorm.SetValue(storm ? 1 : 0);
    }
};
static CGabeWeatherDirector g_WeatherDirector;
CON_COMMAND_F(gabe_weather_strike, "Trigger a weather lightning strike (admin only).", FCVAR_GAMEDLL)
{
    if (UTIL_IsCommandIssuedByServerAdmin())g_WeatherDirector.TryStrike(gpGlobals->curtime);
}

// Real static box colliders, created only for verified outdoor water cells.
// Base entity networking carries SOLID_BBOX and local bounds to clients.
class CGabeIceTile : public CBaseEntity
{
public:
    DECLARE_CLASS(CGabeIceTile, CBaseEntity);
    DECLARE_SERVERCLASS();
    CGabeIceTile() { m_bFrozen = false; }
    virtual void Spawn()
    {
        SetMoveType(MOVETYPE_NONE); SetSolid(SOLID_NONE); AddEffects(EF_NODRAW);
    }
    virtual int UpdateTransmitState() { return SetTransmitState(FL_EDICT_ALWAYS); }
    bool MakeSolid(float half)
    {
        SetSolid(SOLID_BBOX); SetCollisionGroup(COLLISION_GROUP_NONE);
        UTIL_SetSize(this, Vector(-half, -half, -2), Vector(half, half, 0));
        IPhysicsObject* physics = VPhysicsInitStatic();
        if (!physics) { SetSolid(SOLID_NONE); return false; }
        int material = physprops->GetSurfaceIndex("ice");
        if (material >= 0)physics->SetMaterialIndex(material);
        SetFriction(0.08f); m_bFrozen = true;
        CollisionRulesChanged();
        return true;
    }
    void Thaw()
    {
        m_bFrozen = false; SetSolid(SOLID_NONE);
        VPhysicsDestroyObject(); CollisionRulesChanged(); UTIL_Remove(this);
    }
private:
    CNetworkVar(int, m_bFrozen);
};
LINK_ENTITY_TO_CLASS(gabe_weather_ice_tile, CGabeIceTile);
IMPLEMENT_SERVERCLASS_ST(CGabeIceTile, DT_GabeIceTile)
SendPropInt(SENDINFO(m_bFrozen), 1, SPROP_UNSIGNED),
END_SEND_TABLE()

class CGabeSurfaceController : public CBaseEntity
{
public:
    DECLARE_CLASS(CGabeSurfaceController, CBaseEntity);
    DECLARE_SERVERCLASS();
    CGabeSurfaceController() :m_last(0), m_nextScan(0), m_nextPublish(0), m_nextPlayer(0), m_propCursor(NULL)
    {
        for (int i = 0; i < GABE_SURFACE_MAX; ++i)
        {
            m_patches[i].active = false; m_patches[i].ice = NULL;
            m_Pos.Set(i, vec3_origin); m_Shape.Set(i, vec3_origin);
            m_State.Set(i, vec3_origin); m_Impact.Set(i, vec3_origin);
        }
    }
    virtual void Spawn() { SetSolid(SOLID_NONE); SetMoveType(MOVETYPE_NONE); m_last = gpGlobals->curtime; }
    virtual int UpdateTransmitState() { return SetTransmitState(FL_EDICT_ALWAYS); }
    virtual void UpdateOnRemove()
    {
        for (int i = 0; i < GABE_SURFACE_MAX; ++i)Remove(i);
        BaseClass::UpdateOnRemove();
    }
    void ClearWeather(float now)
    {
        for (int i = 0; i < GABE_SURFACE_MAX; ++i)
        {
            Remove(i);
            m_State.Set(i, vec3_origin);
            m_Pos.Set(i, vec3_origin);
            m_Shape.Set(i, vec3_origin);
            m_Impact.Set(i, vec3_origin);
        }
        m_last = m_nextScan = m_nextPublish = now;
        m_propCursor = NULL;
    }
    void Tick(float now)
    {
        float dt = now - m_last; if (dt < 0) { m_last = now; return; }
        if (dt < 0.10f)return;
        dt = MIN(dt, 0.25f); m_last = now;
        if (now >= m_nextScan && (gabe_weather_ice_amount.GetFloat() >= 0.35f ||
            (gabe_weather_surface_physics.GetBool() &&
                (gabe_weather_puddle_amount.GetFloat() > 0.03f || gabe_weather_slush_amount.GetFloat() > 0.03f))))
        {
            m_nextScan = now + 0.10f;
            ScanNearPlayer(now);
        }
        UpdatePatches(now);
        Interact(dt, now);
        if (now >= m_nextPublish) { Publish(); m_nextPublish = now + 0.2f; }
    }
private:
    struct Patch
    {
        bool active, water;
        int x, y, kind;
        Vector pos, impact;
        float rx, ry, depth, lastSplash, lastSeen;
        CHandle<CGabeIceTile> ice;
    };
    Patch m_patches[GABE_SURFACE_MAX];
    CNetworkArray(Vector, m_Pos, GABE_SURFACE_MAX);
    CNetworkArray(Vector, m_Shape, GABE_SURFACE_MAX); // rx, ry, depth
    CNetworkArray(Vector, m_State, GABE_SURFACE_MAX); // kind, last splash, absolute coverage
    CNetworkArray(Vector, m_Impact, GABE_SURFACE_MAX);
    float m_last, m_nextScan, m_nextPublish;
    int m_nextPlayer;
    EHANDLE m_propCursor;

    static bool TraceSurface(float x, float y, float z, Vector& point, bool& water, bool skyCheck)
    {
        Ray_t ray; trace_t tr; CTraceFilterWorldOnly filter;
        ray.Init(Vector(x, y, z), Vector(x, y, z - 2048));
        enginetrace->TraceRay(ray, MASK_SOLID_BRUSHONLY | CONTENTS_WATER, &filter, &tr);
        if (tr.startsolid || tr.allsolid || tr.fraction >= 1 || tr.plane.normal.z < 0.80f ||
            (tr.surface.flags & (SURF_SKY | SURF_SKY2D | SURF_NODRAW)))return false;
        point = tr.endpos;
        water = (enginetrace->GetPointContents(point - Vector(0, 0, 2)) & CONTENTS_WATER) != 0;
        if (enginetrace->GetPointContents(point + Vector(0, 0, 2)) & (CONTENTS_WATER | CONTENTS_SLIME | CONTENTS_SOLID))return false;
        if (!skyCheck)return true;
        ray.Init(point + Vector(0, 0, 3), point + Vector(0, 0, MAX_TRACE_LENGTH));
        CTraceFilterWorldAndPropsOnly skyFilter;
        enginetrace->TraceRay(ray, MASK_SOLID, &skyFilter, &tr);
        return !tr.startsolid && !tr.allsolid && tr.fraction < 1 && (tr.surface.flags & (SURF_SKY | SURF_SKY2D));
    }
    bool NearbyPlayer(const Vector& p, float radius) const
    {
        for (int i = 1; i <= gpGlobals->maxClients; ++i)
        {
            CBasePlayer* pl = UTIL_PlayerByIndex(i);
            if (pl && pl->IsAlive() && (pl->GetAbsOrigin() - p).LengthSqr() < radius * radius)return true;
        }
        return false;
    }
    void Remove(int i)
    {
        Patch& p = m_patches[i];
        if (p.ice.Get() && !p.ice->IsMarkedForDeletion())p.ice->Thaw();
        p.ice = NULL; p.active = false;
    }
    void ScanCell(int x, int y, float z, float now)
    {
        const float size = float(GABE_SURFACE_TILE);
        float cx = (float(x) + 0.5f) * size, cy = (float(y) + 0.5f) * size;
        // Avoid repeating dense traces for already registered nearby cells.
        for (int i = 0; i < GABE_SURFACE_MAX; ++i)
        {
            Patch& p = m_patches[i];
            if (p.active && p.x == x && p.y == y && fabsf(p.pos.z - (z - 128)) < 400)
            {
                p.lastSeen = now; return;
            }
        }
        Vector center; bool water;
        if (!TraceSurface(cx, cy, z, center, water, true))return;
        if (water && (!gabe_weather_ice_collision.GetBool() || gabe_weather_ice_amount.GetFloat() < 0.35f))return;
        if (!water && (!gabe_weather_surface_physics.GetBool() || !gabe_weather_puddles.GetBool()))return;
        if (!water && (gabe_weather_puddle_amount.GetFloat() < 0.04f && gabe_weather_slush_amount.GetFloat() < 0.04f))return;
        // Verify all corners, edges and center on the same level. No ice
        // bridges over land or across waterfalls; no puddle on steep slopes.
        float half = water ? (size * 0.5f - 0.25f) : 20.0f;
        float top = center.z;
        for (int iy = -1; iy <= 1; ++iy)for (int ix = -1; ix <= 1; ++ix)
        {
            if (ix == 0 && iy == 0)continue;
            Vector q; bool w;
            if (!TraceSurface(cx + ix * half, cy + iy * half, center.z + 48, q, w, false) ||
                w != water || fabsf(q.z - center.z) > (water ? 0.25f : 1.5f))return;
            top = MAX(top, q.z);
        }
        // A sparse, world-stable puddle distribution at low saturation.
        unsigned int hash = (unsigned int)x * 73856093u ^ (unsigned int)y * 19349663u;
        hash ^= hash >> 13; hash *= 1274126177u;
        float threshold = float(hash & 255u) / 255.0f;
        float coverage = MAX(gabe_weather_puddle_amount.GetFloat(), gabe_weather_slush_amount.GetFloat());
        if (!water && threshold > coverage * 0.9f + 0.12f)return;
        int slot = -1, oldest = -1; float time = 1e30f;
        for (int i = 0; i < GABE_SURFACE_MAX; ++i)
        {
            Patch& p = m_patches[i];
            if (!p.active) { slot = i; break; }
            if (p.lastSeen < time && !NearbyPlayer(p.pos, gabe_weather_surface_radius.GetFloat() + 128))
            {
                time = p.lastSeen; oldest = i;
            }
        }
        if (slot < 0)slot = oldest;
        if (slot < 0)return;
        Remove(slot);
        Patch& p = m_patches[slot]; p.active = true; p.water = water; p.x = x; p.y = y;
        p.pos.Init(cx, cy, top); p.rx = p.ry = water ? size * 0.5f : half;
        p.kind = GABE_SURFACE_NONE; p.depth = 0; p.lastSeen = now;
        p.lastSplash = -1000; p.impact = p.pos; p.ice = NULL;
    }
    void ScanNearPlayer(float now)
    {
        int count = gpGlobals->maxClients;
        if (count <= 0)return;
        CBasePlayer* pl = NULL;
        for (int j = 0; j < count; ++j)
        {
            m_nextPlayer = (m_nextPlayer % count) + 1;
            pl = UTIL_PlayerByIndex(m_nextPlayer);
            if (pl && pl->IsAlive())break;
            pl = NULL;
        }
        if (!pl)return;
        int range = clamp((int)(gabe_weather_surface_radius.GetFloat() / GABE_SURFACE_TILE), 3, 12);
        Vector pos = pl->EyePosition();
        int bx = (int)floorf(pos.x / GABE_SURFACE_TILE), by = (int)floorf(pos.y / GABE_SURFACE_TILE);
        // A nearby cell first for immediate player interaction, then a
        // bounded radial random sample so a lake fills over time.
        for (int i = 0; i < 8; ++i)
        {
            int dx = i == 0 ? 0 : random->RandomInt(-range, range);
            int dy = i == 0 ? 0 : random->RandomInt(-range, range);
            if (dx * dx + dy * dy > range * range)continue;
            ScanCell(bx + dx, by + dy, pos.z + 128, now);
        }
    }
    void TrySolid(Patch& p)
    {
        if (p.ice.Get() || !gabe_weather_ice_collision.GetBool())return;
        // Refuse insertion around a player, prop or world obstruction.
        trace_t tr; float half = GABE_SURFACE_TILE * 0.5f - 0.05f;
        Vector center = p.pos + Vector(0, 0, 1);
        UTIL_TraceHull(center, center, Vector(-half, -half, -1), Vector(half, half, 2), MASK_SOLID, NULL, COLLISION_GROUP_NONE, &tr);
        if (tr.startsolid || tr.allsolid)return;
        CBaseEntity* ent = CreateEntityByName("gabe_weather_ice_tile");
        if (!ent)return;
        ent->SetAbsOrigin(p.pos + Vector(0, 0, 2));
        if (DispatchSpawn(ent) < 0)return;
        CGabeIceTile* tile = static_cast<CGabeIceTile*>(ent);
        if (!tile->MakeSolid(half)) { UTIL_Remove(tile); return; }
        p.ice = tile;
    }
    void UpdatePatches(float now)
    {
        float water = gabe_weather_puddle_amount.GetFloat(), slush = gabe_weather_slush_amount.GetFloat();
        float freeze = gabe_weather_ice_amount.GetFloat(), puddleIce = gabe_weather_puddle_ice.GetFloat();
        int spawnBudget = 4;
        const int start = ((int)(now * 10)) % GABE_SURFACE_MAX;
        for (int offset = 0; offset < GABE_SURFACE_MAX; ++offset)
        {
            int i = (start + offset) % GABE_SURFACE_MAX;
            Patch& p = m_patches[i]; if (!p.active)continue;
            if (now - p.lastSeen > 15.0f && !NearbyPlayer(p.pos, gabe_weather_surface_radius.GetFloat() + 128))
            {
                Remove(i); continue;
            }
            if (p.water)
            {
                if ((freeze < 0.50f || !gabe_weather_ice_collision.GetBool()) && p.ice.Get() && !p.ice->IsMarkedForDeletion())
                {
                    p.ice->Thaw(); p.ice = NULL;
                }
                if (freeze >= 0.75f && gabe_weather_ice_collision.GetBool() && !p.ice.Get() && spawnBudget > 0)
                {
                    --spawnBudget; TrySolid(p);
                }
                // Only draw a walkable ice tile after collider succeeded.
                p.kind = p.ice.Get() ? GABE_SURFACE_WATER_ICE : GABE_SURFACE_NONE;
                p.depth = p.ice.Get() ? 2.0f : 0.0f;
            }
            else
            {
                if (!gabe_weather_puddles.GetBool() || !gabe_weather_surface_physics.GetBool() || (water < 0.015f && slush < 0.015f))
                {
                    p.kind = GABE_SURFACE_NONE; p.depth = 0; continue;
                }
                if (puddleIce >= 0.7f && water > 0.04f)p.kind = GABE_SURFACE_PUDDLE_ICE;
                else if (slush > 0.08f && slush >= water * 0.35f)p.kind = GABE_SURFACE_SLUSH;
                else p.kind = GABE_SURFACE_PUDDLE;
                float coverage = p.kind == GABE_SURFACE_SLUSH ? slush : water;
                p.rx = p.ry = 20.0f * sqrtf(clamp(coverage, 0.08f, 1.0f));
                p.depth = MAX(0.12f, coverage * gabe_weather_puddle_depth.GetFloat());
            }
        }
    }
    Patch* At(const Vector& foot)
    {
        for (int i = 0; i < GABE_SURFACE_MAX; ++i)
        {
            Patch& p = m_patches[i];
            if (!p.active || p.water || p.kind == GABE_SURFACE_NONE || p.kind == GABE_SURFACE_PUDDLE_ICE)continue;
            if (fabsf(foot.z - p.pos.z) > p.depth + 6.0f)continue;
            if (GabeSnowMath::InEllipse(foot.x - p.pos.x, foot.y - p.pos.y, p.rx, p.ry))return &p;
        }
        return NULL;
    }
    void Splash(Patch& p, const Vector& foot, float speed, float now)
    {
        if (speed < 28.0f || now - p.lastSplash < 0.35f)return;
        p.lastSplash = now; p.impact = Vector(foot.x, foot.y, p.pos.z + p.depth + 0.12f);
        CPASFilter filter(p.impact); EmitSound_t ep;
        ep.m_nChannel = CHAN_AUTO; ep.m_pSoundName = "gabe/weather/puddle_splash.wav";
        ep.m_flVolume = clamp(speed / 380.0f, 0.08f, 0.5f); ep.m_SoundLevel = SNDLVL_65dB;
        ep.m_nPitch = random->RandomInt(90, 110); ep.m_pOrigin = &p.impact;
        CBaseEntity::EmitSound(filter, 0, ep);
    }
    float Drag(Patch& p, float dt)
    {
        float r = p.kind == GABE_SURFACE_SLUSH ? gabe_weather_slush_drag.GetFloat() : gabe_weather_puddle_drag.GetFloat();
        return GabeSnowMath::LiquidDrag(r, p.depth / MAX(0.2f, gabe_weather_puddle_depth.GetFloat()), dt);
    }
    void Interact(float dt, float now)
    {
        if (!gabe_weather_surface_physics.GetBool())return;
        if (gabe_weather_puddle_amount.GetFloat() < 0.015f && gabe_weather_slush_amount.GetFloat() < 0.015f)return;
        for (int i = 1; i <= gpGlobals->maxClients; ++i)
        {
            CBasePlayer* pl = UTIL_PlayerByIndex(i);
            if (!pl || !pl->IsAlive() || !(pl->GetFlags() & FL_ONGROUND) || pl->GetMoveType() != MOVETYPE_WALK)continue;
            Vector foot = pl->GetAbsOrigin(); Patch* p = At(foot);
            if (!p)continue;
            Vector v = pl->GetAbsVelocity(); float speed = sqrtf(v.x * v.x + v.y * v.y);
            Splash(*p, foot, speed, now);
            float factor = Drag(*p, dt); v.x *= factor; v.y *= factor;
            if (speed > 0.1f)pl->SetAbsVelocity(v);
        }
        CBaseEntity* ent = m_propCursor.Get();
        if (!ent)ent = gEntList.FirstEnt();
        for (int n = 0; n < 48 && ent; ++n)
        {
            if (!ent->IsPlayer() && !ent->IsNPC() && ent->GetMoveType() == MOVETYPE_VPHYSICS)
            {
                IPhysicsObject* obj = FClassnameIs(ent, "gabe_hailstone") ? NULL : ent->VPhysicsGetObject();
                if (obj && obj->IsMoveable() && !obj->IsAsleep())
                {
                    Vector min, max; ent->CollisionProp()->WorldSpaceAABB(&min, &max);
                    Vector foot((min.x + max.x) * 0.5f, (min.y + max.y) * 0.5f, min.z);
                    Patch* p = At(foot);
                    if (p)
                    {
                        Vector v; AngularImpulse av; obj->GetVelocity(&v, &av);
                        float speed = sqrtf(v.x * v.x + v.y * v.y); Splash(*p, foot, speed, now);
                        float factor = Drag(*p, dt); v.x *= factor; v.y *= factor;
                        obj->SetVelocity(&v, &av);
                    }
                }
            }
            ent = gEntList.NextEnt(ent);
        }
        m_propCursor = ent;
    }
    void Publish()
    {
        for (int i = 0; i < GABE_SURFACE_MAX; ++i)
        {
            Patch& p = m_patches[i];
            if (!p.active || p.kind == GABE_SURFACE_NONE)
            {
                m_State.Set(i, vec3_origin); continue;
            }
            m_Pos.Set(i, p.pos); m_Shape.Set(i, Vector(p.rx, p.ry, p.depth));
            m_State.Set(i, Vector(float(p.kind), p.lastSplash, p.water ? gabe_weather_ice_amount.GetFloat() : (p.kind == GABE_SURFACE_SLUSH ? gabe_weather_slush_amount.GetFloat() : gabe_weather_puddle_amount.GetFloat())));
            m_Impact.Set(i, p.impact);
        }
    }
};
LINK_ENTITY_TO_CLASS(gabe_weather_surface_controller, CGabeSurfaceController);
IMPLEMENT_SERVERCLASS_ST(CGabeSurfaceController, DT_GabeSurfaceController)
SendPropArray3(SENDINFO_ARRAY3(m_Pos), SendPropVector(SENDINFO_ARRAY(m_Pos), -1, SPROP_COORD)),
SendPropArray3(SENDINFO_ARRAY3(m_Shape), SendPropVector(SENDINFO_ARRAY(m_Shape), -1, SPROP_NOSCALE)),
SendPropArray3(SENDINFO_ARRAY3(m_State), SendPropVector(SENDINFO_ARRAY(m_State), -1, SPROP_NOSCALE)),
SendPropArray3(SENDINFO_ARRAY3(m_Impact), SendPropVector(SENDINFO_ARRAY(m_Impact), -1, SPROP_COORD)),
END_SEND_TABLE()
static CHandle<CGabeSurfaceController> g_hSurface;


class CGabeSnowSystem : public CAutoGameSystemPerFrame
{
public:
    CGabeSnowSystem() :CAutoGameSystemPerFrame("GabeSnowSystem"),
        m_bActive(false), m_bWeatherSuspended(false), m_lastDepth(0), m_lastTrack(0), m_bodyOffset(0), m_hCursor(NULL) {}
    virtual void LevelInitPostEntity()
    {
        gabe_weather_wind_seed.SetValue(random->RandomInt(1, 1000000));
        g_WeatherDirector.Init();
        gabe_weather_slush_amount.SetValue(0.0f); gabe_weather_ice_amount.SetValue(0.0f); gabe_weather_puddle_ice.SetValue(0.0f);
        g_hSurface = NULL;
        CBaseEntity* surface = CreateEntityByName("gabe_weather_surface_controller");
        if (surface && DispatchSpawn(surface) >= 0)g_hSurface = static_cast<CGabeSurfaceController*>(surface);
        enginesound->PrecacheSound("gabe/weather/puddle_splash.wav", true);
        gabe_snow_depth.SetValue(0.0f);
        gabe_weather_puddle_amount.SetValue(0.0f);
        g_hHail = NULL;
        CBaseEntity* hail = CreateEntityByName("gabe_hail_controller");
        if (hail && DispatchSpawn(hail) >= 0)g_hHail = static_cast<CGabeHailController*>(hail);
        m_lastDepth = m_lastTrack = gpGlobals->curtime;
        m_hCursor = NULL; m_bodyOffset = 0;
        for (int i = 0; i < MAX_EDICTS; ++i) m_step[i].h = NULL;
        for (int i = 0; i < ARRAYSIZE(g_SnowSounds); ++i)
            enginesound->PrecacheSound(g_SnowSounds[i], true);
        s_nextHailSound = 0;
        for (int i = 0; i < ARRAYSIZE(s_hailHits); ++i)enginesound->PrecacheSound(s_hailHits[i], true);
        g_nextPage = 0;
        for (int i = 0; i < GABE_SNOW_PAGES; ++i)
        {
            g_hSnowPages[i] = NULL;
            CBaseEntity* ent = CreateEntityByName("gabe_snow_controller");
            if (!ent)continue;
            CGabeSnowController* page = static_cast<CGabeSnowController*>(ent);
            page->SetPage(i);
            if (DispatchSpawn(page) < 0)continue;
            g_hSnowPages[i] = page;
        }
        m_bWeatherSuspended = false;
        m_bActive = true;
    }
    virtual void LevelShutdownPreEntity()
    {
        m_bActive = false;
        g_WeatherDirector.Shutdown();
        g_hSurface = NULL; gabe_weather_slush_amount.SetValue(0.0f);
        gabe_weather_ice_amount.SetValue(0.0f); gabe_weather_puddle_ice.SetValue(0.0f);
        g_hHail = NULL; gabe_weather_puddle_amount.SetValue(0.0f);
        for (int i = 0; i < GABE_SNOW_PAGES; ++i)g_hSnowPages[i] = NULL;
        m_hCursor = NULL; m_bodyOffset = 0;
        gabe_snow_depth.SetValue(0.0f);
    }
    virtual void FrameUpdatePostEntityThink()
    {
        if (!m_bActive)
            return;

        float now = gpGlobals->curtime;

        if (!Gabe_WeatherEnabled())
        {
            // One-shot cleanup on disable; preserve saved weather settings.
            if (!m_bWeatherSuspended)
            {
                if (g_hHail.Get())g_hHail->ClearWeather(now);
                if (g_hSurface.Get())g_hSurface->ClearWeather(now);
                m_bWeatherSuspended = true;
            }
            m_lastDepth = m_lastTrack = now;
            return;
        }
        m_bWeatherSuspended = false;

        g_WeatherDirector.Tick(now);
        if (g_hHail.Get())g_hHail->UpdateHail(now);
        if (g_hSurface.Get())g_hSurface->Tick(now);
        if (now < m_lastDepth || now < m_lastTrack)
        {
            m_lastDepth = m_lastTrack = now; return;
        }
        bool havePage = false;
        for (int i = 0; i < GABE_SNOW_PAGES; ++i)if (g_hSnowPages[i].Get())havePage = true;
        if (now - m_lastDepth >= 0.25f)
        {
            float dt = MIN(now - m_lastDepth, 1.0f); m_lastDepth = now;
            float old = gabe_snow_depth.GetFloat(), depth = old;
            if (gabe_snow_temperature.GetFloat() > 0 ||
                (!Gabe_IsSnowing() && gabe_snow_melt_when_off.GetBool()))
                depth -= gabe_snow_meltrate.GetFloat() * dt;
            else if (Gabe_IsSnowing() && gabe_snow_intensity.GetFloat() > 0)
                depth += gabe_snow_rate.GetFloat() * dt * gabe_snow_intensity.GetFloat();
            depth = clamp(depth, 0.0f, gabe_snow_maxdepth.GetFloat());
            if (fabsf(depth - old) > 0.00001f) gabe_snow_depth.SetValue(depth);
            float water = GabeSnowMath::PuddleAmount(gabe_weather_puddle_amount.GetFloat(), dt,
                gabe_weather_puddles.GetBool(), Gabe_WeatherMode() == GABE_WEATHER_RAIN,
                gabe_weather_intensity.GetFloat(), gabe_weather_puddle_rate.GetFloat(),
                gabe_weather_puddle_evap.GetFloat(),
                gabe_snow_temperature.GetFloat() > 0 ? MAX(0.0f, old - depth) : 0.0f);
            if (gabe_weather_puddles.GetBool() && gabe_snow_temperature.GetFloat() < 0 && gabe_weather_puddle_ice.GetFloat() > 0.7f)
                water = MAX(water, gabe_weather_puddle_amount.GetFloat());
            if (fabsf(water - gabe_weather_puddle_amount.GetFloat()) > 0.00001f)
                gabe_weather_puddle_amount.SetValue(water);
            const float temperature = gabe_snow_temperature.GetFloat();
            const float rain = Gabe_WeatherMode() == GABE_WEATHER_RAIN ? gabe_weather_intensity.GetFloat() : 0.0f;
            const float slush = gabe_weather_puddles.GetBool() ? GabeSnowMath::SlushAmount(
                gabe_weather_slush_amount.GetFloat(), temperature, dt, depth,
                temperature >= 0 ? MAX(0.0f, old - depth) : 0.0f, rain, gabe_weather_thaw_rate.GetFloat()) : 0.0f;
            const float ice = GabeSnowMath::IceFraction(gabe_weather_ice_amount.GetFloat(),
                temperature, dt, gabe_weather_freeze_rate.GetFloat(), gabe_weather_thaw_rate.GetFloat());
            const float puddleIce = water > 0.02f ? GabeSnowMath::IceFraction(
                gabe_weather_puddle_ice.GetFloat(), temperature, dt,
                gabe_weather_freeze_rate.GetFloat() * 2.0f, gabe_weather_thaw_rate.GetFloat() * 2.0f) : 0.0f;
            if (fabsf(slush - gabe_weather_slush_amount.GetFloat()) > 0.00001f)gabe_weather_slush_amount.SetValue(slush);
            if (fabsf(ice - gabe_weather_ice_amount.GetFloat()) > 0.00001f)gabe_weather_ice_amount.SetValue(ice);
            if (fabsf(puddleIce - gabe_weather_puddle_ice.GetFloat()) > 0.00001f)gabe_weather_puddle_ice.SetValue(puddleIce);
            if (old <= 0.04f || depth <= 0.04f)ClearAllSnowStamps();
            else for (int i = 0; i < GABE_SNOW_PAGES; ++i)
                if (g_hSnowPages[i].Get())g_hSnowPages[i]->AdvanceRefill(dt * gabe_snow_intensity.GetFloat());
        }
        if (!havePage || now - m_lastTrack < 0.10f) return;
        m_lastTrack = now;
        float depth = gabe_snow_depth.GetFloat();
        if (depth < 0.20f && !gabe_weather_wind_physics.GetBool()) return;
        for (int i = 1; i <= gpGlobals->maxClients; ++i)
        {
            CBasePlayer* player = UTIL_PlayerByIndex(i);
            if (depth >= 0.20f && player && player->IsAlive()) Walk(player, depth);
        }
        // Bounded cursor-based pass; NPCs and physics entities share it.
        int bodyBudget = gabe_snow_physics_budget.GetInt();
        CBaseEntity* ent = m_hCursor.Get();
        if (!ent) { ent = gEntList.FirstEnt(); m_bodyOffset = 0; }
        int examined = 0;
        while (ent && examined++ < 160)
        {
            if (depth >= 0.20f && ent->IsNPC() && ent->IsAlive()) Walk(ent, depth);
            if (((depth >= 0.20f && gabe_snow_physics.GetBool()) || gabe_weather_wind_physics.GetBool()) && !ent->IsPlayer() && !ent->IsNPC() &&
                ent->GetMoveType() == MOVETYPE_VPHYSICS && !FClassnameIs(ent, "gabe_hailstone"))
            {
                IPhysicsObject* objects[VPHYSICS_MAX_OBJECT_LIST_COUNT];
                int n = clamp(ent->VPhysicsGetObjectList(objects, ARRAYSIZE(objects)), 0, (int)ARRAYSIZE(objects));
                int body = m_bodyOffset;
                while (body < n && bodyBudget>0)
                {
                    if (depth >= 0.20f && gabe_snow_physics.GetBool()) SamplePhysicsBody(ent, body, objects[body], depth);
                    IPhysicsObject* obj = objects[body];
                    if (gabe_weather_wind_physics.GetBool() && obj && obj->IsMoveable())
                    {
                        Vector pos; QAngle ang; obj->GetPosition(&pos, &ang);
                        trace_t sky; Ray_t ray; CTraceFilterWorldOnly filter;
                        ray.Init(pos, pos + Vector(0, 0, MAX_TRACE_LENGTH));
                        enginetrace->TraceRay(ray, MASK_SOLID_BRUSHONLY, &filter, &sky);
                        if (!sky.startsolid && sky.fraction < 1 && (sky.surface.flags & (SURF_SKY | SURF_SKY2D)))
                        {
                            Vector wind = Gabe_WeatherWind(now), vel, angular;
                            obj->GetVelocity(&vel, &angular); vel.z = 0;
                            const Vector relative = wind - vel;
                            const float speed = relative.Length();
                            if (wind.LengthSqr() > 1.0f && speed > 1.0f)
                            {
                                // Projected collision area and quadratic relative-air drag.
                                const Vector dir = relative / speed;
                                Vector mins, maxs;
                                const CPhysCollide* collide = obj->GetCollide();
                                if (collide && physcollision)
                                    physcollision->CollideGetAABB(&mins, &maxs, collide, pos, ang);
                                else
                                {
                                    const float r = MAX(1.0f, obj->GetSphereRadius());
                                    mins = pos - Vector(r, r, r);
                                    maxs = pos + Vector(r, r, r);
                                }
                                const Vector extent = maxs - mins;
                                const float area = clamp(extent.z *
                                    (fabsf(dir.x) * extent.y + fabsf(dir.y) * extent.x) *
                                    0.00064516f, 0.001f, 30.0f); // square meters
                                const float metersPerSec = speed * 0.0254f;
                                const float forceUnits = 0.5f * 1.225f * area *
                                    metersPerSec * metersPerSec / 0.0254f;
                                // Bound acceleration for VPhysics stability.
                                const float safeForce = MIN(forceUnits, obj->GetMass() * 2500.0f);
                                if (safeForce > obj->GetMass() * 3.0f)
                                {
                                    obj->Wake();
                                    obj->ApplyForceCenter(dir * safeForce);
                                }
                            }
                        }
                    }
                    ++body; --bodyBudget;
                }
                if (body < n)
                {
                    m_hCursor = ent; m_bodyOffset = body; return;
                }
            }
            m_bodyOffset = 0;
            ent = gEntList.NextEnt(ent);
            if (bodyBudget <= 0) break;
        }
        m_hCursor = ent;
    }
private:
    struct StepState
    {
        EHANDLE h; Vector last; bool right; bool grounded;
    };
    StepState m_step[MAX_EDICTS];
    bool m_bActive;
    bool m_bWeatherSuspended;
    float m_lastDepth, m_lastTrack;
    int m_bodyOffset;
    EHANDLE m_hCursor;

    void Walk(CBaseEntity* ent, float depth)
    {
        if (!gabe_snow_tracks.GetBool() && !gabe_snow_footsteps.GetBool())return;
        int index = ent->entindex();
        if (index <= 0 || index >= MAX_EDICTS)return;
        StepState& state = m_step[index];
        Vector org = ent->GetAbsOrigin();
        if (state.h.Get() != ent)
        {
            state.h = ent; state.last = org; state.right = false; state.grounded = false;
        }
        if (!(ent->GetFlags() & FL_ONGROUND))
        {
            state.grounded = false; state.last = org; return;
        }
        Vector movement = org - state.last; movement.z = 0;
        float distance = movement.Length();
        if (!state.grounded)
        {
            state.grounded = true; state.last = org; return;
        }
        if (distance < 20.0f) return;
        if (distance > 140.0f) { state.last = org; return; } // don't stamp across teleports
        Vector dir = movement / distance;
        Vector side(-dir.y, dir.x, 0);
        float yaw = atan2f(dir.y, dir.x);
        state.right = !state.right; state.last = org;
        Vector foot = org + side * (state.right ? 5.5f : -5.5f) + dir * 2.0f;
        trace_t ground;
        if (!SnowGround(foot + Vector(0, 0, 8), 24.0f, ground))return;
        if (fabsf(ground.endpos.z - org.z) > 8.0f) return;
        if (gabe_snow_tracks.GetBool())
        {
            // Two overlapping lobes: heel and toe form a boot-shaped dent.
            SnowStamp(ent, 0, ground.endpos - dir * 2.0f,
                Vector(3.1f, 2.7f, yaw), depth * 0.78f, 1, false);
            SnowStamp(ent, 0, ground.endpos + dir * 2.9f,
                Vector(4.2f, 3.1f, yaw), depth * 0.96f, 1, false);
        }
        SnowCrunch(ent, ground.endpos);
    }
};
static CGabeSnowSystem g_SnowSystem;

// Only the host, dedicated console or RCON may modify server weather.
// Numeric command arguments use a whitelist, never arbitrary commands.
CON_COMMAND_F(gabe_snow_set, "Set a server snow parameter (admin only).", FCVAR_GAMEDLL)
{
    if (!UTIL_IsCommandIssuedByServerAdmin())
    {
        Warning("Snow settings require the server host or RCON.\n"); return;
    }
    if (args.ArgC() != 3) return;
    ConVar* vars[] = { &gabe_weather_enabled, &gabe_snow,&gabe_snow_rate,&gabe_snow_maxdepth,&gabe_snow_temperature,
      &gabe_snow_meltrate,&gabe_snow_depth,&gabe_snow_intensity,&gabe_snow_fallspeed,
      &gabe_snow_windspeed,&gabe_snow_winddir,&gabe_snow_tracks,&gabe_snow_physics,
      &gabe_snow_footsteps,&gabe_snow_refill,&gabe_snow_melt_when_off,
      &gabe_weather_mode,&gabe_weather_intensity,&gabe_weather_rain_speed,&gabe_weather_hail_speed,
      &gabe_weather_hail_size,&gabe_weather_gust,&gabe_weather_gust_period,&gabe_weather_wind_physics,
      &gabe_weather_hail_physics,&gabe_weather_hail_rate,&gabe_weather_hail_bounce,&gabe_weather_hail_force,
      &gabe_weather_puddles,&gabe_weather_puddle_amount,&gabe_weather_puddle_rate,&gabe_weather_puddle_evap,&gabe_weather_puddle_depth,
      &gabe_weather_auto,&gabe_weather_timescale,&gabe_weather_lightning,&gabe_weather_thunderstorm,
      &gabe_weather_propcover,&gabe_weather_season_temperature,&gabe_weather_season,&gabe_weather_season_length,&gabe_weather_season_shoulder_length,&gabe_weather_cloud_type,
      &gabe_weather_cloud_render,&gabe_weather_cloud_height,&gabe_weather_clouds,&gabe_weather_hail_vphysics,&gabe_weather_surface_physics,
      &gabe_weather_freeze_rate,&gabe_weather_thaw_rate,&gabe_weather_slush_drag,&gabe_weather_puddle_drag,
      &gabe_weather_ice_collision,&gabe_weather_surface_radius };
    char* end = NULL;
    double value = strtod(args[2], &end);
    if (end == args[2] || *end || value != value || value < -100000 || value>100000)return;
    for (int i = 0; i < ARRAYSIZE(vars); ++i)
        if (!Q_stricmp(args[1], vars[i]->GetName()))
        {
            const bool wasSnowing = Gabe_IsSnowing();

            if (vars[i] == &gabe_weather_mode ||
                vars[i] == &gabe_weather_thunderstorm ||
                vars[i] == &gabe_snow_windspeed ||
                vars[i] == &gabe_snow_winddir ||
                vars[i] == &gabe_weather_gust)
            {
                gabe_weather_auto.SetValue(0);
            }

            vars[i]->SetValue((float)value);

            // Achievement: Let It Snow
            if (!wasSnowing && Gabe_IsSnowing())
            {
                GabeAchievementProgress(
                    UTIL_GetCommandClient(),
                    GABE_ENABLE_SNOW
                );
            }

            return;
        }
}
CON_COMMAND_F(gabe_snow_clear, "Clear snow and all tracks (admin only).", FCVAR_GAMEDLL)
{
    if (!UTIL_IsCommandIssuedByServerAdmin())return;
    gabe_snow_depth.SetValue(0.0f);
    ClearAllSnowStamps();
}
CON_COMMAND_F(gabe_weather_puddle_clear, "Clear standing water (admin only).", FCVAR_GAMEDLL)
{
    if (UTIL_IsCommandIssuedByServerAdmin())
    {
        gabe_weather_puddle_amount.SetValue(0.0f); gabe_weather_slush_amount.SetValue(0.0f); gabe_weather_puddle_ice.SetValue(0.0f);
    }
}
CON_COMMAND_F(gabe_weather_ice_clear, "Thaw frozen water (admin only).", FCVAR_GAMEDLL)
{
    if (UTIL_IsCommandIssuedByServerAdmin())gabe_weather_ice_amount.SetValue(0.0f);
}
#endif // !CLIENT_DLL


// --------------------------------------------------------------------------
// Weather Controller weapon (shared client/server registration).
// This unit is already compiled into both game DLLs. Do not add a second stub.
// --------------------------------------------------------------------------

#ifdef CLIENT_DLL
#define CWeaponWeather C_WeaponWeather
#endif

#ifndef CLIENT_DLL
static ConVar gabe_weather_weapon_public(
    "gabe_weather_weapon_public", "0", FCVAR_GAMEDLL,
    "Allow all players to use the global weather weapon (otherwise listen-server host only).",
    true, 0, true, 1);

struct GabeWeatherWeaponPreset
{
    const char* name;
    int mode;
    float temperature, intensity, clouds, humidity, pressure, wind, gust;
    bool storm;
};

static const GabeWeatherWeaponPreset g_WeatherWeaponPresets[] =
{
    { "Clear",        GABE_WEATHER_CLEAR,  18.0f, 0.0f,  12.0f, 45.0f, 1025.0f,   5.0f,   0.0f, false },
    { "Rain",         GABE_WEATHER_RAIN,   12.0f, 1.0f,  82.0f, 90.0f, 1005.0f,  20.0f,   8.0f, false },
    { "Snow",         GABE_WEATHER_SNOW,   -5.0f, 1.2f,  85.0f, 90.0f, 1005.0f,  12.0f,   6.0f, false },
    { "Hail",         GABE_WEATHER_HAIL,    4.0f, 1.5f,  90.0f, 92.0f,  995.0f,  30.0f,  12.0f, false },
    { "Thunderstorm", GABE_WEATHER_RAIN,   16.0f, 2.5f, 100.0f, 98.0f,  985.0f,  60.0f,  45.0f, true },
    { "Blizzard",     GABE_WEATHER_SNOW,  -18.0f, 3.0f, 100.0f, 95.0f,  985.0f,  65.0f,  35.0f, false },
    { "Hailstorm",    GABE_WEATHER_HAIL,    3.0f, 3.0f, 100.0f, 98.0f,  980.0f,  75.0f,  60.0f, true },
    { "Windstorm",    GABE_WEATHER_CLEAR,  10.0f, 0.0f,  65.0f, 60.0f,  990.0f,  85.0f,  45.0f, false },
    { "Partly cloudy",GABE_WEATHER_CLEAR,  19.0f, 0.0f,  40.0f, 50.0f, 1020.0f,  10.0f,   5.0f, false },
    { "Overcast",     GABE_WEATHER_CLEAR,  12.0f, 0.0f,  94.0f, 80.0f, 1008.0f,  12.0f,   5.0f, false },
    { "Drizzle",      GABE_WEATHER_RAIN,   10.0f, 0.3f,  75.0f, 90.0f, 1006.0f,   8.0f,   4.0f, false },
    { "Rain showers", GABE_WEATHER_RAIN,   17.0f, 1.0f,  64.0f, 80.0f, 1005.0f,  18.0f,  12.0f, false },
    { "Downpour",     GABE_WEATHER_RAIN,   20.0f, 3.0f,  98.0f, 99.0f,  990.0f,  32.0f,  20.0f, false },
    { "Flurries",     GABE_WEATHER_SNOW,   -4.0f, 0.3f,  65.0f, 78.0f, 1010.0f,   8.0f,   5.0f, false },
    { "Heavy snow",   GABE_WEATHER_SNOW,   -8.0f, 2.7f,  98.0f, 95.0f,  990.0f,  35.0f,  15.0f, false }
};

static bool GabeWeatherWeaponAllowed(CBasePlayer* player)
{
    return player && (gabe_weather_weapon_public.GetBool() ||
        player == UTIL_GetListenServerHost());
}

static void GabeWeatherWeaponManual()
{
    gabe_weather_auto.SetValue(0);
    gabe_weather_forecast_eta.SetValue(0.0f);
}

static void GabeWeatherWeaponApply(const GabeWeatherWeaponPreset& p)
{
    GabeWeatherWeaponManual();
    gabe_weather_mode.SetValue(p.mode);
    gabe_snow.SetValue(p.mode == GABE_WEATHER_SNOW ? 1 : 0);
    gabe_snow_temperature.SetValue(p.temperature);
    gabe_snow_intensity.SetValue(p.intensity);
    gabe_weather_intensity.SetValue(p.intensity);
    gabe_weather_clouds.SetValue(p.clouds);
    gabe_weather_humidity.SetValue(p.humidity);
    gabe_weather_pressure.SetValue(p.pressure);
    gabe_snow_windspeed.SetValue(p.wind * GabeWind::UnitsPerMph);
    gabe_weather_gust.SetValue(p.gust * GabeWind::UnitsPerMph);
    gabe_weather_thunderstorm.SetValue(p.storm ? 1 : 0);
    if (p.storm) gabe_weather_lightning.SetValue(1);

    // Wind is cosmetic unless the existing wind-physics option is enabled.
    // Existing snow, puddles and ice are deliberately left to the simulation.
    gabe_weather_forecast.SetValue(p.mode);
    gabe_weather_forecast_storm.SetValue(p.storm ? 1 : 0);
}
#endif

class CWeaponWeather : public CBaseHLCombatWeapon
{
public:
    DECLARE_CLASS(CWeaponWeather, CBaseHLCombatWeapon);
    DECLARE_NETWORKCLASS();
    DECLARE_PREDICTABLE();

    CWeaponWeather()
    {
#ifndef CLIENT_DLL
        m_iWeatherPreset = -1;
#endif
    }

    virtual bool Deploy()
    {
        if (!BaseClass::Deploy()) return false;
#ifndef CLIENT_DLL
        CBasePlayer* p = ToBasePlayer(GetOwner());
        if (p)
        {
            if (GabeWeatherWeaponAllowed(p))
                ClientPrint(p, HUD_PRINTTALK,
                    "Weather: LMB preset | RMB intensity | Reload automatic | USE+LMB lightning\n");
            else
                ClientPrint(p, HUD_PRINTTALK,
                    "Weather controller is host-only. Server can enable gabe_weather_weapon_public 1.\n");
        }
#endif
        return true;
    }

    virtual void ItemPostFrame()
    {
        // State changes occur on the server only. No bullets, ammo, or recoil.
#ifndef CLIENT_DLL
        CBasePlayer* p = ToBasePlayer(GetOwner());
        if (p && p->IsAlive())
        {
            const int pressed = p->m_afButtonPressed;
            if ((pressed & (IN_ATTACK | IN_ATTACK2 | IN_RELOAD)) &&
                gpGlobals->curtime >= m_flNextPrimaryAttack)
            {
                m_flNextPrimaryAttack = gpGlobals->curtime + 0.30f;
                m_flNextSecondaryAttack = m_flNextPrimaryAttack;
                if (!GabeWeatherWeaponAllowed(p))
                {
                    ClientPrint(p, HUD_PRINTCENTER, "Weather controller: host only");
                    return;
                }

                if (pressed & IN_RELOAD)
                {
                    gabe_weather_auto.SetValue(1);
                    m_iWeatherPreset = -1;
                    ClientPrint(p, HUD_PRINTCENTER, "Weather: automatic forecast enabled");
                }
                else if ((pressed & IN_ATTACK) && (p->m_nButtons & IN_USE))
                {
                    if (g_WeatherDirector.TryStrike(gpGlobals->curtime))
                        ClientPrint(p, HUD_PRINTCENTER, "Weather: lightning strike");
                    else
                        ClientPrint(p, HUD_PRINTCENTER, "Weather: no valid outdoor strike point");
                }
                else if (pressed & IN_ATTACK)
                {
                    m_iWeatherPreset = (m_iWeatherPreset + 1) % ARRAYSIZE(g_WeatherWeaponPresets);
                    const GabeWeatherWeaponPreset& preset = g_WeatherWeaponPresets[m_iWeatherPreset];
                    GabeWeatherWeaponApply(preset);
                    char message[96];
                    Q_snprintf(message, sizeof(message), "Weather: %s", preset.name);
                    ClientPrint(p, HUD_PRINTCENTER, message);
                }
                else if (pressed & IN_ATTACK2)
                {
                    const int mode = Gabe_WeatherMode();
                    if (mode != GABE_WEATHER_RAIN && mode != GABE_WEATHER_SNOW &&
                        mode != GABE_WEATHER_HAIL && !Gabe_IsSnowing())
                    {
                        ClientPrint(p, HUD_PRINTCENTER, "Select precipitation before changing intensity");
                    }
                    else
                    {
                        GabeWeatherWeaponManual();
                        const bool snow = Gabe_IsSnowing();
                        const float current = snow ? gabe_snow_intensity.GetFloat() :
                            gabe_weather_intensity.GetFloat();
                        static const float levels[] = { 0.5f, 1.0f, 2.0f, 3.0f, 5.0f, 8.0f };
                        float next = levels[0];
                        for (int i = 0; i < ARRAYSIZE(levels); ++i)
                        {
                            if (levels[i] > current + 0.01f)
                            {
                                next = levels[i];
                                break;
                            }
                        }
                        gabe_weather_intensity.SetValue(next);
                        gabe_snow_intensity.SetValue(next);
                        char message[96];
                        Q_snprintf(message, sizeof(message), "Weather intensity: %.1fx", next);
                        ClientPrint(p, HUD_PRINTCENTER, message);
                    }
                }
            }
        }
#endif
        WeaponIdle();
    }

private:
#ifndef CLIENT_DLL
    int m_iWeatherPreset;
#endif
};

IMPLEMENT_NETWORKCLASS_ALIASED(WeaponWeather, DT_WeaponWeather)
BEGIN_NETWORK_TABLE(CWeaponWeather, DT_WeaponWeather)
END_NETWORK_TABLE()

BEGIN_PREDICTION_DATA(CWeaponWeather)
END_PREDICTION_DATA()

LINK_ENTITY_TO_CLASS(weapon_weather, CWeaponWeather);
PRECACHE_WEAPON_REGISTER(weapon_weather);
