// Gabe-Mod Dynamic Weather V4: snow deformation, replicated hail, and puddles.
#include "cbase.h"
#include "gabe_snow_shared.h"
#include "gabe_snow_math.h"
#include "c_baseplayer.h"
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
#include "tier0/memdbgon.h"

CLIENTEFFECT_REGISTER_BEGIN( PrecacheGabeSnowCover )
    CLIENTEFFECT_MATERIAL( "gabe/weather/snow_cover" )
    CLIENTEFFECT_MATERIAL( "gabe/weather/puddle_surface" )
CLIENTEFFECT_REGISTER_END()

static ConVar gabe_snow_cover( "gabe_snow_cover", "1", FCVAR_ARCHIVE,
    "Draw accumulated snow on outdoor world surfaces.", true, 0, true, 1 );
static ConVar gabe_snow_cover_radius( "gabe_snow_cover_radius", "960", FCVAR_ARCHIVE,
    "Radius of visible snow cover in world units.", true, 128, true, 1536 );
static ConVar gabe_snow_scan_budget( "gabe_snow_scan_budget", "24", FCVAR_ARCHIVE,
    "Maximum new snow cells sampled per rendered frame.", true, 1, true, 64 );

static ConVar gabe_snow_detail("gabe_snow_detail","2",FCVAR_ARCHIVE,
    "Deformation mesh detail: 0 low, 1 medium, 2 high, 3 ultra.",true,0,true,3);

class C_GabeSnowController : public C_BaseEntity
{
public:
    DECLARE_CLASS(C_GabeSnowController,C_BaseEntity);
    DECLARE_CLIENTCLASS();
    C_GabeSnowController() : m_flRefill(0),m_iPage(0)
    {
        for(int i=0;i<GABE_SNOW_PAGE_STAMPS;++i)
        {m_StampPos[i].Init();m_StampShape[i].Init();m_StampMeta[i].Init();}
    }
    virtual ~C_GabeSnowController();
    virtual void OnDataChanged(DataUpdateType_t update);
    virtual bool ShouldDraw() {return false;}
    Vector m_StampPos[GABE_SNOW_PAGE_STAMPS];
    Vector m_StampShape[GABE_SNOW_PAGE_STAMPS];
    Vector m_StampMeta[GABE_SNOW_PAGE_STAMPS];
    float m_flRefill;
    int m_iPage;
};
static CHandle<C_GabeSnowController> s_hSnowPages[GABE_SNOW_PAGES];
C_GabeSnowController::~C_GabeSnowController()
{
    for(int i=0;i<GABE_SNOW_PAGES;++i)
        if(s_hSnowPages[i].Get()==this)s_hSnowPages[i]=NULL;
}
void C_GabeSnowController::OnDataChanged(DataUpdateType_t update)
{
    BaseClass::OnDataChanged(update);
    if(m_iPage>=0&&m_iPage<GABE_SNOW_PAGES)s_hSnowPages[m_iPage]=this;
}
IMPLEMENT_CLIENTCLASS_DT(C_GabeSnowController,DT_GabeSnowController,CGabeSnowController)
    RecvPropArray3(RECVINFO_ARRAY(m_StampPos),RecvPropVector(RECVINFO(m_StampPos[0]))),
    RecvPropArray3(RECVINFO_ARRAY(m_StampShape),RecvPropVector(RECVINFO(m_StampShape[0]))),
    RecvPropArray3(RECVINFO_ARRAY(m_StampMeta),RecvPropVector(RECVINFO(m_StampMeta[0]))),
    RecvPropFloat(RECVINFO(m_flRefill)),
    RecvPropInt(RECVINFO(m_iPage)),
END_RECV_TABLE()

// A single replicated entity, with interpolated stone positions for smooth rendering.
class C_GabeHailController : public C_BaseEntity
{
public:
    DECLARE_CLASS(C_GabeHailController,C_BaseEntity);
    DECLARE_CLIENTCLASS();
    C_GabeHailController():m_received(0)
    {
        for(int i=0;i<GABE_HAIL_MAX;++i)
        {
            m_HailPos[i].Init();m_HailState[i].Init();
            m_from[i].Init();m_to[i].Init();m_serial[i]=0;
        }
    }
    virtual ~C_GabeHailController();
    virtual bool ShouldDraw(){return false;}
    virtual void OnDataChanged(DataUpdateType_t update);
    bool StoneAt(int i,Vector &p,float &radius) const
    {
        if(!m_serial[i]||m_HailState[i].x<=0)return false;
        float t=clamp((gpGlobals->curtime-m_received)/0.05f,0.0f,1.0f);
        p=m_from[i]+(m_to[i]-m_from[i])*t;
        radius=m_HailState[i].x;return true;
    }
    Vector m_HailPos[GABE_HAIL_MAX],m_HailState[GABE_HAIL_MAX];
private:
    Vector m_from[GABE_HAIL_MAX],m_to[GABE_HAIL_MAX];
    int m_serial[GABE_HAIL_MAX];
    float m_received;
};
static CHandle<C_GabeHailController> s_hHail;
C_GabeHailController::~C_GabeHailController()
{
    if(s_hHail.Get()==this)s_hHail=NULL;
}
void C_GabeHailController::OnDataChanged(DataUpdateType_t update)
{
    BaseClass::OnDataChanged(update);
    float t=clamp((gpGlobals->curtime-m_received)/0.05f,0.0f,1.0f);
    for(int i=0;i<GABE_HAIL_MAX;++i)
    {
        int serial=(m_HailState[i].x>0)?(int)m_HailState[i].y:0;
        if(serial!=0&&serial==m_serial[i])
            m_from[i]+=(m_to[i]-m_from[i])*t;
        else m_from[i]=m_HailPos[i];
        m_to[i]=m_HailPos[i];
        m_serial[i]=serial;
    }
    m_received=gpGlobals->curtime;s_hHail=this;
}
IMPLEMENT_CLIENTCLASS_DT(C_GabeHailController,DT_GabeHailController,CGabeHailController)
    RecvPropArray3(RECVINFO_ARRAY(m_HailPos),RecvPropVector(RECVINFO(m_HailPos[0]))),
    RecvPropArray3(RECVINFO_ARRAY(m_HailState),RecvPropVector(RECVINFO(m_HailState[0]))),
END_RECV_TABLE()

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
    };

    // Small, bounded ring cache. Negative grid coordinates wrap correctly.
    static SnowCell s_cells[CACHE_SIZE][CACHE_SIZE];
    static int s_lastScanFrame = -1;
    static int s_lastDrawFrame = -1;
    static int s_currentBand = 0;

    static int Wrap( int value )
    {
        int i = value % CACHE_SIZE;
        return i < 0 ? i + CACHE_SIZE : i;
    }

    static SnowCell &Cell( int x, int y )
    {
        return s_cells[Wrap(x)][Wrap(y)];
    }

    static bool Known( const SnowCell &cell, int x, int y, int band )
    {
        return cell.known && cell.x == x && cell.y == y && cell.band == band;
    }

    static void WorldTrace( const Vector &from, const Vector &to, unsigned int mask, trace_t &tr )
    {
        Ray_t ray;
        ray.Init( from, to );
        CTraceFilterWorldOnly filter;
        enginetrace->TraceRay( ray, mask, &filter, &tr );
    }

    // Sample only static BSP ground, not props, players or doors.
    // Require open sky from the hit surface, not just an air pocket.
    static bool SampleGround( float x, float y, float startZ, Vector &point, Vector &normal )
    {
        trace_t ground;
        WorldTrace( Vector(x,y,startZ), Vector(x,y,startZ-2048.0f),
            MASK_SOLID_BRUSHONLY | CONTENTS_WATER | CONTENTS_SLIME, ground );

        if ( ground.startsolid || ground.allsolid || ground.fraction >= 1.0f ||
            ground.plane.normal.z < 0.60f ||
            (ground.surface.flags & (SURF_SKY | SURF_SKY2D | SURF_NODRAW)) ||
            (ground.contents & (CONTENTS_WATER | CONTENTS_SLIME)) )
            return false;

        Vector above = ground.endpos + Vector(0,0,2.0f);
        if ( enginetrace->GetPointContents( above ) & (CONTENTS_WATER | CONTENTS_SLIME) )
            return false;

        trace_t sky;
        WorldTrace( above, above + Vector(0,0,MAX_TRACE_LENGTH),
            MASK_SOLID_BRUSHONLY, sky );
        if ( sky.startsolid || sky.allsolid || sky.fraction >= 1.0f ||
            !(sky.surface.flags & (SURF_SKY | SURF_SKY2D)) )
            return false;

        point = ground.endpos;
        normal = ground.plane.normal;
        return true;
    }

    static void SampleCell( SnowCell &cell, int x, int y, int band )
    {
        cell.x = x;
        cell.y = y;
        cell.band = band;
        cell.known = true;
        cell.valid = false;

        float bx = float(x) * CELL_SIZE;
        float by = float(y) * CELL_SIZE;
        const float probe = band * 128.0f + 96.0f;
        const float heights[] = { 0.0f, -128.0f, 128.0f, 384.0f };

        Vector center, normal;
        float usedZ = probe;
        bool found = false;
        for ( int k = 0; k < ARRAYSIZE( heights ); ++k )
        {
            usedZ = probe + heights[k];
            if ( SampleGround( bx + CELL_SIZE * 0.5f, by + CELL_SIZE * 0.5f,
                              usedZ, center, normal ) )
            {
                found = true;
                break;
            }
        }
        if ( !found )
            return;

        // Four corners plus the center keep a tile from bridging a cliff or
        // covering a wall. A tiny inset avoids ambiguous exact brush edges.
        const float inset = 0.08f;
        const float offsets[4][2] = {
            {inset,inset}, {CELL_SIZE-inset,inset},
            {CELL_SIZE-inset,CELL_SIZE-inset}, {inset,CELL_SIZE-inset}
        };

        for ( int i = 0; i < 4; ++i )
        {
            Vector n;
            float px = bx + offsets[i][0], py = by + offsets[i][1];
            // Project the center's plane to the corner and reject a large step.
            float expected = center.z -
                (normal.x * (px-center.x) + normal.y * (py-center.y)) / normal.z;
            // Start locally above the projected surface; a roof above must
            // still pass the exposure test.
            if ( !SampleGround( px, py, expected + 24.0f, cell.corner[i], n ) ||
                fabsf( cell.corner[i].z - expected ) > 6.0f )
                return;
            // Expand the sampled inset to the full grid edge to avoid seams.
            const float edgePX = bx + ((i == 1 || i == 2) ? CELL_SIZE : 0);
            const float edgePY = by + ((i == 2 || i == 3) ? CELL_SIZE : 0);
            cell.corner[i].z -= (n.x * (edgePX-px) + n.y * (edgePY-py)) / n.z;
            cell.corner[i].x = edgePX;
            cell.corner[i].y = edgePY;
        }
        Vector light=engine->GetLightForPoint(center+Vector(0,0,8),true);
        cell.light.Init(0.20f+0.80f*sqrtf(clamp(light.x,0.0f,1.0f)),
                        0.20f+0.80f*sqrtf(clamp(light.y,0.0f,1.0f)),
                        0.20f+0.80f*sqrtf(clamp(light.z,0.0f,1.0f)));
        cell.valid = true;
    }

    static float Drift( float x, float y )
    {
        // Continuous, world-space variation: neighboring cells agree at edges.
        return 0.88f + 0.12f * sinf( x * 0.012f + y * 0.008f )
                     + 0.08f * cosf( y * 0.019f - x * 0.006f );
    }

    static float EdgeThreshold( float x, float y )
    {
        return 0.06f + 0.48f * (0.5f + 0.5f * sinf( x * 0.039f + y * 0.023f ));
    }

    static bool HasCover( const SnowCell &c, float depth )
    {
        const float x = (c.x + 0.5f) * CELL_SIZE;
        const float y = (c.y + 0.5f) * CELL_SIZE;
        return c.valid && depth * Drift(x,y) > EdgeThreshold(x,y);
    }

    // Build a spatial index once per main render, so tessellated vertices
    // need to evaluate only nearby deformation stamps.
    struct Influence
    {
        Vector pos;
        float rx,ry,c,s,cut;
    };
    struct StampLink {int stamp,next;};
    static Influence s_stamps[GABE_SNOW_MAX_STAMPS];
    static int s_heads[CACHE_SIZE][CACHE_SIZE];
    static CUtlVector<StampLink> s_links;
    static bool s_indexReady=false;
    static int s_indexX=0,s_indexY=0,s_indexRange=0;

    static void BuildInfluences(int cx,int cy,int range)
    {
        memset(s_heads,0xff,sizeof(s_heads));
        s_links.RemoveAll();
        s_indexReady=true;
        s_indexX=cx;s_indexY=cy;s_indexRange=range;
        for(int page=0;page<GABE_SNOW_PAGES;++page)
        {
        C_GabeSnowController *server=s_hSnowPages[page].Get();
        if(!server)continue;
        for(int i=0;i<GABE_SNOW_PAGE_STAMPS;++i)
        {
            const int stamp=page*GABE_SNOW_PAGE_STAMPS+i;
            const Vector &shape=server->m_StampShape[i], &meta=server->m_StampMeta[i];
            float cut=GabeSnowMath::RemainingCut(meta.x,server->m_flRefill,meta.y);
            if(cut<=0.03f||shape.x<=0||shape.y<=0)continue;
            Influence &inf=s_stamps[stamp];
            inf.pos=server->m_StampPos[i];inf.rx=clamp(shape.x,1.0f,64.0f);
            inf.ry=clamp(shape.y,1.0f,64.0f);
            inf.c=cosf(shape.z);inf.s=sinf(shape.z);inf.cut=clamp(cut,0.0f,64.0f);
            float r=MAX(inf.rx,inf.ry)+1.0f;
            int x0=MAX(cx-range,(int)floorf((inf.pos.x-r)/CELL_SIZE));
            int x1=MIN(cx+range,(int)floorf((inf.pos.x+r)/CELL_SIZE));
            int y0=MAX(cy-range,(int)floorf((inf.pos.y-r)/CELL_SIZE));
            int y1=MIN(cy+range,(int)floorf((inf.pos.y+r)/CELL_SIZE));
            for(int y=y0;y<=y1;++y)
            for(int x=x0;x<=x1;++x)
            {
                int &head=s_heads[Wrap(x)][Wrap(y)];
                StampLink link;link.stamp=stamp;link.next=head;
                head=s_links.AddToTail(link);
            }
        }
        }
    }
    static int StampHead(int x,int y)
    {
        if(!s_indexReady||abs(x-s_indexX)>s_indexRange||abs(y-s_indexY)>s_indexRange)return -1;
        return s_heads[Wrap(x)][Wrap(y)];
    }

    static float Pristine(const Vector &p,float depth)
    {return MAX(0.0f,depth*Drift(p.x,p.y)-EdgeThreshold(p.x,p.y));}

    static float CutAt(int head,const Vector &ground)
    {
        float result=0;
        for(int node=head;node!=-1;node=s_links[node].next)
        {
            const Influence &inf=s_stamps[s_links[node].stamp];
            // Prevent a footprint on a roof from deforming the floor below.
            if(fabsf(inf.pos.z-ground.z)>MAX(5.0f,0.33f*MAX(inf.rx,inf.ry)))continue;
            float dx=ground.x-inf.pos.x,dy=ground.y-inf.pos.y;
            float u=(dx*inf.c+dy*inf.s)/inf.rx;
            float v=(-dx*inf.s+dy*inf.c)/inf.ry;
            float w=GabeSnowMath::Weight(u,v);
            if(w<=0.0f)continue;
            result=MAX(result,inf.cut*w);
        }
        return result;
    }

    static Vector GroundAt(const SnowCell &cell,float u,float v)
    {
        const Vector a=cell.corner[0]+(cell.corner[1]-cell.corner[0])*u;
        const Vector b=cell.corner[3]+(cell.corner[2]-cell.corner[3])*u;
        return a+(b-a)*v;
    }

    struct SnowVertex { Vector p; unsigned char r,g,b; };
    static unsigned char Tint(float base,float light,float shade)
    {return (unsigned char)clamp((int)(base*light*shade),0,255);}

    static SnowVertex TopAt(const SnowCell &cell,const Vector &ground,float depth,int head)
    {
        float natural=Pristine(ground,depth);
        float cut=MIN(natural,CutAt(head,ground));
        float compression=clamp(cut/MAX(0.15f,natural),0.0f,1.0f);
        SnowVertex out;
        out.p=ground+Vector(0,0,MAX(0.03f,GabeSnowMath::SurfaceDepth(natural,cut))+0.10f);
        // Darker compressed snow remains visible even on a thin coat.
        float shade=1.0f-0.42f*compression;
        out.r=Tint(240,cell.light.x,shade);
        out.g=Tint(244,cell.light.y,shade);
        out.b=Tint(250,cell.light.z,shade);
        return out;
    }

    static SnowVertex BottomAt(const SnowCell &cell,const Vector &p)
    {
        SnowVertex out;out.p=p+Vector(0,0,0.10f);
        out.r=Tint(186,cell.light.x,1);
        out.g=Tint(200,cell.light.y,1);
        out.b=Tint(216,cell.light.z,1);
        return out;
    }

    struct SnowFace { SnowVertex p[4]; };
    class CSnowBatch
    {
    public:
        CSnowBatch(IMatRenderContext *context,IMaterial *material)
            : m_context(context),m_material(material),m_count(0) {}
        void Add(const SnowVertex &a,const SnowVertex &b,
                 const SnowVertex &c,const SnowVertex &d)
        {
            SnowFace &f=m_faces[m_count++];
            f.p[0]=a;f.p[1]=b;f.p[2]=c;f.p[3]=d;
            if(m_count==BATCH_SIZE)Flush();
        }
        void Flush()
        {
            if(!m_count)return;
            IMesh *mesh=m_context->GetDynamicMesh(true,NULL,NULL,m_material);
            if(mesh)
            {
                CMeshBuilder mb;
                mb.Begin(mesh,MATERIAL_QUADS,m_count);
                for(int f=0;f<m_count;++f)
                for(int i=0;i<4;++i)
                {
                    const SnowVertex &v=m_faces[f].p[i];
                    mb.Position3fv(v.p.Base());
                    mb.Color4ub(v.r,v.g,v.b,255);
                    mb.TexCoord2f(0,(v.p.x+v.p.z*0.15f)/96.0f,
                                   (v.p.y+v.p.z*0.25f)/96.0f);
                    mb.AdvanceVertex();
                }
                mb.End(false,true);
            }
            m_count=0;
        }
    private:
        IMatRenderContext *m_context;
        IMaterial *m_material;
        int m_count;
        SnowFace m_faces[BATCH_SIZE];
    };

    struct WeatherVertex
    {
        Vector p;
        unsigned char r,g,b,a;
        WeatherVertex(){}
        WeatherVertex(const Vector &pos,int red,int green,int blue,int alpha)
            :p(pos),r((unsigned char)red),g((unsigned char)green),
             b((unsigned char)blue),a((unsigned char)alpha){}
    };
    class CWeatherBatch
    {
    public:
        CWeatherBatch(IMatRenderContext *context,IMaterial *mat)
            :m_context(context),m_mat(mat),m_count(0){}
        void Tri(const WeatherVertex &a,const WeatherVertex &b,const WeatherVertex &c)
        {
            m_verts[m_count*3]=a;m_verts[m_count*3+1]=b;m_verts[m_count*3+2]=c;
            if(++m_count==BATCH_SIZE)Flush();
        }
        void Flush()
        {
            if(!m_count)return;
            IMesh *mesh=m_context->GetDynamicMesh(true,NULL,NULL,m_mat);
            if(mesh)
            {
                CMeshBuilder mb;mb.Begin(mesh,MATERIAL_TRIANGLES,m_count);
                for(int i=0;i<m_count*3;++i)
                {
                    const WeatherVertex &v=m_verts[i];
                    mb.Position3fv(v.p.Base());
                    mb.Color4ub(v.r,v.g,v.b,v.a);
                    mb.TexCoord2f(0,v.p.x/96.0f,v.p.y/96.0f);
                    mb.AdvanceVertex();
                }
                mb.End(false,true);
            }
            m_count=0;
        }
    private:
        IMatRenderContext *m_context;
        IMaterial *m_mat;
        int m_count;
        WeatherVertex m_verts[BATCH_SIZE*3];
    };

    static void DrawPhysicalHail(const Vector &eye)
    {
        if(!gabe_weather_hail_physics.GetBool()||!s_hHail.Get())return;
        IMaterial *mat=materials->FindMaterial("gabe/weather/snow_cover",TEXTURE_GROUP_CLIENT_EFFECTS);
        if(!mat||mat->IsErrorMaterial())return;
        CMatRenderContextPtr context(materials);
        context->Bind(mat);context->MatrixMode(MATERIAL_MODEL);
        context->PushMatrix();context->LoadIdentity();
        CWeatherBatch batch(context,mat);
        for(int i=0;i<GABE_HAIL_MAX;++i)
        {
            Vector p;float r;
            if(!s_hHail->StoneAt(i,p,r)||(p-eye).LengthSqr()>2048.0f*2048.0f)continue;
            Vector v[6]={p+Vector(r,0,0),p+Vector(0,r,0),p+Vector(-r,0,0),
                p+Vector(0,-r,0),p+Vector(0,0,r),p+Vector(0,0,-r)};
            for(int j=0;j<4;++j)
            {
                int next=(j+1)%4,shade=194+j*12;
                batch.Tri(WeatherVertex(v[4],250,253,255,255),
                    WeatherVertex(v[j],shade,shade+8,shade+15,255),
                    WeatherVertex(v[next],shade,shade+8,shade+15,255));
                batch.Tri(WeatherVertex(v[5],125,150,176,255),
                    WeatherVertex(v[next],shade,shade+8,shade+15,255),
                    WeatherVertex(v[j],shade,shade+8,shade+15,255));
            }
        }
        batch.Flush();context->PopMatrix();context->MatrixMode(MATERIAL_VIEW);
    }

    // The server replicates saturation, while clients derive the same patch
    // locations from coordinates. Sample cached, exposed BSP ground only.
    enum { RAIN_IMPACTS=96, PUDDLE_SECTORS=16 };
    struct RainImpact { Vector pos; float time; bool active; };
    static RainImpact s_rainImpacts[RAIN_IMPACTS];
    static int s_nextImpact=0;
    static float s_nextImpactTime=0;

    static float PuddleHash(int x,int y,unsigned int salt)
    {
        unsigned int n=(unsigned int)x*73856093u ^ (unsigned int)y*19349663u ^ salt;
        n^=n>>16; n*=0x7feb352du; n^=n>>15; n*=0x846ca68bu; n^=n>>16;
        return float(n&65535u)/65535.0f;
    }
    static bool PuddleGround(float x,float y,int band,Vector &out)
    {
        int ix=(int)floorf(x/CELL_SIZE),iy=(int)floorf(y/CELL_SIZE);
        const SnowCell &c=Cell(ix,iy);
        if(!Known(c,ix,iy,band)||!c.valid)return false;
        float lo=c.corner[0].z,hi=lo;
        for(int i=1;i<4;++i){lo=MIN(lo,c.corner[i].z);hi=MAX(hi,c.corner[i].z);}
        if(hi-lo>5.0f)return false;
        if(gabe_snow_cover.GetBool()&&gabe_snow_depth.GetFloat()>0.5f&&
           HasCover(c,gabe_snow_depth.GetFloat()))return false;
        out=GroundAt(c,x/CELL_SIZE-ix,y/CELL_SIZE-iy);
        return true;
    }
    static bool WetPoint(float x,float y,float plane,int band,float depth)
    {
        Vector g;
        if(!PuddleGround(x,y,band,g))return false;
        float water=plane-g.z;
        return water>=0.05f&&water<=depth+0.25f;
    }
    static bool WetSegment(const Vector &center,const Vector &edge,int band,float depth)
    {
        Vector mid=center+(edge-center)*0.5f;
        return WetPoint(edge.x,edge.y,edge.z,band,depth)&&
               WetPoint(mid.x,mid.y,mid.z,band,depth);
    }
    static void DrawPuddles(const Vector &eye,int band,float radius,float amount)
    {
        IMaterial *mat=materials->FindMaterial("gabe/weather/puddle_surface",TEXTURE_GROUP_CLIENT_EFFECTS);
        if(!mat||mat->IsErrorMaterial())return;
        CMatRenderContextPtr context(materials);
        context->Bind(mat);context->MatrixMode(MATERIAL_MODEL);
        context->PushMatrix();context->LoadIdentity();
        CWeatherBatch batch(context,mat);
        const float spacing=96.0f,maxDepth=gabe_weather_puddle_depth.GetFloat();
        int cx=(int)floorf(eye.x/spacing),cy=(int)floorf(eye.y/spacing);
        int range=MIN(17,(int)ceilf(radius/spacing));
        for(int dy=-range;dy<=range;++dy)
        for(int dx=-range;dx<=range;++dx)
        {
            int x=cx+dx,y=cy+dy;
            float seed=PuddleHash(x,y,124u);
            if(seed>0.15f+amount*0.68f)continue;
            float px=(x+0.5f)*spacing+(PuddleHash(x,y,17u)-0.5f)*24;
            float py=(y+0.5f)*spacing+(PuddleHash(x,y,69u)-0.5f)*24;
            Vector g;
            if(!PuddleGround(px,py,band,g)||(g-eye).LengthSqr()>radius*radius)continue;
            float r=(23+PuddleHash(x,y,99u)*16)*sqrtf(amount);
            float aspect=0.62f+0.38f*PuddleHash(x,y,358u);
            float theta=PuddleHash(x,y,555u)*2*M_PI;
            float c=cosf(theta),sn=sinf(theta);
            Vector center=g+Vector(0,0,0.12f+amount*maxDepth*0.65f);
            Vector ring[PUDDLE_SECTORS];float innerRadius=r;
            const int alpha=(int)(80+85*amount);
            for(int k=0;k<PUDDLE_SECTORS;++k)
            {
                float angle=float(k)*2*M_PI/PUDDLE_SECTORS;
                float irregular=0.78f+0.22f*PuddleHash(x,y,900u+k);
                float u=cosf(angle)*r*irregular,v=sinf(angle)*r*aspect*irregular;
                Vector offset(c*u-sn*v,sn*u+c*v,0);
                float lo=0,hi=1;
                if(WetSegment(center,center+offset,band,maxDepth))lo=1;
                else for(int j=0;j<4;++j)
                {
                    float t=(lo+hi)*0.5f;
                    if(WetSegment(center,center+offset*t,band,maxDepth))lo=t;else hi=t;
                }
                ring[k]=center+offset*lo;
                innerRadius=MIN(innerRadius,offset.Length()*lo);
            }
            // A triangle fan makes a level water surface, clipped at steps.
            bool allSectors=true;
            WeatherVertex middle(center,91,117,137,alpha);
            for(int k=0;k<PUDDLE_SECTORS;++k)
            {
                const Vector &a=ring[k],&b=ring[(k+1)%PUDDLE_SECTORS];
                if(!WetPoint((a.x+b.x)*0.5f,(a.y+b.y)*0.5f,center.z,band,maxDepth))
                {allSectors=false;continue;}
                // The feathered outer ring avoids hard, grid-shaped borders.
                Vector ai=center+(a-center)*0.76f,bi=center+(b-center)*0.76f;
                WeatherVertex va(ai,113,140,157,alpha),vb(bi,113,140,157,alpha);
                WeatherVertex ea(a,105,130,146,0),eb(b,105,130,146,0);
                batch.Tri(middle,va,vb);batch.Tri(va,ea,eb);batch.Tri(va,eb,vb);
            }
            // Real local rain contacts create expanding, fading ripple rings.
            if(!allSectors||innerRadius<3)continue;
            int drawn=0;
            for(int i=0;i<RAIN_IMPACTS&&drawn<3;++i)
            {
                const RainImpact &hit=s_rainImpacts[i];
                float age=gpGlobals->curtime-hit.time;
                if(!hit.active||age<0||age>0.65f||fabsf(hit.pos.z-g.z)>maxDepth+1)continue;
                Vector rp(hit.pos.x,hit.pos.y,center.z+0.04f);
                float rr=1.1f+age*13.0f;
                if((rp-center).Length()+rr+0.7f>innerRadius*0.93f)continue;
                int opacity=(int)(145*(1-age/0.65f));
                for(int k=0;k<12;++k)
                {
                    float a=k*2*M_PI/12,b=(k+1)*2*M_PI/12;
                    Vector a1=rp+Vector(cosf(a)*rr,sinf(a)*rr,0);
                    Vector b1=rp+Vector(cosf(b)*rr,sinf(b)*rr,0);
                    Vector a2=rp+Vector(cosf(a)*(rr+0.55f),sinf(a)*(rr+0.55f),0);
                    Vector b2=rp+Vector(cosf(b)*(rr+0.55f),sinf(b)*(rr+0.55f),0);
                    WeatherVertex av(a1,202,226,239,opacity),bv(b1,202,226,239,opacity),
                        ao(a2,202,226,239,0),bo(b2,202,226,239,0);
                    batch.Tri(av,ao,bo);batch.Tri(av,bo,bv);
                }
                ++drawn;
            }
        }
        batch.Flush();context->PopMatrix();context->MatrixMode(MATERIAL_VIEW);
    }

    static int Subdivisions(int head,int dx,int dy)
    {
        if(head<0)return 1;
        const int d2=dx*dx+dy*dy,detail=gabe_snow_detail.GetInt();
        if(detail==0)return 4;
        if(detail==1)return d2<=12*12?8:4;
        if(detail==2)return d2<=10*10?16:(d2<=22*22?8:4);
        return d2<=18*18?16:8;
    }

    static void DrawCell(CSnowBatch &batch,const SnowCell &cell,float depth,int n,int head)
    {
        // Reuse vertex samples across quads (at most 17 x 17).
        SnowVertex grid[17][17];
        for(int v=0;v<=n;++v)
        for(int u=0;u<=n;++u)
            grid[v][u]=TopAt(cell,GroundAt(cell,float(u)/n,float(v)/n),depth,head);
        for(int v=0;v<n;++v)
        for(int u=0;u<n;++u)
            batch.Add(grid[v][u],grid[v][u+1],grid[v+1][u+1],grid[v+1][u]);
    }

    static void ScanOne( int cx, int cy, int dx, int dy, int band, int range, int &budget )
    {
        if ( budget <= 0 || dx*dx + dy*dy > range*range )
            return;
        int x = cx+dx, y = cy+dy;
        SnowCell &cell = Cell(x,y);
        if ( Known(cell,x,y,band) )
            return;
        SampleCell(cell,x,y,band);
        --budget;
    }

    static void Scan( int cx, int cy, int band, int range )
    {
        // Populate closest tiles first, examining only the perimeter of each ring.
        int budget = gabe_snow_scan_budget.GetInt();
        ScanOne(cx,cy,0,0,band,range,budget);
        for ( int ring = 1; ring <= range && budget > 0; ++ring )
        {
            for ( int dx = -ring; dx <= ring && budget > 0; ++dx )
            {
                ScanOne(cx,cy,dx,-ring,band,range,budget);
                ScanOne(cx,cy,dx, ring,band,range,budget);
            }
            for ( int dy = -ring+1; dy < ring && budget > 0; ++dy )
            {
                ScanOne(cx,cy,-ring,dy,band,range,budget);
                ScanOne(cx,cy, ring,dy,band,range,budget);
            }
        }
    }
}

void Gabe_RainImpact(const Vector &pos)
{
    if(!gabe_weather_puddles.GetBool()||gabe_weather_puddle_amount.GetFloat()<0.02f)return;
    C_BasePlayer *player=C_BasePlayer::GetLocalPlayer();
    if(!player||(pos-player->EyePosition()).LengthSqr()>640.0f*640.0f)return;
    float now=gpGlobals->curtime;
    if(now<s_nextImpactTime)return;
    s_nextImpactTime=now+0.018f;
    RainImpact &hit=s_rainImpacts[s_nextImpact++%RAIN_IMPACTS];
    hit.pos=pos;hit.time=now;hit.active=true;
}

void Gabe_ResetSnowAccumulation()
{
    s_nextImpact=0;s_nextImpactTime=0;
    for(int i=0;i<RAIN_IMPACTS;++i)s_rainImpacts[i].active=false;
    // Do not memset Vector objects. Only the flags are needed for invalidation.
    for ( int y = 0; y < CACHE_SIZE; ++y )
        for ( int x = 0; x < CACHE_SIZE; ++x )
        {
            s_cells[x][y].known = false;
            s_cells[x][y].valid = false;
        }
    s_lastScanFrame = -1;
    s_lastDrawFrame = -1;
    s_indexReady=false;
    s_links.RemoveAll();
    Gabe_CloseSnowMenu();
}

void Gabe_DrawSnowAccumulation()
{
    if ( !C_BasePlayer::GetLocalPlayer() ||
        CurrentViewID() != VIEW_MAIN ||
        (view->GetDrawFlags() & (DF_RENDER_REFLECTION | DF_RENDER_REFRACTION)) )
        return;

    const float depth = clamp( gabe_snow_depth.GetFloat(), 0.0f, 48.0f );
    const bool drawSnow=gabe_snow_cover.GetBool()&&depth>0.04f;
    const float water=clamp(gabe_weather_puddle_amount.GetFloat(),0.0f,1.0f);
    const bool drawWater=gabe_weather_puddles.GetBool()&&water>0.02f;

    // Do not draw the layer twice in one main view frame.
    if ( s_lastDrawFrame == gpGlobals->framecount )
        return;
    s_lastDrawFrame = gpGlobals->framecount;

    const Vector &eye = CurrentViewOrigin();
    DrawPhysicalHail(eye);
    if(!drawSnow&&!drawWater)return;
    const int cx = (int)floorf( eye.x / CELL_SIZE );
    const int cy = (int)floorf( eye.y / CELL_SIZE );
    const int band = (int)floorf( eye.z / 128.0f );
    s_currentBand = band;
    const int range = MIN( MAX_RANGE, gabe_snow_cover_radius.GetInt() / CELL_SIZE );

    if ( s_lastScanFrame != gpGlobals->framecount )
    {
        Scan(cx,cy,band,range);
        s_lastScanFrame = gpGlobals->framecount;
    }

    if(drawWater)DrawPuddles(eye,band,float(range*CELL_SIZE),water);
    if(!drawSnow)return;
    BuildInfluences(cx,cy,range);
    IMaterial *mat = materials->FindMaterial( "gabe/weather/snow_cover", TEXTURE_GROUP_CLIENT_EFFECTS );
    if ( !mat || mat->IsErrorMaterial() )
        return;

    CMatRenderContextPtr context( materials );
    context->Bind( mat );
    // Explicit identity model matrix; all our vertices are in world space.
    context->MatrixMode( MATERIAL_MODEL );
    context->PushMatrix();
    context->LoadIdentity();

    CSnowBatch batch( context, mat );
    const int edgeX[4] = {0,1,0,-1};
    const int edgeY[4] = {-1,0,1,0};

    for ( int dy = -range; dy <= range; ++dy )
    {
        for ( int dx = -range; dx <= range; ++dx )
        {
            if ( dx*dx + dy*dy > range*range )
                continue;
            int x = cx+dx, y = cy+dy;
            const SnowCell &cell = Cell(x,y);
            if ( !Known(cell,x,y,band) || !HasCover(cell,depth) )
                continue;

            int head=StampHead(x,y);
            int n=Subdivisions(head,dx,dy);
            DrawCell(batch,cell,depth,n,head);

            // Raised outskirts, including deformed edge profiles.
            for(int i=0;i<4;++i)
            {
                int nx=x+edgeX[i],ny=y+edgeY[i];
                const SnowCell &neighbor=Cell(nx,ny);
                if(Known(neighbor,nx,ny,band)&&HasCover(neighbor,depth))
                {
                    int j=(i+1)%4,ni=(i+3)%4,nj=(i+2)%4;
                    if(fabsf(cell.corner[i].z-neighbor.corner[ni].z)<2.0f&&
                       fabsf(cell.corner[j].z-neighbor.corner[nj].z)<2.0f)continue;
                }
                int next=(i+1)%4;
                Vector delta=cell.corner[next]-cell.corner[i];
                for(int j=0;j<n;++j)
                {
                    Vector a=cell.corner[i]+delta*(float(j)/n);
                    Vector b=cell.corner[i]+delta*(float(j+1)/n);
                    batch.Add(BottomAt(cell,a),BottomAt(cell,b),
                        TopAt(cell,b,depth,head),TopAt(cell,a,depth,head));
                }
            }
        }
    }
    batch.Flush();
    context->PopMatrix();
    context->MatrixMode( MATERIAL_VIEW );
}

// Called by global snow particles only, after their position was advanced.
// This is visual contact, not a physics collision. Unknown tiles fall back
// to the stock precipitation collision code.
bool Gabe_SnowHitsCover( const Vector &oldPos, const Vector &newPos )
{
    const float depth = gabe_snow_depth.GetFloat();
    if ( !gabe_snow_cover.GetBool() || depth <= 0.04f || newPos.z > oldPos.z )
        return false;

    int x = (int)floorf( newPos.x / CELL_SIZE );
    int y = (int)floorf( newPos.y / CELL_SIZE );
    const SnowCell &cell = Cell(x,y);
    if ( !Known(cell,x,y,s_currentBand) || !HasCover(cell,depth) )
        return false;

    float u = clamp( newPos.x / CELL_SIZE - x, 0.0f, 1.0f );
    float v = clamp( newPos.y / CELL_SIZE - y, 0.0f, 1.0f );
    float a = Lerp(u,cell.corner[0].z,cell.corner[1].z);
    float b = Lerp(u,cell.corner[3].z,cell.corner[2].z);
    Vector ground(newPos.x,newPos.y,Lerp(v,a,b));
    float surface = TopAt(cell,ground,depth,StampHead(x,y)).p.z;
    return oldPos.z >= surface && newPos.z <= surface;
}

// Native Source VGUI settings panel. No dependency on a specific spawnmenu
// layout or custom resource file; the host can open it from any map.
extern ConVar gabe_weather_audio, gabe_weather_volume, gabe_weather_indoor_volume;
class CGabeSnowMenu;
static CGabeSnowMenu *s_pSnowMenu=NULL;

class CGabeSnowMenu : public vgui::Frame
{
    DECLARE_CLASS_SIMPLE(CGabeSnowMenu,vgui::Frame);
public:
    CGabeSnowMenu():BaseClass(NULL,"GabeSnowSettings"),m_nSliders(0),m_nChecks(0)
    {
        SetParent(enginevgui->GetPanel(PANEL_CLIENTDLL));
        SetTitle("Gabe-Mod | Dynamic Weather",true);
        SetSize(870,574);
        SetSizeable(false);
        SetDeleteSelfOnClose(false);
        SetMoveable(true);
        SetCloseButtonVisible(true);
        SetVisible(false);

        AddLabel("Server weather",14,32,260,20);
        AddCheck("Legacy snowfall",&gabe_snow,true,14,54);
        AddSlider("Intensity",&gabe_snow_intensity,0,30,10,true,14,78);
        AddSlider("Snowfall speed",&gabe_snow_fallspeed,10,300,1,true,14,104);
        AddSlider("Maximum depth",&gabe_snow_maxdepth,0,48,1,true,14,130);
        AddSlider("Accumulation / sec",&gabe_snow_rate,0,100,10,true,14,156);
        AddSlider("Temperature (C)",&gabe_snow_temperature,-50,50,1,true,14,182);
        AddSlider("Melting / sec",&gabe_snow_meltrate,0,100,10,true,14,208);
        AddSlider("Track refill / sec",&gabe_snow_refill,0,100,10,true,14,234);
        AddSlider("Wind speed",&gabe_snow_windspeed,0,150,1,true,14,260);
        AddSlider("Wind direction",&gabe_snow_winddir,0,360,1,true,14,286);
        AddCheck("Melt when snowfall stops",&gabe_snow_melt_when_off,true,14,314);

        AddLabel("Interaction",302,32,260,20);
        AddCheck("Player and NPC footprints",&gabe_snow_tracks,true,302,54);
        AddCheck("Physics collision deformation",&gabe_snow_physics,true,302,78);
        AddCheck("Snow crunch sounds",&gabe_snow_footsteps,true,302,102);
        AddLabel("Client graphics",302,133,260,20);
        AddCheck("Draw accumulated snow",&gabe_snow_cover,false,302,156);
        AddSlider("Coverage radius",&gabe_snow_cover_radius,128,1536,1,false,302,182);
        AddSlider("Scan budget",&gabe_snow_scan_budget,1,64,1,false,302,208);
        AddSlider("Mesh detail (0 - 3)",&gabe_snow_detail,0,3,1,false,302,234);
        AddLabel("Graphics presets",302,270,260,18);
        AddButton("Low","SnowLow",302,291,60);
        AddButton("Medium","SnowMedium",365,291,63);
        AddButton("High","SnowHigh",431,291,60);
        AddButton("Ultra","SnowUltra",494,291,60);

        AddLabel("Weather and wind",590,32,260,20);
        AddSlider("Mode (-1 to 3)",&gabe_weather_mode,-1,3,1,true,590,54);
        AddLabel("-1 legacy / 0 clear / 1 rain",590,80,270,20);
        AddLabel("2 snow / 3 hail",590,100,270,20);
        AddSlider("Rain/hail density",&gabe_weather_intensity,0,30,10,true,590,124);
        AddSlider("Rain speed",&gabe_weather_rain_speed,100,1500,1,true,590,150);
        AddSlider("Hail speed",&gabe_weather_hail_speed,200,1500,1,true,590,176);
        AddSlider("Hail size",&gabe_weather_hail_size,5,60,10,true,590,202);
        AddSlider("Gust strength",&gabe_weather_gust,0,150,1,true,590,228);
        AddSlider("Gust period (s)",&gabe_weather_gust_period,1,60,1,true,590,254);
        AddCheck("Wind pushes physics props",&gabe_weather_wind_physics,true,590,282);
        AddLabel("Rain puddles",14,340,260,20);
        AddCheck("Accumulate standing water",&gabe_weather_puddles,true,14,362);
        AddSlider("Buildup / sec",&gabe_weather_puddle_rate,0,1000,1000,true,14,386);
        AddSlider("Drying / sec",&gabe_weather_puddle_evap,0,1000,1000,true,14,412);
        AddSlider("Water depth",&gabe_weather_puddle_depth,2,40,10,true,14,438);
        AddButton("Clear puddles","WeatherClearPuddles",302,342,126);
        AddLabel("Weather audio",302,374,260,20);
        AddCheck("Weather ambience",&gabe_weather_audio,false,302,396);
        AddSlider("Weather volume",&gabe_weather_volume,0,100,100,false,302,422);
        AddSlider("Indoor volume",&gabe_weather_indoor_volume,0,100,100,false,302,448);
        AddLabel("Physical hail",590,315,260,20);
        AddCheck("Server hail collisions",&gabe_weather_hail_physics,true,590,337);
        AddSlider("Stones / sec",&gabe_weather_hail_rate,1,120,1,true,590,361);
        AddSlider("Bounce",&gabe_weather_hail_bounce,0,85,100,true,590,387);
        AddSlider("Impact force",&gabe_weather_hail_force,0,80,10,true,590,413);
        m_pDepth=AddLabel("",14,480,740,22);
        m_pStatus=AddLabel("Server changes require host or RCON.",14,503,740,20);
        AddButton("Refresh","SnowRefresh",14,536,90);
        AddButton("Clear snow","SnowClear",110,536,100);
        AddButton("Apply","SnowApply",690,536,80);
        AddButton("Close","SnowClose",778,536,80);
        LoadValues();
    }

    virtual ~CGabeSnowMenu()
    { if(s_pSnowMenu==this)s_pSnowMenu=NULL; }

    void Open()
    {
        LoadValues();
        int w,h;vgui::surface()->GetScreenSize(w,h);
        SetPos(MAX(0,(w-GetWide())/2),MAX(0,(h-GetTall())/2));
        SetVisible(true);MakePopup();Activate();
        SetMouseInputEnabled(true);SetKeyBoardInputEnabled(true);MoveToFront();
    }

    virtual void OnThink()
    {
        BaseClass::OnThink();
        if(!IsVisible())return;
        char text[96];
        Q_snprintf(text,sizeof(text),"Snow depth: %.2f / %.1f units  |  Puddle saturation: %.0f%%",
            gabe_snow_depth.GetFloat(),gabe_snow_maxdepth.GetFloat(),100*gabe_weather_puddle_amount.GetFloat());
        m_pDepth->SetText(text);
        for(int i=0;i<m_nSliders;++i)
        {
            Q_snprintf(text,sizeof(text),m_sliders[i].scale>=1000?"%.3f":"%.2f",
                float(m_sliders[i].slider->GetValue())/m_sliders[i].scale);
            m_sliders[i].value->SetText(text);
        }
    }

    virtual void OnCommand(const char *cmd)
    {
        if(!Q_stricmp(cmd,"SnowApply"))
        {
            for(int i=0;i<m_nSliders;++i)
            {
                SliderRow &r=m_sliders[i];int v=r.slider->GetValue();
                if(v!=r.loaded) {SetSetting(r.var,float(v)/r.scale,r.server);r.loaded=v;}
            }
            for(int i=0;i<m_nChecks;++i)
            {
                CheckRow &r=m_checks[i];bool v=r.check->IsSelected();
                if(v!=r.loaded){SetSetting(r.var,v?1.0f:0.0f,r.server);r.loaded=v;}
            }
            m_pStatus->SetText("Local settings applied; server changes requested.");
            return;
        }
        if(!Q_stricmp(cmd,"SnowRefresh"))
        {LoadValues();m_pStatus->SetText("Showing current client and server values.");return;}
        if(!Q_stricmp(cmd,"SnowClear"))
        {
            engine->ServerCmd("gabe_snow_clear",true);
            m_pStatus->SetText("Clear requested (host permission required).");return;
        }
        if(!Q_stricmp(cmd,"WeatherClearPuddles"))
        {
            engine->ServerCmd("gabe_weather_puddle_clear",true);
            m_pStatus->SetText("Puddle clear requested (host permission required).");return;
        }
        if(!Q_stricmp(cmd,"SnowClose")){Close();return;}
        int preset=-1;
        if(!Q_stricmp(cmd,"SnowLow"))preset=0;
        else if(!Q_stricmp(cmd,"SnowMedium"))preset=1;
        else if(!Q_stricmp(cmd,"SnowHigh"))preset=2;
        else if(!Q_stricmp(cmd,"SnowUltra"))preset=3;
        if(preset>=0)
        {
            const int radii[]={512,768,960,1536};
            const int scan[]={10,16,24,48};
            for(int i=0;i<m_nSliders;++i)
            {
                SliderRow &r=m_sliders[i];
                if(r.var==&gabe_snow_cover_radius)r.slider->SetValue(radii[preset]);
                else if(r.var==&gabe_snow_scan_budget)r.slider->SetValue(scan[preset]);
                else if(r.var==&gabe_snow_detail)r.slider->SetValue(preset);
            }
            m_pStatus->SetText("Preset selected. Apply to use it.");
            return;
        }
        BaseClass::OnCommand(cmd);
    }
private:
    struct SliderRow
    {
        vgui::Slider *slider;vgui::Label *value;
        ConVar *var;float scale;bool server;int loaded;
    };
    struct CheckRow
    {
        vgui::CheckButton *check;ConVar *var;bool server;bool loaded;
    };
    SliderRow m_sliders[40];CheckRow m_checks[20];
    int m_nSliders,m_nChecks;
    vgui::Label *m_pDepth,*m_pStatus;

    vgui::Label *AddLabel(const char *text,int x,int y,int w,int h)
    {
        vgui::Label *l=new vgui::Label(this,"SnowLabel",text);
        l->SetBounds(x,y,w,h);return l;
    }
    void AddButton(const char *text,const char *cmd,int x,int y,int w)
    {
        vgui::Button *button=new vgui::Button(this,"SnowButton",text,this,cmd);
        button->SetBounds(x,y,w,26);
    }
    void AddSlider(const char *text,ConVar *var,int min,int max,float scale,
        bool server,int x,int y)
    {
        if(m_nSliders>=ARRAYSIZE(m_sliders))return;
        SliderRow &r=m_sliders[m_nSliders++];
        AddLabel(text,x,y,122,24);
        r.slider=new vgui::Slider(this,var->GetName());
        r.slider->SetRange(min,max);
        r.slider->SetBounds(x+123,y+2,87,20);
        r.value=AddLabel("",x+212,y,65,24);
        r.var=var;r.scale=scale;r.server=server;r.loaded=0;
    }
    void AddCheck(const char *text,ConVar *var,bool server,int x,int y)
    {
        if(m_nChecks>=ARRAYSIZE(m_checks))return;
        CheckRow &r=m_checks[m_nChecks++];
        r.check=new vgui::CheckButton(this,var->GetName(),text);
        r.check->SetBounds(x,y,270,22);
        r.var=var;r.server=server;r.loaded=false;
    }
    void LoadValues()
    {
        for(int i=0;i<m_nSliders;++i)
        {
            SliderRow &r=m_sliders[i];r.slider->SetValue((int)floorf(r.var->GetFloat()*r.scale+0.5f));
            r.loaded=r.slider->GetValue();
        }
        for(int i=0;i<m_nChecks;++i)
        {
            CheckRow &r=m_checks[i];r.loaded=r.var->GetBool();r.check->SetSelected(r.loaded);
        }
    }
    void SetSetting(ConVar *var,float value,bool server)
    {
        if(!server){var->SetValue(value);return;}
        char cmd[128];
        Q_snprintf(cmd,sizeof(cmd),"gabe_snow_set %s %.4f",var->GetName(),value);
        engine->ServerCmd(cmd,true);
    }
};

static void Gabe_CloseSnowMenu()
{
    if(s_pSnowMenu&&s_pSnowMenu->IsVisible())s_pSnowMenu->Close();
}

CON_COMMAND(gabe_snow_menu,"Open the Gabe-Mod snow settings panel.")
{
    if(!s_pSnowMenu)s_pSnowMenu=new CGabeSnowMenu();
    s_pSnowMenu->Open();
}

CON_COMMAND(gabe_weather_menu,"Open the Gabe-Mod dynamic weather settings panel.")
{
    if(!s_pSnowMenu)s_pSnowMenu=new CGabeSnowMenu();
    s_pSnowMenu->Open();
}
