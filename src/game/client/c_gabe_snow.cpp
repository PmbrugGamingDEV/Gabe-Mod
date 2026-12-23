#include "cbase.h"
#include "gabe_snow_shared.h"
#include "gabe_snow_math.h"
#include "c_baseplayer.h"
#include "cliententitylist.h"
#include "dlight.h"
#include "iefx.h"
#include "engine/IEngineSound.h"
#include "tier1/utlvector.h"
#include "view.h"
#include "viewrender.h"
#include "iviewrender.h"
#include "engine/IEngineTrace.h"
#include "materialsystem/imaterial.h"
#include "materialsystem/imaterialsystem.h"
#include "materialsystem/imesh.h"
#include "clienteffectprecachesystem.h"
#include "ienginevgui.h"
#include <vgui/ISurface.h>
#include <vgui_controls/Frame.h>
#include <vgui_controls/Label.h>
#include <vgui_controls/Slider.h>
#include <vgui_controls/CheckButton.h>
#include <vgui_controls/Button.h>
#include "gabe_snow_drift_math.h"
#include "tier0/memdbgon.h"

CLIENTEFFECT_REGISTER_BEGIN(PrecacheGabeSnowCover)
CLIENTEFFECT_MATERIAL("gabe/weather/snow_cover")
CLIENTEFFECT_MATERIAL("gabe/weather/puddle_surface")
CLIENTEFFECT_MATERIAL("gabe/weather/lightning")
CLIENTEFFECT_MATERIAL("gabe/weather/cloud_layer")
CLIENTEFFECT_MATERIAL("gabe/weather/cloud_top")
CLIENTEFFECT_MATERIAL("gabe/weather/cloud_bottom")
CLIENTEFFECT_MATERIAL("gabe/weather/puddle_water_v14")
CLIENTEFFECT_MATERIAL("gabe/weather/slush_surface")
CLIENTEFFECT_MATERIAL("gabe/weather/ice_surface")
CLIENTEFFECT_REGISTER_END()

static ConVar gabe_snow_cover("gabe_snow_cover", "1", FCVAR_ARCHIVE,
    "Draw accumulated snow on outdoor world surfaces.", true, 0, true, 1);
static ConVar gabe_snow_cover_radius("gabe_snow_cover_radius", "960", FCVAR_ARCHIVE,
    "Radius of visible snow cover in world units.", true, 128, true, 1536);
static ConVar gabe_snow_scan_budget("gabe_snow_scan_budget", "24", FCVAR_ARCHIVE,
    "Maximum new snow cells sampled per rendered frame.", true, 1, true, 64);

static ConVar gabe_snow_detail("gabe_snow_detail", "2", FCVAR_ARCHIVE,
    "Deformation mesh detail: 0 low, 1 medium, 2 high, 3 ultra.", true, 0, true, 3);

class C_GabeSnowController : public C_BaseEntity
{
public:
    DECLARE_CLASS(C_GabeSnowController, C_BaseEntity);
    DECLARE_CLIENTCLASS();
    C_GabeSnowController() : m_flRefill(0), m_iPage(0)
    {
        for (int i = 0; i < GABE_SNOW_PAGE_STAMPS; ++i)
        {
            m_StampPos[i].Init(); m_StampShape[i].Init(); m_StampMeta[i].Init();
        }
    }
    virtual ~C_GabeSnowController();
    virtual void OnDataChanged(DataUpdateType_t update);
    virtual bool ShouldDraw() { return false; }
    Vector m_StampPos[GABE_SNOW_PAGE_STAMPS];
    Vector m_StampShape[GABE_SNOW_PAGE_STAMPS];
    Vector m_StampMeta[GABE_SNOW_PAGE_STAMPS];
    float m_flRefill;
    int m_iPage;
};
static CHandle<C_GabeSnowController> s_hSnowPages[GABE_SNOW_PAGES];
C_GabeSnowController::~C_GabeSnowController()
{
    for (int i = 0; i < GABE_SNOW_PAGES; ++i)
        if (s_hSnowPages[i].Get() == this)s_hSnowPages[i] = NULL;
}
void C_GabeSnowController::OnDataChanged(DataUpdateType_t update)
{
    BaseClass::OnDataChanged(update);
    if (m_iPage >= 0 && m_iPage < GABE_SNOW_PAGES)s_hSnowPages[m_iPage] = this;
}
IMPLEMENT_CLIENTCLASS_DT(C_GabeSnowController, DT_GabeSnowController, CGabeSnowController)
RecvPropArray3(RECVINFO_ARRAY(m_StampPos), RecvPropVector(RECVINFO(m_StampPos[0]))),
RecvPropArray3(RECVINFO_ARRAY(m_StampShape), RecvPropVector(RECVINFO(m_StampShape[0]))),
RecvPropArray3(RECVINFO_ARRAY(m_StampMeta), RecvPropVector(RECVINFO(m_StampMeta[0]))),
RecvPropFloat(RECVINFO(m_flRefill)),
RecvPropInt(RECVINFO(m_iPage)),
END_RECV_TABLE()

// A single replicated entity, with interpolated stone positions for smooth rendering.
class C_GabeHailController : public C_BaseEntity
{
public:
    DECLARE_CLASS(C_GabeHailController, C_BaseEntity);
    DECLARE_CLIENTCLASS();
    C_GabeHailController() :m_received(0)
    {
        for (int i = 0; i < GABE_HAIL_MAX; ++i)
        {
            m_HailPos[i].Init(); m_HailState[i].Init();
            m_from[i].Init(); m_to[i].Init(); m_serial[i] = 0;
        }
    }
    virtual ~C_GabeHailController();
    virtual bool ShouldDraw() { return false; }
    virtual void OnDataChanged(DataUpdateType_t update);
    bool StoneAt(int i, Vector& p, float& radius) const
    {
        if (!m_serial[i] || m_HailState[i].x <= 0)return false;
        float t = clamp((gpGlobals->curtime - m_received) / 0.05f, 0.0f, 1.0f);
        p = m_from[i] + (m_to[i] - m_from[i]) * t;
        radius = m_HailState[i].x; return true;
    }
    Vector m_HailPos[GABE_HAIL_MAX], m_HailState[GABE_HAIL_MAX];
private:
    Vector m_from[GABE_HAIL_MAX], m_to[GABE_HAIL_MAX];
    int m_serial[GABE_HAIL_MAX];
    float m_received;
};
static CHandle<C_GabeHailController> s_hHail;
C_GabeHailController::~C_GabeHailController()
{
    if (s_hHail.Get() == this)s_hHail = NULL;
}
void C_GabeHailController::OnDataChanged(DataUpdateType_t update)
{
    BaseClass::OnDataChanged(update);
    float t = clamp((gpGlobals->curtime - m_received) / 0.05f, 0.0f, 1.0f);
    for (int i = 0; i < GABE_HAIL_MAX; ++i)
    {
        int serial = (m_HailState[i].x > 0) ? (int)m_HailState[i].y : 0;
        if (serial != 0 && serial == m_serial[i])
            m_from[i] += (m_to[i] - m_from[i]) * t;
        else m_from[i] = m_HailPos[i];
        m_to[i] = m_HailPos[i];
        m_serial[i] = serial;
    }
    m_received = gpGlobals->curtime; s_hHail = this;
}
IMPLEMENT_CLIENTCLASS_DT(C_GabeHailController, DT_GabeHailController, CGabeHailController)
RecvPropArray3(RECVINFO_ARRAY(m_HailPos), RecvPropVector(RECVINFO(m_HailPos[0]))),
RecvPropArray3(RECVINFO_ARRAY(m_HailState), RecvPropVector(RECVINFO(m_HailState[0]))),
END_RECV_TABLE()

// V5 shared values are defined in the shared .cpp; no changes required to the
// existing gabe_snow_shared.h or precipitation renderer.
extern ConVar gabe_weather_auto, gabe_weather_timescale, gabe_weather_lightning;
extern ConVar gabe_weather_thunderstorm, gabe_weather_humidity, gabe_weather_pressure;
extern ConVar gabe_weather_clouds, gabe_weather_forecast, gabe_weather_forecast_storm;
extern bool Gabe_WeatherVisualSky(const Vector &start,float &ceiling);
extern ConVar gabe_weather_forecast_eta, gabe_weather_propcover, gabe_weather_season_temperature;

static ConVar gabe_weather_propcover_radius("gabe_weather_propcover_radius", "1152", FCVAR_ARCHIVE, "Moving object cover distance.", true, 128, true, 2048);
static ConVar gabe_weather_thunder_volume("gabe_weather_thunder_volume", "0.8", FCVAR_ARCHIVE, "Lightning thunder volume.", true, 0, true, 1);
static ConVar gabe_weather_lightning_flash("gabe_weather_lightning_flash", "1", FCVAR_ARCHIVE, "Enable local dynamic lightning illumination.", true, 0, true, 1);

class C_GabeWeatherLightning : public C_BaseEntity
{
public:
    DECLARE_CLASS(C_GabeWeatherLightning, C_BaseEntity);
    DECLARE_CLIENTCLASS();
    C_GabeWeatherLightning() :m_flTime(-100), m_iSerial(0), m_seen(0), m_nextThunder(-1), m_volume(0)
    {
        m_vecStart.Init(); m_vecEnd.Init();
    }
    virtual ~C_GabeWeatherLightning();
    virtual bool ShouldDraw() { return false; }
    virtual void OnDataChanged(DataUpdateType_t type)
    {
        BaseClass::OnDataChanged(type);
        RegisterStrike();
        if (m_iSerial != 0 && m_iSerial != m_seen)
        {
            m_seen = m_iSerial;
            C_BasePlayer* p = C_BasePlayer::GetLocalPlayer();
            float age = gpGlobals->curtime - m_flTime;
            if (Gabe_WeatherEnabled() && p && age >= -0.1f && age < 0.75f)
            {
                float dist = (p->EyePosition() - m_vecEnd).Length();
                // 1 Source unit is about an inch; delay at sound speed.
                m_nextThunder = m_flTime + dist / 13500.0f;
                m_volume = clamp(1.0f - dist / 12000.0f, 0.0f, 1.0f);
                if (effects && gabe_weather_lightning_flash.GetBool())
                {
                    dlight_t* light = effects->CL_AllocDlight(0x4705);
                    if (light)
                    {
                        light->origin = m_vecEnd + Vector(0, 0, 160);
                        light->radius = 1800; light->decay = 9000; light->die = gpGlobals->curtime + 0.20f;
                        light->color.r = 190; light->color.g = 210; light->color.b = 255; light->color.exponent = 4;
                    }
                }
            }
        }
        SetNextClientThink(CLIENT_THINK_ALWAYS);
    }
    virtual void ClientThink()
    {
        if (!Gabe_WeatherEnabled())
        {
            m_nextThunder = -1;
            return;
        }
        if (m_nextThunder >= 0 && gpGlobals->curtime >= m_nextThunder)
        {
            float volume = m_volume * gabe_weather_thunder_volume.GetFloat();
            if (enginesound && volume > 0.01f)enginesound->EmitAmbientSound("gabe/weather/thunder.wav", volume);
            m_nextThunder = -1;
        }
    }
    Vector m_vecStart, m_vecEnd;
    float m_flTime;
    int m_iSerial;
private:
    void RegisterStrike();
    int m_seen;
    float m_nextThunder, m_volume;
};
IMPLEMENT_CLIENTCLASS_DT(C_GabeWeatherLightning, DT_GabeWeatherLightning, CGabeWeatherLightning)
RecvPropVector(RECVINFO(m_vecStart)),
RecvPropVector(RECVINFO(m_vecEnd)),
RecvPropFloat(RECVINFO(m_flTime)),
RecvPropInt(RECVINFO(m_iSerial)),
END_RECV_TABLE()
static CHandle<C_GabeWeatherLightning> s_hLightning;
void C_GabeWeatherLightning::RegisterStrike() { s_hLightning = this; }
C_GabeWeatherLightning::~C_GabeWeatherLightning() { if (s_hLightning.Get() == this)s_hLightning = NULL; }

class C_GabeIceTile : public C_BaseEntity
{
public:
    DECLARE_CLASS(C_GabeIceTile,C_BaseEntity);
    DECLARE_CLIENTCLASS();
    C_GabeIceTile():m_bFrozen(false){}
    virtual bool ShouldDraw(){return false;}
    int m_bFrozen;
};
IMPLEMENT_CLIENTCLASS_DT(C_GabeIceTile,DT_GabeIceTile,CGabeIceTile)
    RecvPropInt(RECVINFO(m_bFrozen)),
END_RECV_TABLE()

class C_GabeSurfaceController : public C_BaseEntity
{
public:
    DECLARE_CLASS(C_GabeSurfaceController,C_BaseEntity);
    DECLARE_CLIENTCLASS();
    C_GabeSurfaceController()
    {
        for(int i=0;i<GABE_SURFACE_MAX;++i)
        {m_Pos[i].Init();m_Shape[i].Init();m_State[i].Init();m_Impact[i].Init();}
    }
    virtual ~C_GabeSurfaceController();
    virtual void OnDataChanged(DataUpdateType_t type);
    virtual bool ShouldDraw(){return false;}
    Vector m_Pos[GABE_SURFACE_MAX],m_Shape[GABE_SURFACE_MAX];
    Vector m_State[GABE_SURFACE_MAX],m_Impact[GABE_SURFACE_MAX];
};
IMPLEMENT_CLIENTCLASS_DT(C_GabeSurfaceController,DT_GabeSurfaceController,CGabeSurfaceController)
    RecvPropArray3(RECVINFO_ARRAY(m_Pos),RecvPropVector(RECVINFO(m_Pos[0]))),
    RecvPropArray3(RECVINFO_ARRAY(m_Shape),RecvPropVector(RECVINFO(m_Shape[0]))),
    RecvPropArray3(RECVINFO_ARRAY(m_State),RecvPropVector(RECVINFO(m_State[0]))),
    RecvPropArray3(RECVINFO_ARRAY(m_Impact),RecvPropVector(RECVINFO(m_Impact[0]))),
END_RECV_TABLE()
static CHandle<C_GabeSurfaceController> s_hSurface;
C_GabeSurfaceController::~C_GabeSurfaceController(){if(s_hSurface.Get()==this)s_hSurface=NULL;}
void C_GabeSurfaceController::OnDataChanged(DataUpdateType_t type)
{BaseClass::OnDataChanged(type);s_hSurface=this;}


static void Gabe_OpenWeatherReport();
static void Gabe_CloseWeatherReport();


static void Gabe_CloseSnowMenu();

namespace
{
    const int CELL_SIZE = 32;
    const int CACHE_SIZE = 128; // > diameter of maximum radius in cells.
    const int MAX_RANGE = 48;
    const int BATCH_SIZE = 256;

    struct SnowCell
    {
        int x, y, band;
        bool known, valid;
        Vector corner[4];
        Vector light;
        unsigned int driftEpoch;
        float driftMass, driftBase, driftDelta, driftShelter;
    };

    // Small, bounded ring cache. Negative grid coordinates wrap correctly.
    static SnowCell s_cells[CACHE_SIZE][CACHE_SIZE];
    static int s_lastScanFrame = -1;
    static int s_lastDrawFrame = -1;
    static int s_currentBand = 0;
    static bool s_lastStaticCover = true;

    static int Wrap(int value)
    {
        int i = value % CACHE_SIZE;
        return i < 0 ? i + CACHE_SIZE : i;
    }

    static SnowCell& Cell(int x, int y)
    {
        return s_cells[Wrap(x)][Wrap(y)];
    }

    static bool Known(const SnowCell& cell, int x, int y, int band)
    {
        return cell.known && cell.x == x && cell.y == y && cell.band == band;
    }

    static void WorldTrace(const Vector& from, const Vector& to, unsigned int mask, trace_t& tr)
    {
        Ray_t ray;
        ray.Init(from, to);
        CTraceFilterWorldOnly worldFilter;
        CTraceFilterWorldAndPropsOnly propFilter;
        ITraceFilter* filter = gabe_weather_propcover.GetBool() ? static_cast<ITraceFilter*>(&propFilter) : static_cast<ITraceFilter*>(&worldFilter);
        if (gabe_weather_propcover.GetBool())mask |= MASK_SOLID;
        enginetrace->TraceRay(ray, mask, filter, &tr);
    }

    // Sample only static BSP ground, not props, players or doors.
    // Require open sky from the hit surface, not just an air pocket.
    static bool SampleGround(float x, float y, float startZ, Vector& point, Vector& normal)
    {
        trace_t ground;
        WorldTrace(Vector(x, y, startZ), Vector(x, y, startZ - 2048.0f),
            MASK_SOLID_BRUSHONLY | CONTENTS_WATER | CONTENTS_SLIME, ground);

        if (ground.startsolid || ground.allsolid || ground.fraction >= 1.0f ||
            ground.plane.normal.z < 0.60f ||
            (ground.surface.flags & (SURF_SKY | SURF_SKY2D | SURF_NODRAW)) ||
            (ground.contents & (CONTENTS_WATER | CONTENTS_SLIME)))
            return false;

        Vector above = ground.endpos + Vector(0, 0, 2.0f);
        if (enginetrace->GetPointContents(above) & (CONTENTS_WATER | CONTENTS_SLIME))
            return false;

        trace_t sky;
        WorldTrace(above, above + Vector(0, 0, MAX_TRACE_LENGTH),
            MASK_SOLID_BRUSHONLY, sky);
        if (sky.startsolid || sky.allsolid || sky.fraction >= 1.0f ||
            !(sky.surface.flags & (SURF_SKY | SURF_SKY2D)))
            return false;

        point = ground.endpos;
        normal = ground.plane.normal;
        return true;
    }

    static void SampleCell(SnowCell& cell, int x, int y, int band)
    {
        cell.x = x;
        cell.y = y;
        cell.band = band;
        cell.known = true;
        cell.valid = false;
        cell.driftEpoch = 0;
        cell.driftMass = cell.driftBase = cell.driftDelta = cell.driftShelter = 0.0f;

        float bx = float(x) * CELL_SIZE;
        float by = float(y) * CELL_SIZE;
        const float probe = band * 128.0f + 96.0f;
        const float heights[] = { 0.0f, -128.0f, 128.0f, 384.0f };

        Vector center, normal;
        float usedZ = probe;
        bool found = false;
        for (int k = 0; k < ARRAYSIZE(heights); ++k)
        {
            usedZ = probe + heights[k];
            if (SampleGround(bx + CELL_SIZE * 0.5f, by + CELL_SIZE * 0.5f,
                usedZ, center, normal))
            {
                found = true;
                break;
            }
        }
        if (!found)
            return;

        // Four corners plus the center keep a tile from bridging a cliff or
        // covering a wall. A tiny inset avoids ambiguous exact brush edges.
        const float inset = 0.08f;
        const float offsets[4][2] = {
            { inset,inset },{ CELL_SIZE - inset,inset },
            { CELL_SIZE - inset,CELL_SIZE - inset },{ inset,CELL_SIZE - inset }
        };

        for (int i = 0; i < 4; ++i)
        {
            Vector n;
            float px = bx + offsets[i][0], py = by + offsets[i][1];
            // Project the center's plane to the corner and reject a large step.
            float expected = center.z -
                (normal.x * (px - center.x) + normal.y * (py - center.y)) / normal.z;
            // Start locally above the projected surface; a roof above must
            // still pass the exposure test.
            if (!SampleGround(px, py, expected + 24.0f, cell.corner[i], n) ||
                fabsf(cell.corner[i].z - expected) > 6.0f)
                return;
            // Expand the sampled inset to the full grid edge to avoid seams.
            const float edgePX = bx + ((i == 1 || i == 2) ? CELL_SIZE : 0);
            const float edgePY = by + ((i == 2 || i == 3) ? CELL_SIZE : 0);
            cell.corner[i].z -= (n.x * (edgePX - px) + n.y * (edgePY - py)) / n.z;
            cell.corner[i].x = edgePX;
            cell.corner[i].y = edgePY;
        }
        Vector light = engine->GetLightForPoint(center + Vector(0, 0, 8), true);
        cell.light.Init(0.20f + 0.80f * sqrtf(clamp(light.x, 0.0f, 1.0f)),
            0.20f + 0.80f * sqrtf(clamp(light.y, 0.0f, 1.0f)),
            0.20f + 0.80f * sqrtf(clamp(light.z, 0.0f, 1.0f)));
        cell.valid = true;
    }


    // GABE V10 dynamic snow geometry
    #include "gabe_snow_drift_client.inc"



    static int s_slushHashFrame=-1;
    static int s_slushHeads[256],s_slushNext[GABE_SURFACE_MAX];
    static unsigned int SlushBucket(int x,int y)
    {return ((unsigned int)x*73856093u^(unsigned int)y*19349663u)&255u;}
    static bool SlushAt(float x,float y,float z)
    {
        C_GabeSurfaceController *surf=s_hSurface.Get();
        if(!surf||!gabe_weather_surface_physics.GetBool()||gabe_weather_slush_amount.GetFloat()<0.02f)return false;
        if(s_slushHashFrame!=gpGlobals->framecount)
        {
            s_slushHashFrame=gpGlobals->framecount;
            for(int i=0;i<256;++i)s_slushHeads[i]=-1;
            for(int i=0;i<GABE_SURFACE_MAX;++i)
            {
                if((int)surf->m_State[i].x!=GABE_SURFACE_SLUSH)continue;
                const Vector &p=surf->m_Pos[i];
                unsigned int h=SlushBucket((int)floorf(p.x/GABE_SURFACE_TILE),(int)floorf(p.y/GABE_SURFACE_TILE));
                s_slushNext[i]=s_slushHeads[h];s_slushHeads[h]=i;
            }
        }
        unsigned int h=SlushBucket((int)floorf(x/GABE_SURFACE_TILE),(int)floorf(y/GABE_SURFACE_TILE));
        for(int i=s_slushHeads[h];i>=0;i=s_slushNext[i])
        {
            const Vector &p=surf->m_Pos[i],&shape=surf->m_Shape[i];
            if(fabsf(z-p.z)<5.0f&&GabeSnowMath::InEllipse(x-p.x,y-p.y,shape.x,shape.y))return true;
        }
        return false;
    }

    static bool HasCover(const SnowCell& c, float depth)
    {
        if (!c.valid) return false;
        const Vector g((c.x+0.5f)*CELL_SIZE, (c.y+0.5f)*CELL_SIZE, DriftGroundZ(c));
        return !SlushAt(g.x,g.y,g.z) && DriftShape(g,c.band,depth) > 0;
    }

    // Build a spatial index once per main render, so tessellated vertices
    // need to evaluate only nearby deformation stamps.
    struct Influence
    {
        Vector pos;
        float rx, ry, c, s, cut;
    };
    struct StampLink { int stamp, next; };
    static Influence s_stamps[GABE_SNOW_MAX_STAMPS];
    static int s_heads[CACHE_SIZE][CACHE_SIZE];
    static CUtlVector<StampLink> s_links;
    static bool s_indexReady = false;
    static int s_indexX = 0, s_indexY = 0, s_indexRange = 0;

    static void BuildInfluences(int cx, int cy, int range)
    {
        memset(s_heads, 0xff, sizeof(s_heads));
        s_links.RemoveAll();
        s_indexReady = true;
        s_indexX = cx; s_indexY = cy; s_indexRange = range;
        for (int page = 0; page < GABE_SNOW_PAGES; ++page)
        {
            C_GabeSnowController* server = s_hSnowPages[page].Get();
            if (!server)continue;
            for (int i = 0; i < GABE_SNOW_PAGE_STAMPS; ++i)
            {
                const int stamp = page * GABE_SNOW_PAGE_STAMPS + i;
                const Vector& shape = server->m_StampShape[i], & meta = server->m_StampMeta[i];
                float cut = GabeSnowMath::RemainingCut(meta.x, server->m_flRefill, meta.y);
                if (cut <= 0.03f || shape.x <= 0 || shape.y <= 0)continue;
                Influence& inf = s_stamps[stamp];
                inf.pos = server->m_StampPos[i]; inf.rx = clamp(shape.x, 1.0f, 64.0f);
                inf.ry = clamp(shape.y, 1.0f, 64.0f);
                inf.c = cosf(shape.z); inf.s = sinf(shape.z); inf.cut = clamp(cut, 0.0f, 64.0f);
                float r = MAX(inf.rx, inf.ry) * 1.45f + 1.0f;
                int x0 = MAX(cx - range, (int)floorf((inf.pos.x - r) / CELL_SIZE));
                int x1 = MIN(cx + range, (int)floorf((inf.pos.x + r) / CELL_SIZE));
                int y0 = MAX(cy - range, (int)floorf((inf.pos.y - r) / CELL_SIZE));
                int y1 = MIN(cy + range, (int)floorf((inf.pos.y + r) / CELL_SIZE));
                for (int y = y0; y <= y1; ++y)
                    for (int x = x0; x <= x1; ++x)
                    {
                        int& head = s_heads[Wrap(x)][Wrap(y)];
                        StampLink link; link.stamp = stamp; link.next = head;
                        head = s_links.AddToTail(link);
                    }
            }
        }
    }
    static int StampHead(int x, int y)
    {
        if (!s_indexReady || abs(x - s_indexX) > s_indexRange || abs(y - s_indexY) > s_indexRange)return -1;
        return s_heads[Wrap(x)][Wrap(y)];
    }



    static Vector GroundAt(const SnowCell& cell, float u, float v)
    {
        const Vector a = cell.corner[0] + (cell.corner[1] - cell.corner[0]) * u;
        const Vector b = cell.corner[3] + (cell.corner[2] - cell.corner[3]) * u;
        return a + (b - a) * v;
    }


    // Keep snow, cloud/water and precipitation within one global frame
    // ceiling. World geometry leaves 12k triangles for falling particles.
    static int s_weatherMeshFrame=-1,s_weatherMeshCount=0;
    static int WeatherSurfaceTriangles()
    {return s_weatherMeshFrame==gpGlobals->framecount?s_weatherMeshCount:0;}
    #include "gabe_snow_drift_geometry.inc"


    struct WeatherVertex
    {
        Vector p;
        unsigned char r, g, b, a;
        float u,v;
        WeatherVertex() : u(0),v(0) {}
        WeatherVertex(const Vector& pos, int red, int green, int blue, int alpha)
            :p(pos), r((unsigned char)red), g((unsigned char)green),
            b((unsigned char)blue), a((unsigned char)alpha),u(pos.x/96.0f),v(pos.y/96.0f) {}
        WeatherVertex(const Vector& pos,int red,int green,int blue,int alpha,float tu,float tv)
            :p(pos),r((unsigned char)red),g((unsigned char)green),b((unsigned char)blue),
            a((unsigned char)alpha),u(tu),v(tv) {}
    };
    static ConVar gabe_weather_surface_triangles("gabe_weather_surface_triangles","24000",FCVAR_ARCHIVE,
        "Shared triangle limit for clouds, puddles, ice, physical hail and lightning.",true,0,true,36000);
    class CWeatherBatch
    {
    public:
        CWeatherBatch(IMatRenderContext* context, IMaterial* mat)
            :m_context(context), m_mat(mat), m_count(0) {}
        void Tri(const WeatherVertex& a, const WeatherVertex& b, const WeatherVertex& c)
        {
            if(s_weatherMeshFrame!=gpGlobals->framecount)
            {s_weatherMeshFrame=gpGlobals->framecount;s_weatherMeshCount=0;}
            const int snow=s_snowBudgetFrame==gpGlobals->framecount?s_snowAccepted:0;
            if(s_weatherMeshCount>=clamp(gabe_weather_surface_triangles.GetInt(),0,36000)||
                s_weatherMeshCount+snow>=48000)return;
            ++s_weatherMeshCount;
            m_verts[m_count * 3] = a; m_verts[m_count * 3 + 1] = b; m_verts[m_count * 3 + 2] = c;
            if (++m_count == BATCH_SIZE)Flush();
        }
        void Flush()
        {
            if (!m_count)return;
            m_context->Bind(m_mat);
            IMesh* mesh = m_context->GetDynamicMesh(false, NULL, NULL, m_mat);
            if (mesh)
            {
                CMeshBuilder mb; mb.Begin(mesh, MATERIAL_TRIANGLES, m_count);
                for (int i = 0; i < m_count * 3; ++i)
                {
                    const WeatherVertex& v = m_verts[i];
                    mb.Position3fv(v.p.Base());
                    mb.Color4ub(v.r, v.g, v.b, v.a);
                    mb.TexCoord2f(0,v.u,v.v);
                    mb.AdvanceVertex();
                }
                mb.End(false, true);
            }
            m_count = 0;
        }
    private:
        IMatRenderContext* m_context;
        IMaterial* m_mat;
        int m_count;
        WeatherVertex m_verts[BATCH_SIZE * 3];
    };

    static void DrawPhysicalHail(const Vector& eye)
    {
        if (!gabe_weather_hail_physics.GetBool() || !s_hHail.Get())return;
        IMaterial* mat = materials->FindMaterial("gabe/weather/snow_cover", TEXTURE_GROUP_CLIENT_EFFECTS);
        if (!mat || mat->IsErrorMaterial())return;
        CMatRenderContextPtr context(materials);
        context->Bind(mat); context->MatrixMode(MATERIAL_MODEL);
        context->PushMatrix(); context->LoadIdentity();
        CWeatherBatch batch(context, mat);
        for (int i = 0; i < GABE_HAIL_MAX; ++i)
        {
            Vector p; float r;
            if (!s_hHail->StoneAt(i, p, r) || (p - eye).LengthSqr() > 2048.0f * 2048.0f)continue;
            Vector v[6] = { p + Vector(r,0,0),p + Vector(0,r,0),p + Vector(-r,0,0),
                p + Vector(0,-r,0),p + Vector(0,0,r),p + Vector(0,0,-r) };
            for (int j = 0; j < 4; ++j)
            {
                int next = (j + 1) % 4, shade = 194 + j * 12;
                batch.Tri(WeatherVertex(v[4], 250, 253, 255, 255),
                    WeatherVertex(v[j], shade, shade + 8, shade + 15, 255),
                    WeatherVertex(v[next], shade, shade + 8, shade + 15, 255));
                batch.Tri(WeatherVertex(v[5], 125, 150, 176, 255),
                    WeatherVertex(v[next], shade, shade + 8, shade + 15, 255),
                    WeatherVertex(v[j], shade, shade + 8, shade + 15, 255));
            }
        }
        batch.Flush(); context->PopMatrix(); context->MatrixMode(MATERIAL_VIEW);
    }

    // Moving cover is sampled from the entity's actual collision surfaces,
    // then stored in its local space. It follows translation/rotation.
    // Bounded cache; only one new/dirty model is sampled per rendered frame.
    enum { PROP_COVER_CACHE = 128, PROP_COVER_GRID = 6, PROP_COVER_FACES = 36 };
    struct PropCoverFace { Vector p[4], normal; };
    struct PropCover
    {
        CHandle<C_BaseEntity> ent;
        float sampled, used;
        Vector origin;
        QAngle angles;
        int count;
        PropCoverFace face[PROP_COVER_FACES];
    };
    static PropCover s_propCover[PROP_COVER_CACHE];
    static int s_coverCursor = 1;
    static float s_nextPropSample = 0;

    static void ResetPropCover()
    {
        s_coverCursor = 1; s_nextPropSample = 0;
        for (int i = 0; i < PROP_COVER_CACHE; ++i)
        {
            s_propCover[i].ent = NULL; s_propCover[i].count = 0; s_propCover[i].sampled = -100; s_propCover[i].used = -100;
        }
    }
    static bool EligibleCover(C_BaseEntity* ent, const Vector& eye)
    {
        return ent && ent != C_BasePlayer::GetLocalPlayer() && ent->GetModel() &&
            !ent->IsDormant() && ent->ShouldDraw() && ent->GetSolid() != SOLID_NONE &&
            !ent->IsEffectActive(EF_NODRAW) &&
            (ent->GetAbsOrigin() - eye).LengthSqr() <= (gabe_weather_propcover_radius.GetFloat() * gabe_weather_propcover_radius.GetFloat());
    }
    static bool CoverSky(C_BaseEntity* ent, const Vector& p)
    {
        Ray_t ray; trace_t tr; CTraceFilterSimple filter(ent, COLLISION_GROUP_NONE);
        ray.Init(p + Vector(0, 0, 2), p + Vector(0, 0, MAX_TRACE_LENGTH));
        enginetrace->TraceRay(ray, MASK_SOLID, &filter, &tr);
        return !tr.startsolid && !tr.allsolid && tr.fraction < 1 &&
            (tr.surface.flags & (SURF_SKY | SURF_SKY2D));
    }
    static void SamplePropCover(PropCover& slot, C_BaseEntity* ent, float now)
    {
        slot.ent = ent; slot.sampled = slot.used = now; slot.origin = ent->GetAbsOrigin();
        slot.angles = ent->GetAbsAngles(); slot.count = 0;
        Vector mins, maxs; ent->GetRenderBoundsWorldspace(mins, maxs);
        float sx = maxs.x - mins.x, sy = maxs.y - mins.y, sz = maxs.z - mins.z;
        if (sx < 2 || sy < 2 || sz < 1 || sx>768 || sy>768 || sz>768)return;
        int nx = clamp((int)ceilf(sx / 12.0f), 3, (int)PROP_COVER_GRID);
        int ny = clamp((int)ceilf(sy / 12.0f), 3, (int)PROP_COVER_GRID);
        Vector p[PROP_COVER_GRID + 1][PROP_COVER_GRID + 1];
        Vector normal[PROP_COVER_GRID + 1][PROP_COVER_GRID + 1];
        bool valid[PROP_COVER_GRID + 1][PROP_COVER_GRID + 1];
        const float inset = 0.2f;
        for (int y = 0; y <= ny; ++y)for (int x = 0; x <= nx; ++x)
        {
            float px = mins.x + inset + (sx - 2 * inset) * x / nx, py = mins.y + inset + (sy - 2 * inset) * y / ny;
            Ray_t ray; trace_t tr;
            ray.Init(Vector(px, py, maxs.z + 4), Vector(px, py, mins.z - 4));
            enginetrace->ClipRayToEntity(ray, MASK_SOLID | CONTENTS_HITBOX, ent, &tr);
            valid[x][y] = !tr.startsolid && !tr.allsolid && tr.fraction < 1 && tr.plane.normal.z >= 0.48f && CoverSky(ent, tr.endpos);
            if (valid[x][y]) { p[x][y] = tr.endpos; normal[x][y] = tr.plane.normal; }
        }
        const matrix3x4_t& matrix = ent->EntityToWorldTransform();
        for (int y = 0; y < ny; ++y)for (int x = 0; x < nx; ++x)
        {
            if (!valid[x][y] || !valid[x + 1][y] || !valid[x + 1][y + 1] || !valid[x][y + 1])continue;
            Vector a = p[x][y], b = p[x + 1][y], c = p[x + 1][y + 1], d = p[x][y + 1];
            // Reject discontinuities across separate collision surfaces.
            float slope = MAX(sx / nx, sy / ny) * 1.4f + 1.0f;
            if (fabsf(a.z - b.z) > slope || fabsf(b.z - c.z) > slope ||
                fabsf(c.z - d.z) > slope || fabsf(d.z - a.z) > slope)continue;
            PropCoverFace& face = slot.face[slot.count++];
            VectorITransform(a, matrix, face.p[0]); VectorITransform(b, matrix, face.p[1]);
            VectorITransform(c, matrix, face.p[2]); VectorITransform(d, matrix, face.p[3]);
            VectorIRotate(normal[x][y], matrix, face.normal);
        }
    }
    static void DrawPropCover(const Vector& eye, float depth)
    {
        if (!gabe_weather_propcover.GetBool() || depth <= 0.04f || !cl_entitylist)return;
        const float now = gpGlobals->curtime;
        int highest = cl_entitylist->GetHighestEntityIndex();
        if (now >= s_nextPropSample)
        {
            s_nextPropSample = now + 0.05f;
            for (int attempt = 0; attempt < 128 && highest >= 1; ++attempt)
            {
                if (s_coverCursor > highest)s_coverCursor = 1;
                C_BaseEntity* ent = cl_entitylist->GetBaseEntity(s_coverCursor++);
                if (!EligibleCover(ent, eye))continue;
                int existing = -1, replacement = 0;
                for (int k = 0; k < PROP_COVER_CACHE; ++k)
                {
                    if (s_propCover[k].ent.Get() == ent) { existing = k; break; }
                    if (!s_propCover[k].ent.Get() || s_propCover[k].used < s_propCover[replacement].used)replacement = k;
                }
                int index = existing >= 0 ? existing : replacement;
                PropCover& slot = s_propCover[index];
                if (existing >= 0 && now - slot.sampled < 0.25f)continue;
                SamplePropCover(slot, ent, now);
                break;
            }
        }
        IMaterial* mat = materials->FindMaterial("gabe/weather/snow_cover", TEXTURE_GROUP_CLIENT_EFFECTS);
        if (!mat || mat->IsErrorMaterial())return;
        CMatRenderContextPtr context(materials); context->Bind(mat);
        context->MatrixMode(MATERIAL_MODEL); context->PushMatrix(); context->LoadIdentity();
        CSnowBatch batch(context, mat);
        for (int i = 0; i < PROP_COVER_CACHE; ++i)
        {
            PropCover& slot = s_propCover[i]; C_BaseEntity* ent = slot.ent.Get();
            if (!EligibleCover(ent, eye) || !slot.count || now - slot.sampled > 8.0f)continue;
            // Suppress stale cover after a large teleport; exposure is resampled.
            if ((slot.origin - ent->GetAbsOrigin()).LengthSqr() > 256 * 256)continue;
            slot.used = now;
            const matrix3x4_t& matrix = ent->EntityToWorldTransform();
            Vector light = engine->GetLightForPoint(ent->GetAbsOrigin(), true);
            float thickness = clamp(depth * 0.20f, 0.12f, 3.5f);
            for (int k = 0; k < slot.count; ++k)
            {
                const PropCoverFace& face = slot.face[k];
                Vector n; VectorRotate(face.normal, matrix, n);
                if (n.z < 0.35f)continue;
                SnowVertex v[4];
                for (int j = 0; j < 4; ++j)
                {
                    VectorTransform(face.p[j], matrix, v[j].p);
                    const float propRough = 0.66f + 0.70f * GabeSnowDrift::Noise(
                        face.p[j].x, face.p[j].y, 12.0f, 0x392bu);
                    v[j].p += n * (thickness * propRough * clamp(n.z, 0.35f, 1.0f) + 0.15f);
                    v[j].r = Tint(240, 0.25f + 0.75f * clamp(light.x, 0.0f, 1.0f), 1);
                    v[j].g = Tint(244, 0.25f + 0.75f * clamp(light.y, 0.0f, 1.0f), 1);
                    v[j].b = Tint(250, 0.25f + 0.75f * clamp(light.z, 0.0f, 1.0f), 1);
                }
                batch.Add(v[0], v[1], v[2], v[3]);
            }
        }
        batch.Flush(); context->PopMatrix(); context->MatrixMode(MATERIAL_VIEW);
    }

    static float BoltNoise(unsigned int n)
    {
        n ^= n >> 16; n *= 0x7feb352du; n ^= n >> 15; n *= 0x846ca68bu; n ^= n >> 16;
        return (float(n & 65535) / 32767.5f) - 1.0f;
    }
    static void BoltRibbon(CWeatherBatch& batch, const Vector& eye, const Vector& a, const Vector& b, float width, int alpha)
    {
        Vector side; CrossProduct(b - a, eye - (a + b) * 0.5f, side);
        if (VectorNormalize(side) < 0.001f)side.Init(1, 0, 0);
        side *= width;
        WeatherVertex v0(a - side, 205, 225, 255, alpha), v1(a + side, 205, 225, 255, alpha);
        WeatherVertex v2(b + side, 255, 255, 255, alpha), v3(b - side, 255, 255, 255, alpha);
        batch.Tri(v0, v1, v2); batch.Tri(v0, v2, v3);
    }
    static void DrawLightning(const Vector& eye)
    {
        C_GabeWeatherLightning* strike = s_hLightning.Get();
        if (!strike || !strike->m_iSerial)return;
        float age = gpGlobals->curtime - strike->m_flTime;
        if (age < 0 || age>0.36f || (age > 0.095f && age < 0.14f))return;
        IMaterial* mat = materials->FindMaterial("gabe/weather/lightning", TEXTURE_GROUP_CLIENT_EFFECTS);
        if (!mat || mat->IsErrorMaterial())return;
        CMatRenderContextPtr context(materials); context->Bind(mat);
        context->MatrixMode(MATERIAL_MODEL); context->PushMatrix(); context->LoadIdentity();
        CWeatherBatch batch(context, mat);
        Vector a = strike->m_vecStart, b = strike->m_vecEnd, prev = a;
        const int segments = 24;
        unsigned int seed = strike->m_iSerial * 113u;
        int alpha = (int)(255 * clamp(1.0f - age / 0.36f, 0.0f, 1.0f));
        for (int i = 1; i <= segments; ++i)
        {
            float t = float(i) / segments;
            float envelope = sinf(t * M_PI) * MIN(95.0f, (a - b).Length() * 0.11f);
            Vector next = a + (b - a) * t + Vector(BoltNoise(seed + i * 3) * envelope, BoltNoise(seed + i * 3 + 1) * envelope, 0);
            BoltRibbon(batch, eye, prev, next, 11, alpha / 5);
            BoltRibbon(batch, eye, prev, next, 2.5f, alpha);
            if (i % 5 == 0 && i < segments - 1)
            {
                Vector branch = next + Vector(BoltNoise(seed + i * 9) * 90, BoltNoise(seed + i * 9 + 1) * 90, -70);
                BoltRibbon(batch, eye, next, branch, 1.4f, alpha * 3 / 4);
            }
            prev = next;
        }
        batch.Flush(); context->PopMatrix(); context->MatrixMode(MATERIAL_VIEW);
    }


    // The server replicates saturation, while clients derive the same patch
    // locations from coordinates. Sample cached, exposed BSP ground only.
    enum { RAIN_IMPACTS = 96, PUDDLE_SECTORS = 16 };
    struct RainImpact { Vector pos; float time; bool active; };
    static RainImpact s_rainImpacts[RAIN_IMPACTS];
    static int s_nextImpact = 0;
    static float s_nextImpactTime = 0;

    static float PuddleHash(int x, int y, unsigned int salt)
    {
        unsigned int n = (unsigned int)x * 73856093u ^ (unsigned int)y * 19349663u ^ salt;
        n ^= n >> 16; n *= 0x7feb352du; n ^= n >> 15; n *= 0x846ca68bu; n ^= n >> 16;
        return float(n & 65535u) / 65535.0f;
    }
    static bool PuddleGround(float x, float y, int band, Vector& out)
    {
        int ix = (int)floorf(x / CELL_SIZE), iy = (int)floorf(y / CELL_SIZE);
        const SnowCell& c = Cell(ix, iy);
        if (!Known(c, ix, iy, band) || !c.valid)return false;
        float lo = c.corner[0].z, hi = lo;
        for (int i = 1; i < 4; ++i) { lo = MIN(lo, c.corner[i].z); hi = MAX(hi, c.corner[i].z); }
        if (hi - lo > 5.0f)return false;
        if (gabe_snow_cover.GetBool() && gabe_snow_depth.GetFloat() > 0.5f &&
            HasCover(c, gabe_snow_depth.GetFloat()))return false;
        out = GroundAt(c, x / CELL_SIZE - ix, y / CELL_SIZE - iy);
        return true;
    }
    static bool WetPoint(float x, float y, float plane, int band, float depth)
    {
        Vector g;
        if (!PuddleGround(x, y, band, g))return false;
        float water = plane - g.z;
        return water >= 0.05f && water <= depth + 0.25f;
    }
    static bool WetSegment(const Vector& center, const Vector& edge, int band, float depth)
    {
        Vector mid = center + (edge - center) * 0.5f;
        return WetPoint(edge.x, edge.y, edge.z, band, depth) &&
            WetPoint(mid.x, mid.y, mid.z, band, depth);
    }
    static ConVar gabe_weather_puddle_gloss("gabe_weather_puddle_gloss","1",FCVAR_ARCHIVE,
        "Intensity of simulated sky reflection on standing water.",true,0,true,2);
    static WeatherVertex PuddleVertex(const Vector& p,const Vector& eye,float cover,float edge,float alpha)
    {
        Vector viewDir=eye-p;VectorNormalize(viewDir);
        const float fresnel=powf(1.0f-clamp(fabsf(viewDir.z),0.0f,1.0f),3.0f);
        const float reflection=clamp((0.12f+0.78f*fresnel)*gabe_weather_puddle_gloss.GetFloat(),0.0f,1.0f);
        static int windFrame=-1;static float wind=0;
        if(windFrame!=gpGlobals->framecount)
        {windFrame=gpGlobals->framecount;wind=Gabe_WeatherWind(gpGlobals->curtime).Length()/17.6f;}
        const float time=gpGlobals->curtime;
        const float wave=0.5f+0.5f*sinf(p.x*0.078f+p.y*0.033f+time*(0.6f+wind*0.012f));
        const float shine=reflection*(0.86f+0.14f*wave);
        const int r=(int)(55+129*shine),g=(int)(69+139*shine),b=(int)(77+151*shine);
        const float opacity=clamp(alpha*(0.55f+0.42f*reflection)*edge*(0.8f+0.2f*cover),0.0f,255.0f);
        // Periodic water texture and small moving UV distortion. The
        // reflection tint is a cheap Fresnel approximation, not a mirror.
        return WeatherVertex(p,r,g,b,(int)opacity,
            p.x/78.0f+0.015f*sinf(p.y*0.063f+time*0.8f),
            p.y/78.0f+0.014f*cosf(p.x*0.054f-time*0.7f));
    }

    static void SurfaceRipple(CWeatherBatch &batch,const Vector &p,const Vector &center,
        float rx,float ry,float age);
    static void DrawPuddles(const Vector& eye, int band, float radius, float amount)
    {
        IMaterial* mat = materials->FindMaterial("gabe/weather/puddle_water_v14", TEXTURE_GROUP_CLIENT_EFFECTS);
        if (!mat || mat->IsErrorMaterial())return;
        CMatRenderContextPtr context(materials);
        context->Bind(mat); context->MatrixMode(MATERIAL_MODEL);
        context->PushMatrix(); context->LoadIdentity();
        CWeatherBatch batch(context, mat);
        const float spacing = 96.0f, maxDepth = gabe_weather_puddle_depth.GetFloat();
        int cx = (int)floorf(eye.x / spacing), cy = (int)floorf(eye.y / spacing);
        int range = MIN(17, (int)ceilf(radius / spacing));
        for (int dy = -range; dy <= range; ++dy)
            for (int dx = -range; dx <= range; ++dx)
            {
                int x = cx + dx, y = cy + dy;
                float seed = PuddleHash(x, y, 124u);
                if (seed > 0.15f + amount * 0.68f)continue;
                float px = (x + 0.5f) * spacing + (PuddleHash(x, y, 17u) - 0.5f) * 24;
                float py = (y + 0.5f) * spacing + (PuddleHash(x, y, 69u) - 0.5f) * 24;
                Vector g;
                if (!PuddleGround(px, py, band, g) || (g - eye).LengthSqr() > radius * radius)continue;
                float r = (23 + PuddleHash(x, y, 99u) * 16) * sqrtf(amount);
                float aspect = 0.62f + 0.38f * PuddleHash(x, y, 358u);
                float theta = PuddleHash(x, y, 555u) * 2 * M_PI;
                float c = cosf(theta), sn = sinf(theta);
                Vector center = g + Vector(0, 0, 0.12f + amount * maxDepth * 0.65f);
                Vector ring[PUDDLE_SECTORS]; float innerRadius = r;
                const int alpha = (int)(80 + 85 * amount);
                for (int k = 0; k < PUDDLE_SECTORS; ++k)
                {
                    float angle = float(k) * 2 * M_PI / PUDDLE_SECTORS;
                    float irregular = 0.78f + 0.22f * PuddleHash(x, y, 900u + k);
                    float u = cosf(angle) * r * irregular, v = sinf(angle) * r * aspect * irregular;
                    Vector offset(c * u - sn * v, sn * u + c * v, 0);
                    float lo = 0, hi = 1;
                    if (WetSegment(center, center + offset, band, maxDepth))lo = 1;
                    else for (int j = 0; j < 4; ++j)
                    {
                        float t = (lo + hi) * 0.5f;
                        if (WetSegment(center, center + offset * t, band, maxDepth))lo = t; else hi = t;
                    }
                    ring[k] = center + offset * lo;
                    innerRadius = MIN(innerRadius, offset.Length() * lo);
                }
                // A triangle fan makes a level water surface, clipped at steps.
                bool allSectors = true;
                WeatherVertex middle=PuddleVertex(center,eye,amount,1,alpha+38);
                for (int k = 0; k < PUDDLE_SECTORS; ++k)
                {
                    const Vector& a = ring[k], & b = ring[(k + 1) % PUDDLE_SECTORS];
                    if (!WetPoint((a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f, center.z, band, maxDepth))
                    {
                        allSectors = false; continue;
                    }
                    // The feathered outer ring avoids hard, grid-shaped borders.
                    Vector ai = center + (a - center) * 0.76f, bi = center + (b - center) * 0.76f;
                    WeatherVertex va=PuddleVertex(ai,eye,amount,1,alpha+38),vb=PuddleVertex(bi,eye,amount,1,alpha+38);
                    WeatherVertex ea=PuddleVertex(a,eye,amount,0,alpha+38),eb=PuddleVertex(b,eye,amount,0,alpha+38);
                    batch.Tri(middle, va, vb); batch.Tri(va, ea, eb); batch.Tri(va, eb, vb);
                }
                // Real local rain contacts create expanding, fading ripple rings.
                if (!allSectors || innerRadius < 3)continue;
                int drawn = 0;
                for (int i = 0; i < RAIN_IMPACTS && drawn < 3; ++i)
                {
                    const RainImpact& hit = s_rainImpacts[i];
                    float age = gpGlobals->curtime - hit.time;
                    if (!hit.active || age < 0 || age>0.65f || fabsf(hit.pos.z - g.z) > maxDepth + 1)continue;
                    Vector rp(hit.pos.x, hit.pos.y, center.z + 0.04f);
                    float rr = 1.1f + age * 13.0f;
                    if ((rp - center).Length() + rr + 0.7f > innerRadius * 0.93f)continue;
                    SurfaceRipple(batch,rp,center,innerRadius,innerRadius,age);
                    ++drawn;
                }
            }
        batch.Flush(); context->PopMatrix(); context->MatrixMode(MATERIAL_VIEW);
    }

    // World-space cloud sprites, not a change to the skybox or a HUD overlay.
    // Two soft, drifting decks render with depth testing beneath actual sky.
    static float s_cloudSky=-1.0f,s_cloudDeck=-1.0f,s_cloudTarget=-1.0f;
    static float s_cloudProbe=0,s_cloudLastSky=-100,s_cloudTime=0,s_cloudSetting=-1;
    static Vector s_cloudDrift(0,0,0);
    static GabeCloudProfile s_cloudVisual;
    static bool s_cloudVisualReady=false;
    static int CurrentCloudType()
    {
        const int overrideType=gabe_weather_cloud_type.GetInt();
        if(overrideType>=0)return overrideType;
        const int mode=Gabe_IsSnowing()?GABE_WEATHER_SNOW:Gabe_WeatherMode();
        return Gabe_ChooseCloud(mode,gabe_weather_thunderstorm.GetBool(),gabe_weather_clouds.GetFloat(),
            mode==GABE_WEATHER_SNOW?gabe_snow_intensity.GetFloat():gabe_weather_intensity.GetFloat(),
            gabe_weather_humidity.GetFloat());
    }
    static void BlendCloudProfile(const GabeCloudProfile &target,float dt)
    {
        if(!s_cloudVisualReady){s_cloudVisual=target;s_cloudVisualReady=true;return;}
        const float t=MIN(dt*0.65f,1.0f);
        s_cloudVisual.tile+=(target.tile-s_cloudVisual.tile)*t;
        s_cloudVisual.width+=(target.width-s_cloudVisual.width)*t;
        s_cloudVisual.height+=(target.height-s_cloudVisual.height)*t;
        s_cloudVisual.altitude+=(target.altitude-s_cloudVisual.altitude)*t;
        s_cloudVisual.separation+=(target.separation-s_cloudVisual.separation)*t;
        s_cloudVisual.opacity+=(target.opacity-s_cloudVisual.opacity)*t;
        s_cloudVisual.tint+=(target.tint-s_cloudVisual.tint)*t;
        s_cloudVisual.drift+=(target.drift-s_cloudVisual.drift)*t;
    }
    static void ResetClouds()
    {s_cloudSky=-1;s_cloudDeck=s_cloudTarget=-1;s_cloudProbe=0;s_cloudLastSky=-100;s_cloudTime=0;s_cloudSetting=-1;s_cloudDrift.Init();s_cloudVisualReady=false;}
    static float CloudHash(int x,int y,int layer)
    {
        unsigned int n=(unsigned int)x*73856093u^(unsigned int)y*19349663u^(unsigned int)layer*83492791u;
        n^=n>>16;n*=0x7feb352du;n^=n>>15;n*=0x846ca68bu;n^=n>>16;
        return float(n&65535u)/65535.0f;
    }
    struct CloudCard {Vector center;float width,height,thickness,seed,distance;int alpha;};
    static ConVar gabe_weather_cloud_thickness("gabe_weather_cloud_thickness","1",FCVAR_ARCHIVE,
        "Scale the thickness of the curved cloud top and underside.",true,0.15f,true,3);
    static WeatherVertex CloudSurfaceVertex(const CloudCard& c,float radius,float angle,bool top,int color)
    {
        const float lobe=1.0f+0.09f*sinf(angle*5.0f+c.seed)+0.05f*cosf(angle*3.0f-c.seed);
        const float x=cosf(angle)*radius*lobe,y=sinf(angle)*radius*lobe;
        const float dome=sqrtf(MAX(0.0f,1-radius*radius));
        const float height=c.thickness*dome*(top?1.0f:-0.55f);
        const float detail=radius*dome*c.thickness*0.12f*sinf(angle*4+c.seed);
        const int alpha=(int)(c.alpha*clamp((1.0f-radius)*4.0f,0.0f,1.0f));
        return WeatherVertex(c.center+Vector(x*c.width,y*c.height,height+detail),
            color,color,MIN(255,color+(top?3:10)),alpha,0.5f+x*0.42f,0.5f+y*0.42f);
    }
    static void DrawCloudSurface(CWeatherBatch& batch,const CloudCard& c,bool top,int color)
    {
        const int n=12;
        WeatherVertex center=CloudSurfaceVertex(c,0,0,top,color);
        WeatherVertex ring[3][12];
        for(int r=0;r<3;++r)
            for(int k=0;k<n;++k)
                ring[r][k]=CloudSurfaceVertex(c,(r+1)/3.0f,k*2*M_PI/n,top,color);
        for(int k=0;k<n;++k)
        {
            const int j=(k+1)%n;
            batch.Tri(center,ring[0][k],ring[0][j]);
            for(int r=0;r<2;++r)
            {
                batch.Tri(ring[r][k],ring[r+1][k],ring[r+1][j]);
                batch.Tri(ring[r][k],ring[r+1][j],ring[r][j]);
            }
        }
    }
    static void DrawClouds(const Vector &eye)
    {
        if(!gabe_weather_cloud_render.GetBool())return;
        float now=gpGlobals->curtime;
        if(now>=s_cloudProbe)
        {
            s_cloudProbe=now+0.5f;
            const Vector offsets[]={Vector(0,0,0),Vector(192,0,0),Vector(-192,0,0),Vector(0,192,0),Vector(0,-192,0)};
            for(int i=0;i<ARRAYSIZE(offsets);++i)
            {
                Vector p=eye+offsets[i];float skyZ=0;
                if(Gabe_WeatherVisualSky(p,skyZ))
                {
                    float desired=gabe_weather_cloud_height.GetFloat();
                    // Fixed world altitude for a given sky ceiling. Do not
                    // let the cloud deck follow ordinary vertical camera motion.
                    if(s_cloudSetting<0||fabsf(skyZ-s_cloudSky)>128||fabsf(desired-s_cloudSetting)>1)
                    {
                        s_cloudTarget=MIN(skyZ-8,p.z+desired);
                        if(s_cloudSetting<0)s_cloudDeck=s_cloudTarget;
                        s_cloudSetting=desired;
                    }
                    s_cloudSky=skyZ;s_cloudLastSky=now;break;
                }
            }
        }
        float dt=clamp(now-s_cloudTime,0.0f,0.15f);s_cloudTime=now;
        BlendCloudProfile(Gabe_CloudProfile(CurrentCloudType()),dt);
        const GabeCloudProfile &profile=s_cloudVisual;
        s_cloudDrift+=Gabe_WeatherWind(now)*dt*0.4f*profile.drift;
        s_cloudDeck+=(s_cloudTarget-s_cloudDeck)*MIN(dt*0.5f,1.0f);
        if(now-s_cloudLastSky>12||!s_cloudVisualReady)return;
        float coverage=clamp(gabe_weather_clouds.GetFloat()*0.01f,0.0f,1.0f);
        if(coverage<0.01f)return;
        IMaterial *topMat=materials->FindMaterial("gabe/weather/cloud_top",TEXTURE_GROUP_CLIENT_EFFECTS);
        IMaterial *bottomMat=materials->FindMaterial("gabe/weather/cloud_bottom",TEXTURE_GROUP_CLIENT_EFFECTS);
        if(!topMat||topMat->IsErrorMaterial()||!bottomMat||bottomMat->IsErrorMaterial())return;
        CUtlVector<CloudCard> cards;
        const float tile=clamp(profile.tile,320.0f,1000.0f);
        float z=MIN(s_cloudSky-8,s_cloudDeck+(profile.altitude-1.0f)*gabe_weather_cloud_height.GetFloat());
        for(int layer=1;layer>=0;--layer)
        {
            Vector drift=s_cloudDrift*(layer?1.55f:1.0f);
            int cx=(int)floorf((eye.x-drift.x)/tile),cy=(int)floorf((eye.y-drift.y)/tile);
            for(int dy=-5;dy<=5;++dy)for(int dx=-5;dx<=5;++dx)
            {
                if(dx*dx+dy*dy>30)continue;
                int x=cx+dx,y=cy+dy;
                float pick=CloudHash(x,y,layer);
                float alpha=clamp((coverage-pick+0.13f)*3.5f,0.0f,1.0f)*coverage;
                if(alpha<0.015f)continue;
                CloudCard c;
                c.center.Init((x+0.5f)*tile+drift.x,(y+0.5f)*tile+drift.y,
                    z-(layer?0:MIN(360.0f,gabe_weather_cloud_height.GetFloat()*profile.separation)));
                c.width=profile.tile*profile.width*(0.85f+CloudHash(x,y,layer+3)*0.55f);
                c.height=profile.tile*profile.height*(0.75f+CloudHash(x,y,layer+5)*0.48f);
                c.thickness=clamp(MIN(c.width,c.height)*0.23f*gabe_weather_cloud_thickness.GetFloat(),12.0f,230.0f);
                c.center.z=MIN(c.center.z,s_cloudSky-c.thickness-10.0f);
                c.seed=CloudHash(x,y,layer+13)*6.283185f;
                c.distance=(c.center-eye).LengthSqr();
                c.alpha=(int)MIN(255.0f,alpha*profile.opacity*(layer?170:210));
                // Back-to-front insertion; a small bounded set of cards.
                int index=cards.AddToTail(c);
                while(index>0&&cards[index-1].distance<c.distance)
                {cards[index]=cards[index-1];--index;}
                cards[index]=c;
            }
        }
        if(!cards.Count())return;
        CMatRenderContextPtr context(materials);
        context->MatrixMode(MATERIAL_MODEL);context->PushMatrix();context->LoadIdentity();
        // Opposite cloud textures: bright sunlit tops, denser grey bases.
        // Draw both around the altitude transition for a soft 3D rim.
        const int tint=(int)clamp(249.0f-coverage*28-profile.tint,75.0f,255.0f);
        const int cloudStart=WeatherSurfaceTriangles();
        for(int pass=0;pass<2;++pass)
        {
            const bool top=(eye.z>=z)?pass==1:pass==0;
            IMaterial* mat=top?topMat:bottomMat;
            CWeatherBatch batch(context,mat);
            for(int i=0;i<cards.Count();++i)
            {
                if(WeatherSurfaceTriangles()-cloudStart>=12000)break;
                const CloudCard& c=cards[i];
                if(top&&eye.z<c.center.z-c.thickness*0.80f)continue;
                if(!top&&eye.z>c.center.z+c.thickness*1.10f)continue;
                DrawCloudSurface(batch,c,top,top?MIN(255,tint+24):MAX(55,tint-18));
            }
            batch.Flush();
        }
        context->PopMatrix();context->MatrixMode(MATERIAL_VIEW);
    }

    static void SurfaceRipple(CWeatherBatch &batch,const Vector &p,const Vector &center,
        float rx,float ry,float age)
    {
        if(age<0||age>0.8f)return;
        float rr=1+age*19;
        int alpha=(int)(180*(1-age/0.8f));
        // Keep rings inside the irregular puddle outline.
        rx*=0.78f;ry*=0.78f;
        for(int k=0;k<12;++k)
        {
            float a=k*2*M_PI/12,b=(k+1)*2*M_PI/12;
            Vector a1=p+Vector(cosf(a)*rr,sinf(a)*rr,0),b1=p+Vector(cosf(b)*rr,sinf(b)*rr,0);
            Vector a2=p+Vector(cosf(a)*(rr+0.65f),sinf(a)*(rr+0.65f),0),b2=p+Vector(cosf(b)*(rr+0.65f),sinf(b)*(rr+0.65f),0);
            if(!GabeSnowMath::InEllipse(a2.x-center.x,a2.y-center.y,rx,ry)||
               !GabeSnowMath::InEllipse(b2.x-center.x,b2.y-center.y,rx,ry))continue;
            WeatherVertex av(a1,210,232,250,alpha),bv(b1,210,232,250,alpha),
                ao(a2,210,232,250,0),bo(b2,210,232,250,0);
            batch.Tri(av,ao,bo);batch.Tri(av,bo,bv);
            const Vector a0=p+Vector(cosf(a)*MAX(0.0f,rr-0.7f),sinf(a)*MAX(0.0f,rr-0.7f),0);
            const Vector b0=p+Vector(cosf(b)*MAX(0.0f,rr-0.7f),sinf(b)*MAX(0.0f,rr-0.7f),0);
            WeatherVertex da(a0,30,53,70,alpha/2),db(b0,30,53,70,alpha/2);
            batch.Tri(da,av,bv);batch.Tri(da,bv,db);
        }
        // A short-lived splash crown rises out of the actual impact.
        if(age<0.16f && GabeSnowMath::InEllipse(p.x-center.x,p.y-center.y,rx*0.8f,ry*0.8f))
        {
            const float t=age/0.16f, height=MAX(0.0f,6.0f*t*(1.0f-t));
            const float radius=0.6f+t*1.8f;
            for(int k=0;k<6;++k)
            {
                float a=k*2*M_PI/6,b=(k+1)*2*M_PI/6;
                Vector q=p+Vector(cosf(a)*radius,sinf(a)*radius,height);
                Vector r=p+Vector(cosf(b)*radius,sinf(b)*radius,height);
                batch.Tri(WeatherVertex(p,160,195,225,alpha/3),WeatherVertex(q,205,230,250,alpha/2),
                    WeatherVertex(r,205,230,250,alpha/2));
            }
        }
    }
    static void DrawNetworkSurfaces(const Vector &eye)
    {
        C_GabeSurfaceController *controller=s_hSurface.Get();
        if(!controller)return;
        const char *mats[]={"gabe/weather/puddle_water_v14","gabe/weather/slush_surface","gabe/weather/ice_surface"};
        for(int pass=0;pass<3;++pass)
        {
            IMaterial *mat=materials->FindMaterial(mats[pass],TEXTURE_GROUP_CLIENT_EFFECTS);
            if(!mat||mat->IsErrorMaterial())continue;
            CMatRenderContextPtr context(materials);context->Bind(mat);
            context->MatrixMode(MATERIAL_MODEL);context->PushMatrix();context->LoadIdentity();
            CWeatherBatch batch(context,mat);
            for(int i=0;i<GABE_SURFACE_MAX;++i)
            {
                int kind=(int)controller->m_State[i].x;
                if(kind==0||!(pass==0?kind==GABE_SURFACE_PUDDLE:pass==1?kind==GABE_SURFACE_SLUSH:
                    (kind==GABE_SURFACE_PUDDLE_ICE||kind==GABE_SURFACE_WATER_ICE)))continue;
                Vector center=controller->m_Pos[i],shape=controller->m_Shape[i];
                if((center-eye).LengthSqr()>1600.0f*1600.0f||shape.x<=0||shape.y<=0||shape.z<=0)continue;
                center.z+=shape.z+0.10f;
                float cover=clamp(controller->m_State[i].z,0.0f,1.0f);
                if(kind==GABE_SURFACE_WATER_ICE)
                {
                    // Perfectly match the square static collision tile.
                    Vector a=center+Vector(-shape.x,-shape.y,0),b=center+Vector(shape.x,-shape.y,0),
                        c=center+Vector(shape.x,shape.y,0),d=center+Vector(-shape.x,shape.y,0);
                    int alpha=(int)(175+65*cover);
                    WeatherVertex va(a,184,218,245,alpha),vb(b,184,218,245,alpha),
                        vc(c,184,218,245,alpha),vd(d,184,218,245,alpha);
                    batch.Tri(va,vb,vc);batch.Tri(va,vc,vd);continue;
                }
                int red=pass==0?99:(pass==1?165:193),green=pass==0?123:(pass==1?176:220),blue=pass==0?150:(pass==1?185:244);
                int alpha=(int)(pass==0?90+80*cover:150+70*cover);
                WeatherVertex middle=pass==0?PuddleVertex(center,eye,cover,1,alpha+42):WeatherVertex(center,red,green,blue,alpha);
                const float seed=PuddleHash((int)floorf(center.x/32),(int)floorf(center.y/32),91u)*6.283185f;
                const int sectors=pass==0?24:16;
                for(int k=0;k<sectors;++k)
                {
                    float a=k*2*M_PI/sectors,b=(k+1)*2*M_PI/sectors;
                    const float ra=pass==0?0.89f+0.07f*sinf(a*3+seed)+0.04f*cosf(a*7-seed):1.0f;
                    const float rb=pass==0?0.89f+0.07f*sinf(b*3+seed)+0.04f*cosf(b*7-seed):1.0f;
                    Vector va=center+Vector(cosf(a)*shape.x*ra,sinf(a)*shape.y*ra,0);
                    Vector vb=center+Vector(cosf(b)*shape.x*rb,sinf(b)*shape.y*rb,0);
                    WeatherVertex ia(center+(va-center)*0.80f,red,green,blue,alpha),
                        ib(center+(vb-center)*0.80f,red,green,blue,alpha),
                        oa(va,red,green,blue,0),ob(vb,red,green,blue,0);
                    if(pass==0)
                    {
                        ia=PuddleVertex(ia.p,eye,cover,1,alpha+42);ib=PuddleVertex(ib.p,eye,cover,1,alpha+42);
                        oa=PuddleVertex(oa.p,eye,cover,0,alpha+42);ob=PuddleVertex(ob.p,eye,cover,0,alpha+42);
                    }
                    batch.Tri(middle,ia,ib);batch.Tri(ia,oa,ob);batch.Tri(ia,ob,ib);
                }
                if(pass==0)
                {
                    Vector p=controller->m_Impact[i];p.z=center.z+0.06f;
                    SurfaceRipple(batch,p,center,shape.x,shape.y,gpGlobals->curtime-controller->m_State[i].y);
                    // Existing local precipitation impacts also make ripples.
                    int drawn=0;
                    for(int j=0;j<RAIN_IMPACTS&&drawn<2;++j)
                    {
                        const RainImpact &hit=s_rainImpacts[j];
                        if(!hit.active||fabsf(hit.pos.z-controller->m_Pos[i].z)>5||
                           !GabeSnowMath::InEllipse(hit.pos.x-center.x,hit.pos.y-center.y,shape.x,shape.y))continue;
                        float age=gpGlobals->curtime-hit.time;
                        if(age<0||age>0.8f)continue;
                        Vector q(hit.pos.x,hit.pos.y,center.z+0.06f);
                        SurfaceRipple(batch,q,center,shape.x,shape.y,age);++drawn;
                    }
                }
            }
            batch.Flush();context->PopMatrix();context->MatrixMode(MATERIAL_VIEW);
        }
    }



    static void ScanOne(int cx, int cy, int dx, int dy, int band, int range, int& budget)
    {
        if (budget <= 0 || dx * dx + dy * dy > range * range)
            return;
        int x = cx + dx, y = cy + dy;
        SnowCell& cell = Cell(x, y);
        if (Known(cell, x, y, band))
            return;
        SampleCell(cell, x, y, band);
        --budget;
    }

    static void Scan(int cx, int cy, int band, int range)
    {
        // Populate closest tiles first, examining only the perimeter of each ring.
        int budget = gabe_snow_scan_budget.GetInt();
        ScanOne(cx, cy, 0, 0, band, range, budget);
        for (int ring = 1; ring <= range && budget > 0; ++ring)
        {
            for (int dx = -ring; dx <= ring && budget > 0; ++dx)
            {
                ScanOne(cx, cy, dx, -ring, band, range, budget);
                ScanOne(cx, cy, dx, ring, band, range, budget);
            }
            for (int dy = -ring + 1; dy < ring && budget > 0; ++dy)
            {
                ScanOne(cx, cy, -ring, dy, band, range, budget);
                ScanOne(cx, cy, ring, dy, band, range, budget);
            }
        }
    }
}

int Gabe_WeatherWorldTriangles()
{
    return WeatherSurfaceTriangles()+
        (s_snowBudgetFrame==gpGlobals->framecount?s_snowAccepted:0);
}

void Gabe_RainImpact(const Vector& pos)
{
    if (!Gabe_WeatherEnabled())return;
    if (!gabe_weather_puddles.GetBool() || gabe_weather_puddle_amount.GetFloat() < 0.02f)return;
    C_BasePlayer* player = C_BasePlayer::GetLocalPlayer();
    if (!player || (pos - player->EyePosition()).LengthSqr() > 640.0f * 640.0f)return;
    float now = gpGlobals->curtime;
    if (now < s_nextImpactTime)return;
    s_nextImpactTime = now + 0.018f;
    RainImpact& hit = s_rainImpacts[s_nextImpact++ % RAIN_IMPACTS];
    hit.pos = pos; hit.time = now; hit.active = true;
}

void Gabe_ResetSnowAccumulation()
{
    ClearDrifts();
    ResetPropCover();
    s_hLightning = NULL;
    s_hSurface=NULL;ResetClouds();s_slushHashFrame=-1;
    Gabe_CloseWeatherReport();
    s_nextImpact = 0; s_nextImpactTime = 0;
    for (int i = 0; i < RAIN_IMPACTS; ++i)s_rainImpacts[i].active = false;
    // Do not memset Vector objects. Only the flags are needed for invalidation.
    for (int y = 0; y < CACHE_SIZE; ++y)
        for (int x = 0; x < CACHE_SIZE; ++x)
        {
            s_cells[x][y].known = false;
            s_cells[x][y].valid = false;
        }
    s_lastScanFrame = -1;
    s_lastDrawFrame = -1;
    s_indexReady = false;
    s_links.RemoveAll();
    Gabe_CloseSnowMenu();
}

void Gabe_DrawSnowAccumulation()
{
    if (!Gabe_WeatherEnabled())return;
    if (!C_BasePlayer::GetLocalPlayer() ||
        CurrentViewID() != VIEW_MAIN ||
        (view->GetDrawFlags() & (DF_RENDER_REFLECTION | DF_RENDER_REFRACTION)))
        return;

    const float depth = clamp(gabe_snow_depth.GetFloat(), 0.0f, 48.0f);
    if (depth <= 0.04f && s_driftHadSnow) ClearDrifts();
    const bool drawSnow = gabe_snow_cover.GetBool() && depth > 0.04f;
    const float water = clamp(gabe_weather_puddle_amount.GetFloat(), 0.0f, 1.0f);
    const bool drawWater = gabe_weather_puddles.GetBool() && water > 0.02f;

    // Do not draw the layer twice in one main view frame.
    if (s_lastDrawFrame == gpGlobals->framecount)
        return;
    s_lastDrawFrame = gpGlobals->framecount;

    const Vector& eye = CurrentViewOrigin();
    DrawClouds(eye);
    DrawNetworkSurfaces(eye);
    DrawPhysicalHail(eye);
    DrawLightning(eye);
    DrawPropCover(eye, depth);
    if (!drawSnow && !drawWater)return;
    const int cx = (int)floorf(eye.x / CELL_SIZE);
    const int cy = (int)floorf(eye.y / CELL_SIZE);
    const int band = (int)floorf(eye.z / 128.0f);
    s_currentBand = band;
    const int range = MIN(MAX_RANGE, gabe_snow_cover_radius.GetInt() / CELL_SIZE);

    if (s_lastStaticCover != gabe_weather_propcover.GetBool())
    {
        s_lastStaticCover = gabe_weather_propcover.GetBool();
        for (int y = 0; y < CACHE_SIZE; ++y)for (int x = 0; x < CACHE_SIZE; ++x)
            s_cells[x][y].known = false;
    }
    if (s_lastScanFrame != gpGlobals->framecount)
    {
        Scan(cx, cy, band, range);
        s_lastScanFrame = gpGlobals->framecount;
    }
    UpdateSnowDrifts(cx, cy, band, range, depth);

    if (drawWater&&!gabe_weather_surface_physics.GetBool())DrawPuddles(eye, band, float(range * CELL_SIZE), water);
    if (!drawSnow)return;
    BuildInfluences(cx, cy, range);
    IMaterial* mat = materials->FindMaterial("gabe/weather/snow_cover", TEXTURE_GROUP_CLIENT_EFFECTS);
    if (!mat || mat->IsErrorMaterial())
        return;

    CMatRenderContextPtr context(materials);
    context->Bind(mat);
    // Explicit identity model matrix; all our vertices are in world space.
    context->MatrixMode(MATERIAL_MODEL);
    context->PushMatrix();
    context->LoadIdentity();

    CSnowBatch batch(context, mat);
    for (int dy = -range; dy <= range; ++dy)
        for (int dx = -range; dx <= range; ++dx)
        {
            if (dx*dx + dy*dy > range*range) continue;
            const int x = cx+dx, y = cy+dy;
            const SnowCell& cell = Cell(x,y);
            if (!DriftCell(cell,x,y,band)) continue;
            const int head = StampHead(x,y);
            DrawCell(batch,cell,depth,Subdivisions(head,dx,dy),head,cx,cy,band,range);
        }
    batch.Flush();
    context->PopMatrix();
    context->MatrixMode(MATERIAL_VIEW);
}

// Called by global snow particles only, after their position was advanced.
// This is visual contact, not a physics collision. Unknown tiles fall back
// to the stock precipitation collision code.
bool Gabe_SnowHitsCover(const Vector& oldPos, const Vector& newPos)
{
    if (!Gabe_WeatherEnabled())return false;
    const float depth = clamp(gabe_snow_depth.GetFloat(),0.0f,48.0f);
    if (!gabe_snow_cover.GetBool() || depth <= 0.04f || newPos.z > oldPos.z) return false;
    const int x = (int)floorf(newPos.x/CELL_SIZE), y = (int)floorf(newPos.y/CELL_SIZE);
    const SnowCell& cell = Cell(x,y);
    if (!DriftCell(cell,x,y,s_currentBand)) return false;
    const Vector ground = GroundAt(cell,clamp(newPos.x/CELL_SIZE-x,0.0f,1.0f),
                                   clamp(newPos.y/CELL_SIZE-y,0.0f,1.0f));
    const SnowVertex top = TopAt(cell,ground,depth,StampHead(x,y));
    return top.signedDepth > 0 && oldPos.z >= top.p.z && newPos.z <= top.p.z;
}

// Native Source VGUI settings panel. No dependency on a specific spawnmenu
// layout or custom resource file; the host can open it from any map.
extern ConVar gabe_weather_audio, gabe_weather_volume, gabe_weather_indoor_volume;
// Live local report reads the same replicated values that drive the weather.
class CGabeWeatherReport :public vgui::Frame
{
    DECLARE_CLASS_SIMPLE(CGabeWeatherReport, vgui::Frame);
public:
    CGabeWeatherReport() :BaseClass(NULL, "GabeWeatherReport")
    {
        SetParent(enginevgui->GetPanel(PANEL_CLIENTDLL));
        SetTitle("Gabe-Mod | Weather report", true);
        SetSize(465, 350); SetSizeable(false); SetMoveable(true); SetDeleteSelfOnClose(false);
        for (int i = 0; i < 11; ++i)
        {
            m_rows[i] = new vgui::Label(this, "ReportLine", "");
            m_rows[i]->SetBounds(14, 32 + 25 * i, 435, 24);
        }
        SetVisible(false);
    }
    void Open()
    {
        int w, h; vgui::surface()->GetScreenSize(w, h);
        SetPos(MAX(0, (w - GetWide()) / 2), MAX(0, (h - GetTall()) / 2));
        SetVisible(true); MakePopup(); Activate();
        SetMouseInputEnabled(true); SetKeyBoardInputEnabled(true); MoveToFront();
        UpdateReport();
    }
    virtual void OnThink()
    {
        BaseClass::OnThink();
        if (IsVisible())UpdateReport();
    }
private:
    vgui::Label* m_rows[11];
    void UpdateReport()
    {
        char text[192];
        int mode = Gabe_WeatherMode();
        if (mode < 0)mode = Gabe_IsSnowing() ? GABE_WEATHER_SNOW : 0;
        float temp = gabe_snow_temperature.GetFloat();
        bool storm = gabe_weather_thunderstorm.GetBool();
        const float intensity = mode == GABE_WEATHER_SNOW ? gabe_snow_intensity.GetFloat() :
            (mode == GABE_WEATHER_CLEAR ? 0 : gabe_weather_intensity.GetFloat());
        const int kind=Gabe_WeatherKind(mode,storm,intensity,gabe_weather_clouds.GetFloat(),gabe_snow_windspeed.GetFloat());
        Q_snprintf(text, sizeof(text), "Current: %s   |   %s", Gabe_WeatherKindName(kind), gabe_weather_auto.GetBool() ? "Automatic" : "Manual");
        m_rows[0]->SetText(text);
        Q_snprintf(text, sizeof(text), "Temperature: %.1f C / %.1f F", temp, temp * 1.8f + 32);
        m_rows[1]->SetText(text);
        Q_snprintf(text, sizeof(text), "Humidity: %.0f%%   |   Pressure: %.0f hPa", gabe_weather_humidity.GetFloat(), gabe_weather_pressure.GetFloat());
        m_rows[2]->SetText(text);
        Q_snprintf(text, sizeof(text), "Clouds: %s | %.0f%%", gabe_weather_clouds.GetFloat()<1.0f?"None":Gabe_CloudProfile(CurrentCloudType()).name, gabe_weather_clouds.GetFloat());
        m_rows[3]->SetText(text);
        // Approximate mph conversion for Source inches/second.
        Q_snprintf(text, sizeof(text), "Wind: %.1f mph  |  Direction: %.0f deg", Gabe_WeatherWind(gpGlobals->curtime).Length() / 17.6f, gabe_snow_winddir.GetFloat());
        m_rows[4]->SetText(text);
        Q_snprintf(text, sizeof(text), "Precipitation multiplier: %.2f", intensity);
        m_rows[5]->SetText(text);
        Q_snprintf(text, sizeof(text), "Snow depth: %.2f units  |  Puddles: %.0f%%", gabe_snow_depth.GetFloat(), gabe_weather_puddle_amount.GetFloat() * 100);
        m_rows[6]->SetText(text);
        Q_snprintf(text,sizeof(text),"Slush: %.0f%%  |  Water ice: %.0f%%  |  Puddle ice: %.0f%%",
            gabe_weather_slush_amount.GetFloat()*100,gabe_weather_ice_amount.GetFloat()*100,gabe_weather_puddle_ice.GetFloat()*100);
        m_rows[9]->SetText(text);
        const int currentSeason = gabe_weather_season_current.GetInt();
        if (gabe_weather_season.GetInt() == GABE_SEASON_CYCLE)
        {
            if (gabe_weather_auto.GetBool())
                Q_snprintf(text, sizeof(text), "Season: %s | Next: %s in %d s", Gabe_SeasonName(currentSeason),
                    Gabe_SeasonName((currentSeason + 1) % 4), gabe_weather_season_eta.GetInt());
            else Q_snprintf(text, sizeof(text), "Season: %s | Cycle paused", Gabe_SeasonName(currentSeason));
        }
        else Q_snprintf(text, sizeof(text), "Season: %s | Fixed climate", Gabe_SeasonName(currentSeason));
        m_rows[10]->SetText(text);
        if (gabe_weather_auto.GetBool())
        {
            const int cloud=gabe_weather_cloud_type.GetInt()>=0?gabe_weather_cloud_type.GetInt():gabe_weather_forecast_cloud.GetInt();
            Q_snprintf(text, sizeof(text), "Forecast: %s | %s", Gabe_WeatherKindName(gabe_weather_forecast_kind.GetInt()),Gabe_CloudProfile(cloud).name);
            m_rows[7]->SetText(text);
            Q_snprintf(text, sizeof(text), "Expected conditions in: %.0f sec", gabe_weather_forecast_eta.GetFloat());
            m_rows[8]->SetText(text);
        }
        else { m_rows[7]->SetText("Forecast unavailable in manual mode."); m_rows[8]->SetText(""); }
    }
};
static CGabeWeatherReport* s_pWeatherReport = NULL;
static void Gabe_OpenWeatherReport()
{
    if (!s_pWeatherReport)s_pWeatherReport = new CGabeWeatherReport;
    s_pWeatherReport->Open();
}
static void Gabe_CloseWeatherReport()
{
    if (s_pWeatherReport && s_pWeatherReport->IsVisible())s_pWeatherReport->Close();
}
CON_COMMAND(gabe_weather_report, "Open the live dynamic weather report.")
{
    Gabe_OpenWeatherReport();
}


class CGabeSnowMenu;
static CGabeSnowMenu* s_pSnowMenu = NULL;

class CGabeSnowMenu : public vgui::Frame
{
    DECLARE_CLASS_SIMPLE(CGabeSnowMenu, vgui::Frame);
public:
    CGabeSnowMenu() :BaseClass(NULL, "GabeSnowSettings"), m_nSliders(0), m_nChecks(0)
    {
        SetParent(enginevgui->GetPanel(PANEL_CLIENTDLL));
        SetTitle("Gabe-Mod | Dynamic Weather", true);
        SetSize(870, 720);
        SetSizeable(false);
        SetDeleteSelfOnClose(false);
        SetMoveable(true);
        SetCloseButtonVisible(true);
        SetVisible(false);

        AddLabel("Server weather", 14, 32, 260, 20);
        AddCheck("Legacy snowfall", &gabe_snow, true, 14, 54);
        AddSlider("Intensity", &gabe_snow_intensity, 0, 30, 10, true, 14, 78);
        AddSlider("Snowfall speed", &gabe_snow_fallspeed, 10, 300, 1, true, 14, 104);
        AddSlider("Maximum depth", &gabe_snow_maxdepth, 0, 48, 1, true, 14, 130);
        AddSlider("Accumulation / sec", &gabe_snow_rate, 0, 100, 10, true, 14, 156);
        AddSlider("Temperature (C)", &gabe_snow_temperature, -50, 50, 1, true, 14, 182);
        AddSlider("Melting / sec", &gabe_snow_meltrate, 0, 100, 10, true, 14, 208);
        AddSlider("Track refill / sec", &gabe_snow_refill, 0, 100, 10, true, 14, 234);
        AddSlider("Wind speed", &gabe_snow_windspeed, 0, 150, 1, true, 14, 260);
        AddSlider("Wind direction", &gabe_snow_winddir, 0, 360, 1, true, 14, 286);
        AddCheck("Melt when snowfall stops", &gabe_snow_melt_when_off, true, 14, 314);

        AddLabel("Interaction", 302, 32, 260, 20);
        AddCheck("Player and NPC footprints", &gabe_snow_tracks, true, 302, 54);
        AddCheck("Physics collision deformation", &gabe_snow_physics, true, 302, 78);
        AddCheck("Snow crunch sounds", &gabe_snow_footsteps, true, 302, 102);
        AddLabel("Client graphics", 302, 133, 260, 20);
        AddCheck("Draw accumulated snow", &gabe_snow_cover, false, 302, 156);
        AddSlider("Coverage radius", &gabe_snow_cover_radius, 128, 1536, 1, false, 302, 182);
        AddSlider("Scan budget", &gabe_snow_scan_budget, 1, 64, 1, false, 302, 208);
        AddSlider("Mesh detail (0 - 3)", &gabe_snow_detail, 0, 3, 1, false, 302, 234);
        AddLabel("Graphics presets", 302, 270, 260, 18);
        AddButton("Low", "SnowLow", 302, 291, 60);
        AddButton("Medium", "SnowMedium", 365, 291, 63);
        AddButton("High", "SnowHigh", 431, 291, 60);
        AddButton("Ultra", "SnowUltra", 494, 291, 60);

        AddLabel("Weather and wind", 590, 32, 260, 20);
        AddSlider("Mode (-1 to 3)", &gabe_weather_mode, -1, 3, 1, true, 590, 54);
        AddLabel("-1 legacy / 0 clear / 1 rain", 590, 80, 270, 20);
        AddLabel("2 snow / 3 hail", 590, 100, 270, 20);
        AddSlider("Rain/hail density", &gabe_weather_intensity, 0, 30, 10, true, 590, 124);
        AddSlider("Rain speed", &gabe_weather_rain_speed, 100, 1500, 1, true, 590, 150);
        AddSlider("Hail speed", &gabe_weather_hail_speed, 200, 1500, 1, true, 590, 176);
        AddSlider("Hail size", &gabe_weather_hail_size, 5, 60, 10, true, 590, 202);
        AddSlider("Gust strength", &gabe_weather_gust, 0, 150, 1, true, 590, 228);
        AddSlider("Gust period (s)", &gabe_weather_gust_period, 1, 60, 1, true, 590, 254);
        AddCheck("Wind pushes physics props", &gabe_weather_wind_physics, true, 590, 282);
        AddCheck("Automatic weather", &gabe_weather_auto, true, 302, 317);
        AddCheck("Enable lightning", &gabe_weather_lightning, true, 590, 439);
        AddCheck("Snow on outdoor objects", &gabe_weather_propcover, true, 590, 465);
        AddLabel("Rain puddles", 14, 340, 260, 20);
        AddCheck("Accumulate standing water", &gabe_weather_puddles, true, 14, 362);
        AddSlider("Buildup / sec", &gabe_weather_puddle_rate, 0, 1000, 1000, true, 14, 386);
        AddSlider("Drying / sec", &gabe_weather_puddle_evap, 0, 1000, 1000, true, 14, 412);
        AddSlider("Water depth", &gabe_weather_puddle_depth, 2, 40, 10, true, 14, 438);
        AddButton("Clear puddles", "WeatherClearPuddles", 302, 342, 126);
        AddLabel("Weather audio", 302, 374, 260, 20);
        AddCheck("Weather ambience", &gabe_weather_audio, false, 302, 396);
        AddSlider("Weather volume", &gabe_weather_volume, 0, 100, 100, false, 302, 422);
        AddSlider("Indoor volume", &gabe_weather_indoor_volume, 0, 100, 100, false, 302, 448);
        AddLabel("Physical hail", 590, 315, 260, 20);
        AddCheck("Server hail collisions", &gabe_weather_hail_physics, true, 590, 337);
        AddSlider("Stones / sec", &gabe_weather_hail_rate, 1, 120, 1, true, 590, 361);
        AddSlider("Bounce", &gabe_weather_hail_bounce, 0, 85, 100, true, 590, 387);
        AddSlider("Impact force", &gabe_weather_hail_force, 0, 80, 10, true, 590, 413);
        AddLabel("V6 surface and cloud simulation",14,476,270,20);
        AddCheck("World-space clouds",&gabe_weather_cloud_render,true,14,498);
        AddCheck("Physical puddles / slush",&gabe_weather_surface_physics,true,302,498);
        AddCheck("Solid frozen water",&gabe_weather_ice_collision,true,590,498);
        AddCheck("Native VPhysics hail spheres",&gabe_weather_hail_vphysics,true,14,521);
        AddSlider("Cloud coverage",&gabe_weather_clouds,0,100,1,true,302,521);
        AddSlider("Cloud type", &gabe_weather_cloud_type, -1, 6, 1, true, 14, 547);
        AddSlider("Season", &gabe_weather_season, -1, 4, 1, true, 14, 573);
        AddLabel("-1 custom / 0 spring / 1 summer", 302, 547, 280, 24);
        AddLabel("2 autumn / 3 winter / 4 cycle", 302, 573, 280, 24);
        AddSlider("Summer/winter s", &gabe_weather_season_length, 60, 3600, 1, true, 590, 547);
        AddSlider("Spring/autumn s", &gabe_weather_season_shoulder_length, 60, 3600, 1, true, 590, 573);
        AddSlider("Custom temp (C)", &gabe_weather_season_temperature, -35, 48, 1, true, 590, 600);
        AddLabel("Cloud -1 auto, 0 cirrus, 1 cumulus", 14, 603, 280, 20);
        AddLabel("2 altocumulus, 3 stratocumulus", 302, 603, 280, 20);
        AddLabel("4 stratus, 5 nimbo, 6 cumulonimbus", 302, 623, 280, 20);
        m_pDepth = AddLabel("", 14, 642, 740, 22);
        m_pStatus = AddLabel("Server changes require host or RCON.", 14, 665, 740, 20);
        AddButton("Refresh", "SnowRefresh", 14, 690, 90);
        AddButton("Clear snow", "SnowClear", 110, 690, 100);
        AddButton("Weather report", "WeatherReport", 218, 690, 125);
        AddButton("Apply", "SnowApply", 690, 690, 80);
        AddButton("Close", "SnowClose", 778, 690, 80);
        LoadValues();
    }

    virtual ~CGabeSnowMenu()
    {
        if (s_pSnowMenu == this)s_pSnowMenu = NULL;
    }

    void Open()
    {
        LoadValues();
        int w, h; vgui::surface()->GetScreenSize(w, h);
        SetPos(MAX(0, (w - GetWide()) / 2), MAX(0, (h - GetTall()) / 2));
        SetVisible(true); MakePopup(); Activate();
        SetMouseInputEnabled(true); SetKeyBoardInputEnabled(true); MoveToFront();
    }

    virtual void OnThink()
    {
        BaseClass::OnThink();
        if (!IsVisible())return;
        char text[96];
        Q_snprintf(text, sizeof(text), "Snow depth: %.2f / %.1f units  |  Puddle saturation: %.0f%%",
            gabe_snow_depth.GetFloat(), gabe_snow_maxdepth.GetFloat(), 100 * gabe_weather_puddle_amount.GetFloat());
        m_pDepth->SetText(text);
        for (int i = 0; i < m_nSliders; ++i)
        {
            Q_snprintf(text, sizeof(text), m_sliders[i].scale >= 1000 ? "%.3f" : "%.2f",
                float(m_sliders[i].slider->GetValue()) / m_sliders[i].scale);
            if (m_sliders[i].var == &gabe_weather_cloud_type)
                Q_snprintf(text, sizeof(text), "%d", m_sliders[i].slider->GetValue());
            m_sliders[i].value->SetText(text);
        }
    }

    virtual void OnCommand(const char* cmd)
    {
        if (!Q_stricmp(cmd, "WeatherReport")) { Gabe_OpenWeatherReport(); return; }
        if (!Q_stricmp(cmd, "SnowApply"))
        {
            for (int i = 0; i < m_nSliders; ++i)
            {
                SliderRow& r = m_sliders[i]; int v = r.slider->GetValue();
                if (v != r.loaded) { SetSetting(r.var, float(v) / r.scale, r.server); r.loaded = v; }
            }
            for (int i = 0; i < m_nChecks; ++i)
            {
                CheckRow& r = m_checks[i]; bool v = r.check->IsSelected();
                if (v != r.loaded) { SetSetting(r.var, v ? 1.0f : 0.0f, r.server); r.loaded = v; }
            }
            m_pStatus->SetText("Local settings applied; server changes requested.");
            return;
        }
        if (!Q_stricmp(cmd, "SnowRefresh"))
        {
            LoadValues(); m_pStatus->SetText("Showing current client and server values."); return;
        }
        if (!Q_stricmp(cmd, "SnowClear"))
        {
            engine->ServerCmd("gabe_snow_clear", true);
            m_pStatus->SetText("Clear requested (host permission required)."); return;
        }
        if (!Q_stricmp(cmd, "WeatherClearPuddles"))
        {
            engine->ServerCmd("gabe_weather_puddle_clear", true);
            m_pStatus->SetText("Puddle clear requested (host permission required)."); return;
        }
        if (!Q_stricmp(cmd, "SnowClose")) { Close(); return; }
        int preset = -1;
        if (!Q_stricmp(cmd, "SnowLow"))preset = 0;
        else if (!Q_stricmp(cmd, "SnowMedium"))preset = 1;
        else if (!Q_stricmp(cmd, "SnowHigh"))preset = 2;
        else if (!Q_stricmp(cmd, "SnowUltra"))preset = 3;
        if (preset >= 0)
        {
            const int radii[] = { 512,768,960,1536 };
            const int scan[] = { 10,16,24,48 };
            for (int i = 0; i < m_nSliders; ++i)
            {
                SliderRow& r = m_sliders[i];
                if (r.var == &gabe_snow_cover_radius)r.slider->SetValue(radii[preset]);
                else if (r.var == &gabe_snow_scan_budget)r.slider->SetValue(scan[preset]);
                else if (r.var == &gabe_snow_detail)r.slider->SetValue(preset);
            }
            m_pStatus->SetText("Preset selected. Apply to use it.");
            return;
        }
        BaseClass::OnCommand(cmd);
    }
private:
    struct SliderRow
    {
        vgui::Slider* slider; vgui::Label* value;
        ConVar* var; float scale; bool server; int loaded;
    };
    struct CheckRow
    {
        vgui::CheckButton* check; ConVar* var; bool server; bool loaded;
    };
    SliderRow m_sliders[40]; CheckRow m_checks[20];
    int m_nSliders, m_nChecks;
    vgui::Label* m_pDepth, * m_pStatus;

    vgui::Label* AddLabel(const char* text, int x, int y, int w, int h)
    {
        vgui::Label* l = new vgui::Label(this, "SnowLabel", text);
        l->SetBounds(x, y, w, h); return l;
    }
    void AddButton(const char* text, const char* cmd, int x, int y, int w)
    {
        vgui::Button* button = new vgui::Button(this, "SnowButton", text, this, cmd);
        button->SetBounds(x, y, w, 26);
    }
    void AddSlider(const char* text, ConVar* var, int min, int max, float scale,
        bool server, int x, int y)
    {
        if (m_nSliders >= ARRAYSIZE(m_sliders))return;
        SliderRow& r = m_sliders[m_nSliders++];
        AddLabel(text, x, y, 122, 24);
        r.slider = new vgui::Slider(this, var->GetName());
        r.slider->SetRange(min, max);
        r.slider->SetBounds(x + 123, y + 2, 87, 20);
        r.value = AddLabel("", x + 212, y, 65, 24);
        r.var = var; r.scale = scale; r.server = server; r.loaded = 0;
    }
    void AddCheck(const char* text, ConVar* var, bool server, int x, int y)
    {
        if (m_nChecks >= ARRAYSIZE(m_checks))return;
        CheckRow& r = m_checks[m_nChecks++];
        r.check = new vgui::CheckButton(this, var->GetName(), text);
        r.check->SetBounds(x, y, 270, 22);
        r.var = var; r.server = server; r.loaded = false;
    }
    void LoadValues()
    {
        for (int i = 0; i < m_nSliders; ++i)
        {
            SliderRow& r = m_sliders[i]; r.slider->SetValue((int)floorf(r.var->GetFloat() * r.scale + 0.5f));
            r.loaded = r.slider->GetValue();
        }
        for (int i = 0; i < m_nChecks; ++i)
        {
            CheckRow& r = m_checks[i]; r.loaded = r.var->GetBool(); r.check->SetSelected(r.loaded);
        }
    }
    void SetSetting(ConVar* var, float value, bool server)
    {
        if (!server) { var->SetValue(value); return; }
        char cmd[128];
        Q_snprintf(cmd, sizeof(cmd), "gabe_snow_set %s %.4f", var->GetName(), value);
        engine->ServerCmd(cmd, true);
    }
};

CON_COMMAND(gabe_weather_cloud_debug,"Print cloud sky and material state.")
{
    IMaterial *mat=materials->FindMaterial("gabe/weather/cloud_bottom",TEXTURE_GROUP_CLIENT_EFFECTS);
    Msg("Cloud render %d | coverage %.1f%% | sky Z %.1f | deck Z %.1f | last sky age %.1f sec | material %s | last draw frame %d\n",
        gabe_weather_cloud_render.GetInt(),gabe_weather_clouds.GetFloat(),s_cloudSky,s_cloudDeck,
        gpGlobals->curtime-s_cloudLastSky,(!mat||mat->IsErrorMaterial())?"MISSING":"OK",s_lastDrawFrame);
}
static void Gabe_CloseSnowMenu()
{
    if (s_pSnowMenu && s_pSnowMenu->IsVisible())s_pSnowMenu->Close();
}

CON_COMMAND(gabe_snow_menu, "Open the Gabe-Mod snow settings panel.")
{
    if (!s_pSnowMenu)s_pSnowMenu = new CGabeSnowMenu();
    s_pSnowMenu->Open();
}

CON_COMMAND(gabe_weather_menu, "Open the Gabe-Mod dynamic weather settings panel.")
{
    if (!s_pSnowMenu)s_pSnowMenu = new CGabeSnowMenu();
    s_pSnowMenu->Open();
}
