// Included after GroundAt(), inside the current weather renderer namespace.
// Top surfaces are contours cut from a continuous scalar height field.
enum SnowSurface { SNOW_TOP=0, SNOW_SIDE_X, SNOW_SIDE_Y, SNOW_UNDER };

struct SnowVertex
{
    Vector p;
    unsigned char r, g, b, surface;
    float signedDepth, groundZ;
    SnowVertex() : r(0), g(0), b(0), surface(SNOW_TOP), signedDepth(0), groundZ(0) {}
};

static unsigned char Tint(float base, float light, float shade)
{
    return (unsigned char)clamp((int)(base * light * shade), 0, 255);
}

static void SnowDeformation(int head, const Vector& ground, float& cut, float& rim)
{
    cut = rim = 0.0f;
    for (int node = head; node != -1; node = s_links[node].next)
    {
        const Influence& inf = s_stamps[s_links[node].stamp];
        if (fabsf(inf.pos.z - ground.z) > MAX(5.0f, 0.33f * MAX(inf.rx, inf.ry)))continue;
        const float dx = ground.x - inf.pos.x, dy = ground.y - inf.pos.y;
        const float u = (dx*inf.c + dy*inf.s) / inf.rx;
        const float v = (-dx*inf.s + dy*inf.c) / inf.ry;
        cut = MAX(cut, inf.cut * GabeSnowMath::Weight(u, v));
        rim = MAX(rim, GabeSnowDrift::Rim(u*u + v*v, inf.cut));
    }
}

static SnowVertex SnowTopWithDepth(const SnowCell& cell, const Vector& ground, float shape, int head)
{
    SnowVertex out;
    out.signedDepth = SlushAt(ground.x, ground.y, ground.z)
        ? -0.3f : shape;
    float natural = MAX(0.0f, out.signedDepth);
    float cut, rim;
    SnowDeformation(head, ground, cut, rim);
    cut = MIN(natural, cut);
    const float compression = clamp(cut / MAX(0.15f, natural), 0.0f, 1.0f);
    rim *= GabeSnowDrift::Smooth(natural / 1.5f);
    out.groundZ = ground.z + 0.10f;
    out.p = ground;
    out.p.z = out.groundZ + MAX(0.0f, natural - cut + rim);
    const float variation = GabeSnowDrift::Noise(ground.x, ground.y, 14.0f, 0x552bu);
    const float shade = (0.94f + 0.06f * variation) * (1.0f - 0.42f * compression);
    out.r = Tint(240, cell.light.x, shade);
    out.g = Tint(244, cell.light.y, shade);
    out.b = Tint(250, cell.light.z, shade);
    return out;
}

static SnowVertex TopAt(const SnowCell& cell,const Vector& ground,float depth,int head)
{
    return SnowTopWithDepth(cell,ground,DriftShape(ground,cell.band,depth),head);
}

// Shared budget covers ground chunks, fallback ground and moving prop caps.
// Hard ceiling below the user's observed ~100k-triangle crash point.
static ConVar gabe_snow_mesh_budget("gabe_snow_mesh_budget", "40000", FCVAR_ARCHIVE,
    "Maximum snow triangles submitted per frame.", true, 0, true, 60000);
static ConVar gabe_snow_chunk_radius("gabe_snow_chunk_radius", "2", FCVAR_ARCHIVE,
    "Detailed chunk neighborhood radius; 0 loads just the player chunk.", true, 0, true, 3);
static ConVar gabe_snow_chunk_builds("gabe_snow_chunk_builds", "1", FCVAR_ARCHIVE,
    "Maximum detailed chunks rebuilt per rendered frame.", true, 0, true, 4);
static ConVar gabe_snow_chunk_stats("gabe_snow_chunk_stats", "0", 0,
    "Print snow chunk and triangle statistics once per second.", true, 0, true, 1);

static ConVar gabe_snow_sides("gabe_snow_sides","1",FCVAR_ARCHIVE,
    "Close exposed snowbank edges with textured sides.",true,0,true,1);
static ConVar gabe_snow_underside("gabe_snow_underside","1",FCVAR_ARCHIVE,
    "Draw icy undersides on snow accumulation.",true,0,true,1);
static ConVar gabe_snow_underside_radius("gabe_snow_underside_radius","768",FCVAR_ARCHIVE,
    "Radius in Source units for snow underside geometry.",true,0,true,1536);
static ConVar gabe_snow_side_texscale("gabe_snow_side_texscale","48",FCVAR_ARCHIVE,
    "World units per snow side/underside texture repeat.",true,8,true,256);

// Orient the existing snow texture to the face rather than stretching
// the horizontal UV projection across a vertical edge.
static void SnowTexCoord(const SnowVertex& v,float& u,float& w)
{
    const float scale=clamp(gabe_snow_side_texscale.GetFloat(),8.0f,256.0f);
    switch(v.surface)
    {
        case SNOW_SIDE_X: u=v.p.x/scale;w=-v.p.z/scale;break;
        case SNOW_SIDE_Y: u=v.p.y/scale;w=-v.p.z/scale;break;
        case SNOW_UNDER: u=v.p.x/scale;w=v.p.y/scale;break;
        default: u=(v.p.x+v.p.z*0.15f)/96.0f;w=(v.p.y+v.p.z*0.25f)/96.0f;break;
    }
}

struct SnowFace { SnowVertex p[3]; };
static int s_snowBudgetFrame = -1;
static int s_snowAccepted = 0, s_snowFlushes = 0;

static int SnowFrameRemaining()
{
    if (s_snowBudgetFrame != gpGlobals->framecount)
    {
        s_snowBudgetFrame = gpGlobals->framecount;
        s_snowAccepted = s_snowFlushes = 0;
    }
    return MAX(0,MIN(clamp(gabe_snow_mesh_budget.GetInt(),0,60000)-s_snowAccepted,
        48000-WeatherSurfaceTriangles()-s_snowAccepted));
}

class CSnowBatch
{
public:
    CSnowBatch(IMatRenderContext* context, IMaterial* material)
        : m_context(context), m_material(material), m_count(0) {}
    int Remaining() const { return SnowFrameRemaining(); }
    void Tri(const SnowVertex& a, const SnowVertex& b, const SnowVertex& c)
    {
        if (!Remaining()) return;
        if (m_count >= BATCH_SIZE) Flush();
        SnowFace& f = m_faces[m_count++];
        f.p[0] = a; f.p[1] = b; f.p[2] = c;
        ++s_snowAccepted;
        if (m_count == BATCH_SIZE) Flush();
    }
    void Add(const SnowVertex& a, const SnowVertex& b,
             const SnowVertex& c, const SnowVertex& d)
    {
        Tri(a, b, c); Tri(a, c, d);
    }
    void Flush()
    {
        if (m_count <= 0 || m_count > BATCH_SIZE || !m_context || !m_material)
        {
            m_count=0;
            return;
        }
        // Unbuffered submission, conservative per-lock size. All geometry
        // admitted through Tri() shares the same strict per-frame cap.
        m_context->Bind(m_material);
        IMesh* mesh=m_context->GetDynamicMesh(false,NULL,NULL,m_material);
        if (mesh)
        {
            CMeshBuilder mb;
            mb.Begin(mesh,MATERIAL_TRIANGLES,m_count);
            for (int f=0;f<m_count;++f)
                for (int i=0;i<3;++i)
                {
                    const SnowVertex& v=m_faces[f].p[i];
                    mb.Position3fv(v.p.Base());
                    mb.Color4ub(v.r,v.g,v.b,255);
                    float u,w;SnowTexCoord(v,u,w);
                    mb.TexCoord2f(0,u,w);
                    mb.AdvanceVertex();
                }
            mb.End(false,true);
            ++s_snowFlushes;
        }
        m_count=0;
    }
private:
    IMatRenderContext* m_context;
    IMaterial* m_material;
    int m_count;
    SnowFace m_faces[BATCH_SIZE];
};

static SnowVertex BlendSnow(const SnowVertex& a, const SnowVertex& b, float t)
{
    SnowVertex out;
    out.p = a.p + (b.p - a.p) * t;
    out.surface=a.surface;
    out.groundZ = GabeSnowDrift::Mix(a.groundZ, b.groundZ, t);
    out.signedDepth = GabeSnowDrift::Mix(a.signedDepth, b.signedDepth, t);
    out.r = (unsigned char)GabeSnowDrift::Mix(a.r, b.r, t);
    out.g = (unsigned char)GabeSnowDrift::Mix(a.g, b.g, t);
    out.b = (unsigned char)GabeSnowDrift::Mix(a.b, b.b, t);
    return out;
}

static SnowVertex SnowContourEdge(const SnowVertex& a, const SnowVertex& b)
{
    SnowVertex p = BlendSnow(a, b, GabeSnowDrift::EdgeIntersection(a.signedDepth, b.signedDepth));
    p.signedDepth = 0;
    p.p.z = p.groundZ;
    return p;
}

static SnowVertex BlendSnowEdge(const SnowVertex& a, const SnowVertex& b, float t)
{
    SnowVertex out = BlendSnow(a, b, t);
    // At a coarse LOD edge, match the clipped line itself, not the
    // unclipped negative endpoint. This prevents cracks at snow contours.
    if ((a.signedDepth > 0) != (b.signedDepth > 0))
    {
        const float cross = GabeSnowDrift::EdgeIntersection(a.signedDepth,b.signedDepth);
        const SnowVertex p = SnowContourEdge(a,b);
        if (t <= cross && a.signedDepth > 0 && cross > 0)
            out.p.z = GabeSnowDrift::Mix(a.p.z, p.p.z, t/cross);
        else if (t >= cross && b.signedDepth > 0 && cross < 1)
            out.p.z = GabeSnowDrift::Mix(p.p.z, b.p.z, (t-cross)/(1-cross));
        else out.p.z = out.groundZ;
    }
    return out;
}

template<class Sink>
static void ClipSnowTriangle(Sink& batch, const SnowVertex& a,
                             const SnowVertex& b, const SnowVertex& c)
{
    const SnowVertex input[3] = { a, b, c };
    SnowVertex out[4];
    int n = 0;
    for (int i = 0; i < 3; ++i)
    {
        const SnowVertex& start = input[i];
        const SnowVertex& end = input[(i+1)%3];
        const bool inside = start.signedDepth > 0.0f, nextInside = end.signedDepth > 0.0f;
        if (inside) out[n++] = start;
        if (inside != nextInside) out[n++] = SnowContourEdge(start, end);
    }
    if (n >= 3) batch.Tri(out[0], out[1], out[2]);
    if (n == 4) batch.Tri(out[0], out[2], out[3]);
}

// Keep the original V10 caller signature. Chunk scheduling, not the old
// per-cell distance heuristic, now chooses detailed subdivisions.
static int Subdivisions(int, int, int) { return 1; }

static SnowVertex SnowEdgeAt(const SnowCell& cell, float depth, int head,
                              int edge, int k, int n, int coarse)
{
    const int step = n / coarse;
    const int lo = (k/step)*step, hi = MIN(n,lo+step);
    const float p0 = float(lo)/n, p1 = float(hi)/n;
    const bool horizontal = edge == 0 || edge == 2;
    const float fixed = (edge == 0 || edge == 3) ? 0.0f : 1.0f;
    const SnowVertex a = TopAt(cell, GroundAt(cell,horizontal?p0:fixed,horizontal?fixed:p0), depth,head);
    if (lo == k || hi == lo) return a;
    const SnowVertex b = TopAt(cell, GroundAt(cell,horizontal?p1:fixed,horizontal?fixed:p1), depth,head);
    return BlendSnowEdge(a,b,float(k-lo)/float(hi-lo));
}

struct SnowPatch { SnowVertex corner[4]; };

template<class Sink>
static void TessellateSnowCell(Sink& batch, const SnowCell& cell, float depth,
                               int n, int head, const int l[4], SnowPatch* patch=NULL)
{
    SnowVertex grid[9][9]; // all chunks and fallback use at most 8 subdivisions.
    for (int v = 0; v <= n; ++v)
        for (int u = 0; u <= n; ++u)
        {
            int edge = -1, k = 0;
            if (v == 0) { edge=0; k=u; }
            else if (u == n) { edge=1; k=v; }
            else if (v == n) { edge=2; k=u; }
            else if (u == 0) { edge=3; k=v; }
            grid[v][u] = edge >= 0 && l[edge] < n
                ? SnowEdgeAt(cell,depth,head,edge,k,n,l[edge])
                : TopAt(cell,GroundAt(cell,float(u)/n,float(v)/n),depth,head);
        }
    if(patch)
    {
        patch->corner[0]=grid[0][0];patch->corner[1]=grid[0][n];
        patch->corner[2]=grid[n][n];patch->corner[3]=grid[n][0];
    }
    // Subtle fixed-direction slope shading makes hillocks readable in the
    // existing unlit vertex-colored snow material. Keep the edge colors alone.
    for (int v = 1; v < n; ++v)
        for (int u = 1; u < n; ++u)
        {
            SnowVertex& p = grid[v][u];
            const float sx = (grid[v][u+1].p.z-grid[v][u-1].p.z)/(2.0f*CELL_SIZE/n);
            const float sy = (grid[v+1][u].p.z-grid[v-1][u].p.z)/(2.0f*CELL_SIZE/n);
            const float shade = clamp(1.0f - (sx+0.6f*sy)*0.15f,0.72f,1.12f);
            p.r=Tint(p.r,1,shade); p.g=Tint(p.g,1,shade); p.b=Tint(p.b,1,shade);
        }
    for (int v = 0; v < n; ++v)
        for (int u = 0; u < n; ++u)
        {
            const SnowVertex &a=grid[v][u], &b=grid[v][u+1], &c=grid[v+1][u+1], &d=grid[v+1][u];
            // Choose alternate diagonals in world space to avoid directional
            // quad patterns. Clip against the actual snow contour.
            if ((cell.x*n+u+cell.y*n+v)&1)
            {
                ClipSnowTriangle(batch,a,b,d); ClipSnowTriangle(batch,b,c,d);
            }
            else
            {
                ClipSnowTriangle(batch,a,b,c); ClipSnowTriangle(batch,a,c,d);
            }
        }
}

// A chunk is 4x4 of the existing 32-unit ground cells. The existing
// collision/exposure scan stays budgeted; this additional cache loads
// detailed *geometry* progressively from known terrain, on the render thread.
enum { SNOW_CHUNK_SIDE=4, SNOW_CHUNK_CACHE=96, SNOW_CHUNK_CANDIDATES=49,
       SNOW_CHUNK_MAX_FACES=SNOW_CHUNK_SIDE*SNOW_CHUNK_SIDE*8*8*4 };

struct SnowChunk
{
    CUtlVector<SnowFace> faces;
    SnowPatch patches[SNOW_CHUNK_SIDE*SNOW_CHUNK_SIDE];
    int faceFirst[SNOW_CHUNK_SIDE*SNOW_CHUNK_SIDE],faceCount[SNOW_CHUNK_SIDE*SNOW_CHUNK_SIDE];
    int x,y,band,lastUsed,lastBuild;
    float lastBuildTime;
    unsigned int terrainSignature,snowSignature;
    unsigned int mask;
    int validCount;
    bool used,ready;
    SnowChunk() : x(0),y(0),band(0),lastUsed(-1),lastBuild(-1),
        lastBuildTime(-1),terrainSignature(0),snowSignature(0),mask(0),validCount(0),used(false),ready(false) {}
    void Recycle(int cx,int cy,int b)
    {
        x=cx;y=cy;band=b;lastUsed=gpGlobals->framecount;lastBuild=-1;lastBuildTime=-1;
        terrainSignature=snowSignature=mask=0;validCount=0;
        used=true;ready=false;faces.RemoveAll();
    }
};
static SnowChunk s_snowChunks[SNOW_CHUNK_CACHE];
static unsigned int s_snowChunkEpoch=0;
static int s_snowChunkFrame=-1;
static float s_snowNextStats=0;

struct ChunkCandidate
{
    SnowChunk* chunk;
    unsigned int terrain,snow;
    int distance;
    bool selected;
};

static int SnowChunkCoord(int v)
{
    int q=v/SNOW_CHUNK_SIDE;
    return v<0 && v%SNOW_CHUNK_SIDE ? q-1:q;
}

static unsigned int ChunkHash(unsigned int h,int v)
{ return (h^(unsigned int)v)*16777619u; }

static int ChunkQuantize(float v,float scale)
{ return (int)floorf(v*scale+0.5f); }

static void ResetSnowChunkEpoch()
{
    if (s_snowChunkEpoch==s_driftEpoch) return;
    for (int i=0;i<SNOW_CHUNK_CACHE;++i)
    {
        s_snowChunks[i].used=s_snowChunks[i].ready=false;
        s_snowChunks[i].faces.RemoveAll();
    }
    s_snowChunkEpoch=s_driftEpoch;s_snowChunkFrame=-1;s_snowNextStats=0;
}

static SnowChunk* FindSnowChunk(int x,int y,int band)
{
    for (int i=0;i<SNOW_CHUNK_CACHE;++i)
    {
        SnowChunk& c=s_snowChunks[i];
        if (c.used && c.x==x && c.y==y && c.band==band) return &c;
    }
    return NULL;
}

static SnowChunk* AcquireSnowChunk(int x,int y,int band)
{
    SnowChunk* existing=FindSnowChunk(x,y,band);
    if (existing) { existing->lastUsed=gpGlobals->framecount;return existing; }
    SnowChunk* slot=NULL;
    for (int i=0;i<SNOW_CHUNK_CACHE;++i)
    {
        SnowChunk& c=s_snowChunks[i];
        if (!c.used) { slot=&c;break; }
        // Never evict another candidate already touched this frame.
        if (c.lastUsed!=gpGlobals->framecount && (!slot || c.lastUsed<slot->lastUsed))slot=&c;
    }
    if (slot)slot->Recycle(x,y,band);
    return slot;
}

static int ChunkCellLOD(int head)
{
    const int detail=gabe_snow_detail.GetInt();
    if (detail<=0)return 2;
    if (detail>=3 || (detail>=2 && head>=0))return 8;
    return 4;
}

static int ChunkEdgeLOD(int,int,int,int,int,int)
{
    // All ground cell edges are linear, not just chunk borders.
    // This permits exact stitching to any streaming LOD and repair tile.
    return 1;
}

static void SnowChunkSignatures(int x,int y,int band,float depth,
                                unsigned int& terrain,unsigned int& snow)
{
    terrain=2166136261u;snow=2166136261u;
    snow=ChunkHash(snow,gabe_snow_detail.GetInt());
    snow=ChunkHash(snow,ChunkQuantize(depth,8.0f));
    // Neighbor centers affect the continuous field at the chunk border.
    const int bx=x*SNOW_CHUNK_SIDE,by=y*SNOW_CHUNK_SIDE;
    for(int j=-1;j<=SNOW_CHUNK_SIDE;++j)
        for(int i=-1;i<=SNOW_CHUNK_SIDE;++i)
        {
            const int px=bx+i,py=by+j;
            const SnowCell& c=Cell(px,py);
            const bool known=Known(c,px,py,band);
            const bool valid=known&&c.valid;
            terrain=ChunkHash(terrain,valid?2:(known?1:0));
            if (!valid)continue;
            for(int k=0;k<4;++k)terrain=ChunkHash(terrain,ChunkQuantize(c.corner[k].z,8.0f));
            terrain=ChunkHash(terrain,ChunkQuantize(c.light.x,64));
            terrain=ChunkHash(terrain,ChunkQuantize(c.light.y,64));
            terrain=ChunkHash(terrain,ChunkQuantize(c.light.z,64));
            snow=ChunkHash(snow,ChunkQuantize(DriftMass(c,depth),4.0f));
            if(i<0||j<0||i>=SNOW_CHUNK_SIDE||j>=SNOW_CHUNK_SIDE)continue;
            // Existing footprint list is rebuilt each frame, so hash the
            // actual values rather than a pointer/link index.
            for(int node=StampHead(px,py);node!=-1;node=s_links[node].next)
            {
                const Influence& inf=s_stamps[s_links[node].stamp];
                snow=ChunkHash(snow,ChunkQuantize(inf.pos.x,4));
                snow=ChunkHash(snow,ChunkQuantize(inf.pos.y,4));
                snow=ChunkHash(snow,ChunkQuantize(inf.pos.z,4));
                snow=ChunkHash(snow,ChunkQuantize(inf.rx,4));
                snow=ChunkHash(snow,ChunkQuantize(inf.ry,4));
                snow=ChunkHash(snow,ChunkQuantize(inf.c,64));
                snow=ChunkHash(snow,ChunkQuantize(inf.s,64));
                snow=ChunkHash(snow,ChunkQuantize(inf.cut,8));
            }
        }
    // Slush patches may move without changing the global saturation.
    // Refresh them periodically while the slush subsystem is active.
    if(gabe_weather_slush_amount.GetFloat()>0.02f)
    {
        snow=ChunkHash(snow,ChunkQuantize(gabe_weather_slush_amount.GetFloat(),32));
        snow=ChunkHash(snow,(int)(gpGlobals->curtime*2.0f));
    }
}

struct SnowChunkSink
{
    SnowChunk& chunk;
    SnowChunkSink(SnowChunk& c):chunk(c){}
    void Tri(const SnowVertex&a,const SnowVertex&b,const SnowVertex&c)
    {
        if(chunk.faces.Count()>=SNOW_CHUNK_MAX_FACES)return;
        SnowFace f;f.p[0]=a;f.p[1]=b;f.p[2]=c;chunk.faces.AddToTail(f);
    }
};

static void BuildSnowChunk(SnowChunk& c,unsigned int terrain,unsigned int snow,float depth)
{
    c.faces.RemoveAll();c.mask=0;c.validCount=0;
    SnowChunkSink sink(c);
    const int bx=c.x*SNOW_CHUNK_SIDE,by=c.y*SNOW_CHUNK_SIDE;
    for(int j=0;j<SNOW_CHUNK_SIDE;++j)
        for(int i=0;i<SNOW_CHUNK_SIDE;++i)
        {
            const int x=bx+i,y=by+j;
            const SnowCell& cell=Cell(x,y);
            if(!DriftCell(cell,x,y,c.band))continue;
            c.mask|=1u<<(j*SNOW_CHUNK_SIDE+i);++c.validCount;
            const int head=StampHead(x,y),n=ChunkCellLOD(head);
            const int l[4]={
                ChunkEdgeLOD(x,y-1,n,c.x,c.y,c.band),
                ChunkEdgeLOD(x+1,y,n,c.x,c.y,c.band),
                ChunkEdgeLOD(x,y+1,n,c.x,c.y,c.band),
                ChunkEdgeLOD(x-1,y,n,c.x,c.y,c.band)
            };
            const int index=j*SNOW_CHUNK_SIDE+i;
            c.faceFirst[index]=c.faces.Count();
            TessellateSnowCell(sink,cell,depth,n,head,l,&c.patches[index]);
            c.faceCount[index]=c.faces.Count()-c.faceFirst[index];
        }
    c.terrainSignature=terrain;c.snowSignature=snow;
    c.lastBuild=gpGlobals->framecount;c.lastBuildTime=gpGlobals->curtime;c.ready=true;
}

// Chunks near the edge of the circular view use the basic layer rather
// than drawing geometry outside the user's configured coverage radius.
static bool ChunkInsideRange(int x,int y,int cx,int cy,int range)
{
    const int bx=x*SNOW_CHUNK_SIDE,by=y*SNOW_CHUNK_SIDE;
    const int fx=MAX(abs(bx-cx),abs(bx+SNOW_CHUNK_SIDE-1-cx));
    const int fy=MAX(abs(by-cy),abs(by+SNOW_CHUNK_SIDE-1-cy));
    return fx*fx+fy*fy<=range*range;
}

static int PrepareSnowChunkCandidates(ChunkCandidate* list,int cx,int cy,int band,int range,float depth)
{
    const int radius=clamp(gabe_snow_chunk_radius.GetInt(),0,3);
    const int centerX=SnowChunkCoord(cx),centerY=SnowChunkCoord(cy);
    int count=0;
    for(int j=-radius;j<=radius;++j)
        for(int i=-radius;i<=radius;++i)
        {
            const int x=centerX+i,y=centerY+j;
            if(!ChunkInsideRange(x,y,cx,cy,range))continue;
            SnowChunk* chunk=AcquireSnowChunk(x,y,band);
            if(!chunk)continue;
            ChunkCandidate q;q.chunk=chunk;q.selected=false;
            const int dx=2*x*SNOW_CHUNK_SIDE+SNOW_CHUNK_SIDE-1-2*cx;
            const int dy=2*y*SNOW_CHUNK_SIDE+SNOW_CHUNK_SIDE-1-2*cy;
            q.distance=dx*dx+dy*dy;
            SnowChunkSignatures(x,y,band,depth,q.terrain,q.snow);
            int k=count++;
            while(k>0&&list[k-1].distance>q.distance){list[k]=list[k-1];--k;}
            list[k]=q;
        }
    return count;
}

static int LoadSnowChunks(ChunkCandidate* list,int count,float depth)
{
    const int limit=clamp(gabe_snow_chunk_builds.GetInt(),0,4);
    int built=0;
    // Missing or invalid terrain chunks first. For already-loaded dirty
    // chunks choose the oldest build, preventing near chunks starving others.
    while(built<limit)
    {
        int best=-1;
        for(int i=0;i<count;++i)
        {
            SnowChunk& c=*list[i].chunk;
            if(!c.ready||c.terrainSignature!=list[i].terrain){best=i;break;}
        }
        if(best<0)
            for(int i=0;i<count;++i)
            {
                SnowChunk& c=*list[i].chunk;
                if(c.snowSignature==list[i].snow)continue;
                if(best<0||c.lastBuild<list[best].chunk->lastBuild)best=i;
            }
        if(best<0)break;
        ChunkCandidate& q=list[best];
        BuildSnowChunk(*q.chunk,q.terrain,q.snow,depth);++built;
    }
    return built;
}

// Per-frame mask uses the same wrap scheme and is cleared every render.
// It marks ONLY chunks actually emitted under the current budget.
static bool s_chunkCovered[CACHE_SIZE][CACHE_SIZE];
static bool s_patchDrawn[CACHE_SIZE][CACHE_SIZE];
static SnowPatch s_renderPatches[CACHE_SIZE][CACHE_SIZE];
static int SnowChunkWrap(int v)
{ int r=v%CACHE_SIZE;return r<0?r+CACHE_SIZE:r; }

static bool DetailedSnowAt(int x,int y)
{ return s_chunkCovered[SnowChunkWrap(x)][SnowChunkWrap(y)]; }

static void MarkSnowChunk(const SnowChunk& c)
{
    for(int j=0;j<SNOW_CHUNK_SIDE;++j)
        for(int i=0;i<SNOW_CHUNK_SIDE;++i)
            if(c.mask&(1u<<(j*SNOW_CHUNK_SIDE+i)))
            {
                const int x=SnowChunkWrap(c.x*SNOW_CHUNK_SIDE+i),y=SnowChunkWrap(c.y*SNOW_CHUNK_SIDE+j);
                s_chunkCovered[x][y]=s_patchDrawn[x][y]=true;
                s_renderPatches[x][y]=c.patches[j*SNOW_CHUNK_SIDE+i];
            }
}

static void DrawBasicSnowCell(CSnowBatch& batch,int x,int y,int band,int cx,int cy,int range,float depth)
{
    const int dx=x-cx,dy=y-cy;
    if(dx*dx+dy*dy>range*range||DetailedSnowAt(x,y)||batch.Remaining()<4)return;
    const SnowCell& c=Cell(x,y);
    if(!DriftCell(c,x,y,band))return;
    const int l[4]={1,1,1,1};
    // Two base triangles, at most four after edge clipping.
    const int wx=SnowChunkWrap(x),wy=SnowChunkWrap(y);
    TessellateSnowCell(batch,c,depth,1,StampHead(x,y),l,&s_renderPatches[wx][wy]);
    s_patchDrawn[wx][wy]=true;
}

// Rejected coarse cells can contain stairs, curbs or irregular terrain.
// Independently trace 8-unit subtiles rather than stretching a quad over
// a cliff. Cache the results; no per-vertex traces on subsequent frames.
static ConVar gabe_snow_repair_budget("gabe_snow_repair_budget","8",FCVAR_ARCHIVE,
    "Rejected snow subtiles sampled per frame.",true,0,true,32);
static ConVar gabe_snow_step_height("gabe_snow_step_height","24",FCVAR_ARCHIVE,
    "Maximum ground elevation difference for snow seam connections.",true,0,true,48);
enum { SNOW_REPAIR_SIDE=4, SNOW_REPAIR_TILES=16, SNOW_REPAIR_CACHE=2048 };
struct SnowRepair
{
    int x,y,band,progress,lastDraw,lastUse;
    unsigned int epoch,valid,drawn;
    bool propCover;
    Vector ground[SNOW_REPAIR_TILES][4];
    SnowPatch patch[SNOW_REPAIR_TILES];
};
static SnowRepair s_repairs[SNOW_REPAIR_CACHE];

static SnowRepair* RepairAt(int x,int y,int band,bool create)
{
    unsigned int h=(unsigned int)x*73856093u^(unsigned int)y*19349663u^(unsigned int)band*83492791u;
    h^=h>>16;h*=0x7feb352du;h^=h>>15;
    SnowRepair* group=&s_repairs[(h%(SNOW_REPAIR_CACHE/4))*4];
    SnowRepair* slot=&group[0];
    for(int i=0;i<4;++i)
    {
        SnowRepair& r=group[i];
        if(r.epoch==s_driftEpoch&&r.x==x&&r.y==y&&r.band==band&&r.propCover==gabe_weather_propcover.GetBool())return &r;
        if(r.epoch!=s_driftEpoch||(slot->epoch==s_driftEpoch&&r.lastUse<slot->lastUse))slot=&r;
    }
    if(!create)return NULL;
    slot->epoch=s_driftEpoch;slot->x=x;slot->y=y;slot->band=band;
    slot->progress=0;slot->valid=slot->drawn=0;
    slot->propCover=gabe_weather_propcover.GetBool();
    slot->lastDraw=-1;slot->lastUse=gpGlobals->framecount;
    return slot;
}

static bool SampleRepairTile(SnowRepair& r,int i)
{
    const float size=float(CELL_SIZE)/SNOW_REPAIR_SIDE;
    const float x=r.x*CELL_SIZE+(i%SNOW_REPAIR_SIDE)*size;
    const float y=r.y*CELL_SIZE+(i/SNOW_REPAIR_SIDE)*size;
    Vector center,normal;
    const float probe=r.band*128.0f+96.0f;
    if(!SampleGround(x+size*0.5f,y+size*0.5f,probe,center,normal) &&
       !SampleGround(x+size*0.5f,y+size*0.5f,probe+128,center,normal) &&
       !SampleGround(x+size*0.5f,y+size*0.5f,probe-128,center,normal) &&
       !SampleGround(x+size*0.5f,y+size*0.5f,probe+384,center,normal))return false;
    if(normal.z<0.60f)return false;
    for(int k=0;k<4;++k)
    {
        const float ex=x+((k==1||k==2)?size:0),ey=y+(k>=2?size:0);
        const float px=ex+((k==1||k==2)?-0.08f:0.08f),py=ey+(k>=2?-0.08f:0.08f);
        const float expected=center.z-(normal.x*(px-center.x)+normal.y*(py-center.y))/normal.z;
        Vector p,n;
        if(!SampleGround(px,py,expected+24,p,n)||n.z<0.60f||fabsf(p.z-expected)>4.0f)return false;
        p.z-=(n.x*(ex-px)+n.y*(ey-py))/n.z;p.x=ex;p.y=ey;
        r.ground[i][k]=p;
    }
    return true;
}

static void DrawRepairCell(CSnowBatch& batch,int x,int y,int cx,int cy,int band,int range,float depth,int& samples)
{
    const int dx=x-cx,dy=y-cy;
    if(dx*dx+dy*dy>range*range)return;
    const SnowCell& c=Cell(x,y);
    if(!Known(c,x,y,band)||c.valid)return;
    SnowRepair* r=RepairAt(x,y,band,false);
    // Limit tracing to terrain edges, not thousands of indoor cells.
    const SnowCell* neighbor=NULL;
    for(int j=-1;j<=1&&!neighbor;++j)
        for(int i=-1;i<=1;++i)
            if(DriftCell(Cell(x+i,y+j),x+i,y+j,band)){neighbor=&Cell(x+i,y+j);break;}
    if(!neighbor)return;
    if(!r && samples>0)r=RepairAt(x,y,band,true);
    if(!r)return;
    r->lastUse=r->lastDraw=gpGlobals->framecount;r->drawn=0;
    while(samples>0&&r->progress<SNOW_REPAIR_TILES)
    {
        const int i=r->progress++;--samples;
        if(SampleRepairTile(*r,i))r->valid|=1u<<i;
    }
    SnowCell shade=*neighbor;shade.band=band;
    for(int i=0;i<SNOW_REPAIR_TILES&&batch.Remaining()>=4;++i)
    {
        if(!(r->valid&(1u<<i)))continue;
        const Vector* g=r->ground[i];
        const float z=(g[0].z+g[1].z+g[2].z+g[3].z)*0.25f;
        SnowMemory* m=SnowMemoryAt(x,y,z,true);
        if(m->base<=0.04f)
        {
            m->mass=fabsf(DriftGroundZ(*neighbor)-z)<=24?DriftMass(*neighbor,depth):depth;
            m->base=depth;
        }
        const float mass=GabeSnowDrift::UpdateMass(m->mass,m->base,depth,1);
        m->mass=mass;m->base=depth;m->touch=(unsigned int)gpGlobals->framecount;
        SnowPatch& patch=r->patch[i];
        for(int k=0;k<4;++k)
            patch.corner[k]=SnowTopWithDepth(shade,g[k],
                   GabeSnowDrift::ShapeDepth(mass,1,g[k].x,g[k].y),StampHead(x,y));
        ClipSnowTriangle(batch,patch.corner[0],patch.corner[1],patch.corner[2]);
        ClipSnowTriangle(batch,patch.corner[0],patch.corner[2],patch.corner[3]);
        r->drawn|=1u<<i;
    }
}

// Side/underside shading: cold blue-grey compressed snow at the base,
// lighter powder near the top. Actual texture comes from snow_cover.
static SnowVertex SnowShellVertex(SnowVertex v,unsigned char surface,bool bottom)
{
    v.surface=surface;
    if(bottom)v.p.z=v.groundZ;
    const float noise=GabeSnowDrift::Noise(v.p.x+v.p.z*0.4f,v.p.y-v.p.z*0.3f,11.0f,0x1ce5u);
    const float light=0.88f+0.12f*noise;
    const float shade=surface==SNOW_UNDER?0.70f:(bottom?0.77f:0.91f);
    v.r=Tint(v.r,light,shade*0.90f);
    v.g=Tint(v.g,light,shade*0.97f);
    v.b=Tint(v.b,light,shade);
    return v;
}
static unsigned char SnowSideAxis(const SnowVertex& a,const SnowVertex& b)
{
    return fabsf(b.p.x-a.p.x)>=fabsf(b.p.y-a.p.y)?SNOW_SIDE_X:SNOW_SIDE_Y;
}
static void DrawShellQuad(CSnowBatch& batch,SnowVertex a,SnowVertex b,SnowVertex c,SnowVertex d)
{
    if(batch.Remaining()<4)return;
    batch.Add(a,b,c,d);batch.Add(d,c,b,a);
}

static void SnowPositiveInterval(const SnowVertex& a,const SnowVertex& b,float& lo,float& hi)
{
    lo=0;hi=1;
    if(a.signedDepth<=0&&b.signedDepth<=0){lo=1;hi=0;return;}
    if(a.signedDepth<=0)lo=GabeSnowDrift::EdgeIntersection(a.signedDepth,b.signedDepth);
    if(b.signedDepth<=0)hi=GabeSnowDrift::EdgeIntersection(a.signedDepth,b.signedDepth);
}

// A genuine exposed edge extends from the actual clipped top down to
// its own traced ground. Never bridge an unsupported cliff to a lower deck.
static void DrawExposedSnowEdge(CSnowBatch& batch,const SnowVertex& a,const SnowVertex& b,float from=0,float to=1)
{
    if(!gabe_snow_sides.GetBool()||batch.Remaining()<4)return;
    float lo,hi;SnowPositiveInterval(a,b,lo,hi);
    lo=MAX(lo,from);hi=MIN(hi,to);
    if(hi-lo<0.0001f)return;
    const SnowVertex p=BlendSnowEdge(a,b,lo),q=BlendSnowEdge(a,b,hi);
    if(p.p.z-p.groundZ<0.025f&&q.p.z-q.groundZ<0.025f)return;
    const unsigned char axis=SnowSideAxis(p,q);
    DrawShellQuad(batch,SnowShellVertex(p,axis,false),SnowShellVertex(q,axis,false),
                  SnowShellVertex(q,axis,true),SnowShellVertex(p,axis,true));
}

static void DrawSnowBottomTriangle(CSnowBatch& batch,const SnowVertex& a,const SnowVertex& b,const SnowVertex& c)
{
    if(!gabe_snow_underside.GetBool()||!batch.Remaining())return;
    if(a.p.z-a.groundZ<0.025f&&b.p.z-b.groundZ<0.025f&&c.p.z-c.groundZ<0.025f)return;
    // Reverse winding so this surface faces down. The traced ground
    // height is the bottom; there is no invented plane below the map.
    batch.Tri(SnowShellVertex(a,SNOW_UNDER,true),
              SnowShellVertex(c,SNOW_UNDER,true),SnowShellVertex(b,SNOW_UNDER,true));
}
struct SnowBottomSink
{
    CSnowBatch& batch;
    SnowBottomSink(CSnowBatch& b):batch(b){}
    void Tri(const SnowVertex& a,const SnowVertex& b,const SnowVertex& c)
    { DrawSnowBottomTriangle(batch,a,b,c); }
};
static void DrawPatchBottom(CSnowBatch& batch,const SnowPatch& p,bool alternate=false)
{
    SnowBottomSink sink(batch);
    if(alternate)
    {
        ClipSnowTriangle(sink,p.corner[0],p.corner[1],p.corner[3]);
        ClipSnowTriangle(sink,p.corner[1],p.corner[2],p.corner[3]);
    }
    else
    {
        ClipSnowTriangle(sink,p.corner[0],p.corner[1],p.corner[2]);
        ClipSnowTriangle(sink,p.corner[0],p.corner[2],p.corner[3]);
    }
}

// Intersect the two positive snow intervals, then join the actual clipped
// edge elevations. Two-sided faces also work with backface-culling VMTs.
static void JoinSnowEdges(CSnowBatch& batch,SnowVertex a,SnowVertex b,SnowVertex c,SnowVertex d)
{
    if(batch.Remaining()<4)return;
    const float maxStep=gabe_snow_step_height.GetFloat();
    if(fabsf(a.groundZ-c.groundZ)>maxStep||fabsf(b.groundZ-d.groundZ)>maxStep)return;
    if((a.signedDepth<=0&&b.signedDepth<=0)||(c.signedDepth<=0&&d.signedDepth<=0))return;
    float lo=0,hi=1;
    if(a.signedDepth<=0)lo=MAX(lo,GabeSnowDrift::EdgeIntersection(a.signedDepth,b.signedDepth));
    if(b.signedDepth<=0)hi=MIN(hi,GabeSnowDrift::EdgeIntersection(a.signedDepth,b.signedDepth));
    if(c.signedDepth<=0)lo=MAX(lo,GabeSnowDrift::EdgeIntersection(c.signedDepth,d.signedDepth));
    if(d.signedDepth<=0)hi=MIN(hi,GabeSnowDrift::EdgeIntersection(c.signedDepth,d.signedDepth));
    if(hi-lo<0.0001f)return;
    const SnowVertex p=BlendSnowEdge(a,b,lo),q=BlendSnowEdge(a,b,hi);
    const SnowVertex r=BlendSnowEdge(c,d,hi),s=BlendSnowEdge(c,d,lo);
    if(fabsf(p.p.z-s.p.z)<0.025f&&fabsf(q.p.z-r.p.z)<0.025f)return;
    const unsigned char axis=SnowSideAxis(p,q);
    DrawShellQuad(batch,SnowShellVertex(p,axis,false),SnowShellVertex(q,axis,false),
                  SnowShellVertex(r,axis,false),SnowShellVertex(s,axis,false));
}
static void PatchEdge(const SnowPatch& p,int edge,float lo,float hi,SnowVertex& a,SnowVertex& b)
{
    const int start[]={0,1,3,0},end[]={1,2,2,3};
    a=BlendSnowEdge(p.corner[start[edge]],p.corner[end[edge]],lo);
    b=BlendSnowEdge(p.corner[start[edge]],p.corner[end[edge]],hi);
}
static void JoinPatchPair(CSnowBatch& batch,const SnowPatch* a,int ae,float al,float ah,
                        const SnowPatch* b,int be,float bl,float bh)
{
    if(!a&&!b)return;
    SnowVertex p,q,r,s;
    if(a)PatchEdge(*a,ae,al,ah,p,q);
    if(b)PatchEdge(*b,be,bl,bh,r,s);
    if(!a){DrawExposedSnowEdge(batch,r,s);return;}
    if(!b){DrawExposedSnowEdge(batch,p,q);return;}
    const float maxStep=gabe_snow_step_height.GetFloat();
    if(fabsf(p.groundZ-r.groundZ)>maxStep||fabsf(q.groundZ-s.groundZ)>maxStep)
    {
        DrawExposedSnowEdge(batch,p,q);DrawExposedSnowEdge(batch,r,s);return;
    }
    float alo,ahi,blo,bhi;
    SnowPositiveInterval(p,q,alo,ahi);SnowPositiveInterval(r,s,blo,bhi);
    const float lo=MAX(alo,blo),hi=MIN(ahi,bhi);
    if(hi-lo<0.0001f)
    {
        DrawExposedSnowEdge(batch,p,q);DrawExposedSnowEdge(batch,r,s);return;
    }
    JoinSnowEdges(batch,p,q,r,s);
    // Only unmatched segments expose side faces; shared snow does not
    // produce internal walls or z-fighting between adjacent patches.
    DrawExposedSnowEdge(batch,p,q,alo,lo);
    DrawExposedSnowEdge(batch,p,q,hi,ahi);
    DrawExposedSnowEdge(batch,r,s,blo,lo);
    DrawExposedSnowEdge(batch,r,s,hi,bhi);
}
static SnowPatch* RenderedPatch(int x,int y)
{
    const int wx=SnowChunkWrap(x),wy=SnowChunkWrap(y);
    return s_patchDrawn[wx][wy]?&s_renderPatches[wx][wy]:NULL;
}
static SnowRepair* RenderedRepair(int x,int y,int band)
{
    SnowRepair* r=RepairAt(x,y,band,false);
    return r&&r->lastDraw==gpGlobals->framecount?r:NULL;
}
static SnowPatch* RepairPatch(SnowRepair* r,int i)
{
    return r&&(r->drawn&(1u<<i))?&r->patch[i]:NULL;
}
static void JoinRepairBorder(CSnowBatch& batch,SnowPatch* a,SnowRepair* ar,
                            SnowPatch* b,SnowRepair* br,int edge)
{
    if(!ar&&!br){JoinPatchPair(batch,a,edge,0,1,b,(edge+2)%4,0,1);return;}
    for(int j=0;j<SNOW_REPAIR_SIDE;++j)
    {
        const int ai=edge==1?j*4+3:12+j,bi=edge==1?j*4:j;
        SnowPatch* ap=a?a:RepairPatch(ar,ai);
        SnowPatch* bp=b?b:RepairPatch(br,bi);
        const float lo=j/4.0f,hi=(j+1)/4.0f;
        JoinPatchPair(batch,ap,edge,a?lo:0,a?hi:1,bp,(edge+2)%4,b?lo:0,b?hi:1);
    }
}
static void DrawSnowSeams(CSnowBatch& batch,int x,int y,int band)
{
    SnowPatch* a=RenderedPatch(x,y);SnowRepair* ar=RenderedRepair(x,y,band);
    // Process these pairs even if the current cell is empty: the neighbor
    // might have an exposed west/south face. Each shared edge is visited once.
    JoinRepairBorder(batch,a,ar,RenderedPatch(x+1,y),RenderedRepair(x+1,y,band),1);
    JoinRepairBorder(batch,a,ar,RenderedPatch(x,y+1),RenderedRepair(x,y+1,band),2);
    if(!ar)return;
    for(int i=0;i<16;++i)
    {
        if(i%4!=3)JoinPatchPair(batch,RepairPatch(ar,i),1,0,1,RepairPatch(ar,i+1),3,0,1);
        if(i<12)JoinPatchPair(batch,RepairPatch(ar,i),2,0,1,RepairPatch(ar,i+4),0,0,1);
    }
}
static void DrawSnowUnderside(CSnowBatch& batch,int x,int y,int band,int cx,int cy)
{
    if(!gabe_snow_underside.GetBool()||!batch.Remaining())return;
    const int radius=clamp(gabe_snow_underside_radius.GetInt(),0,1536);
    if(radius==0)return;
    const int dx=(x-cx)*CELL_SIZE,dy=(y-cy)*CELL_SIZE;
    if(dx*dx+dy*dy>radius*radius)return;
    if(DetailedSnowAt(x,y))
    {
        // Use precisely the already-submitted clipped detail triangles.
        const int chx=SnowChunkCoord(x),chy=SnowChunkCoord(y);
        SnowChunk* c=FindSnowChunk(chx,chy,band);
        if(c)
        {
            const int i=(y-chy*SNOW_CHUNK_SIDE)*SNOW_CHUNK_SIDE+x-chx*SNOW_CHUNK_SIDE;
            const int end=c->faceFirst[i]+c->faceCount[i];
            for(int f=c->faceFirst[i];f<end&&batch.Remaining();++f)
                DrawSnowBottomTriangle(batch,c->faces[f].p[0],c->faces[f].p[1],c->faces[f].p[2]);
        }
        return;
    }
    SnowPatch* patch=RenderedPatch(x,y);
    if(patch){DrawPatchBottom(batch,*patch,((x+y)&1)!=0);return;}
    SnowRepair* repair=RenderedRepair(x,y,band);
    if(repair)
        for(int i=0;i<16&&batch.Remaining();++i)
            if(RepairPatch(repair,i))DrawPatchBottom(batch,repair->patch[i]);
}
static void DrawSnowShell(CSnowBatch& batch,int x,int y,int band,int cx,int cy)
{
    DrawSnowSeams(batch,x,y,band);
    DrawSnowUnderside(batch,x,y,band,cx,cy);
}

static void RenderSnowChunks(CSnowBatch& batch,float depth,int cx,int cy,int band,int range)
{
    ResetSnowChunkEpoch();
    if(s_snowChunkFrame==gpGlobals->framecount)return;
    s_snowChunkFrame=gpGlobals->framecount;
    for(int x=0;x<CACHE_SIZE;++x)
        for(int y=0;y<CACHE_SIZE;++y)s_chunkCovered[x][y]=s_patchDrawn[x][y]=false;

    ChunkCandidate list[SNOW_CHUNK_CANDIDATES];
    const int count=PrepareSnowChunkCandidates(list,cx,cy,band,range,depth);
    const int built=LoadSnowChunks(list,count,depth);

    int fallback=0;
    for(int dy=-range;dy<=range;++dy)
        for(int dx=-range;dx<=range;++dx)
        {
            if(dx*dx+dy*dy>range*range)continue;
            const int x=cx+dx,y=cy+dy;
            if(DriftCell(Cell(x,y),x,y,band))++fallback;
        }
    int detailed=0,ready=0;
    // Draw detailed chunks nearest first and reserve enough budget for
    // every remaining valid cell's basic 2-triangle (max 4 clipped) mesh.
    for(int i=0;i<count;++i)
    {
        SnowChunk& c=*list[i].chunk;
        if(!c.ready||c.terrainSignature!=list[i].terrain)continue;
        ++ready;
        // Never show an indefinitely stale mesh if rebuilds are paused or
        // the frame rate makes the rebuild queue fall behind.
        if(c.snowSignature!=list[i].snow && gpGlobals->curtime-c.lastBuildTime>0.8f)continue;
        const int reserve=4*MAX(0,fallback-c.validCount)+MIN(gabe_snow_underside.GetBool()?10000:6000,gabe_snow_mesh_budget.GetInt()/4);
        if(c.faces.Count()+reserve>batch.Remaining())continue;
        for(int f=0;f<c.faces.Count();++f)
        {
            const SnowFace& face=c.faces[f];
            batch.Tri(face.p[0],face.p[1],face.p[2]);
        }
        MarkSnowChunk(c);fallback-=c.validCount;list[i].selected=true;++detailed;
    }
    // Fallback passes are nearest first even though the old V10 caller
    // invokes DrawCell from a distant corner. No detailed holes / double draw.
    DrawBasicSnowCell(batch,cx,cy,band,cx,cy,range,depth);
    for(int r=1;r<=range&&batch.Remaining()>=4;++r)
    {
        for(int dx=-r;dx<=r&&batch.Remaining()>=4;++dx)
        {
            DrawBasicSnowCell(batch,cx+dx,cy-r,band,cx,cy,range,depth);
            DrawBasicSnowCell(batch,cx+dx,cy+r,band,cx,cy,range,depth);
        }
        for(int dy=-r+1;dy<r&&batch.Remaining()>=4;++dy)
        {
            DrawBasicSnowCell(batch,cx-r,cy+dy,band,cx,cy,range,depth);
            DrawBasicSnowCell(batch,cx+r,cy+dy,band,cx,cy,range,depth);
        }
    }
    // Near-first repair and seam work, within the same hard triangle cap.
    int samples=clamp(gabe_snow_repair_budget.GetInt(),0,32);
    for(int r=0;r<=range&&batch.Remaining()>=4;++r)
    {
        for(int dx=-r;dx<=r;++dx)
        {
            DrawRepairCell(batch,cx+dx,cy-r,cx,cy,band,range,depth,samples);
            if(r)DrawRepairCell(batch,cx+dx,cy+r,cx,cy,band,range,depth,samples);
        }
        for(int dy=-r+1;dy<r;++dy)
        {
            DrawRepairCell(batch,cx-r,cy+dy,cx,cy,band,range,depth,samples);
            DrawRepairCell(batch,cx+r,cy+dy,cx,cy,band,range,depth,samples);
        }
    }
    for(int r=0;r<=range+1&&batch.Remaining()>=4;++r)
    {
        for(int dx=-r;dx<=r;++dx)
        {
            DrawSnowShell(batch,cx+dx,cy-r,band,cx,cy);
            if(r)DrawSnowShell(batch,cx+dx,cy+r,band,cx,cy);
        }
        for(int dy=-r+1;dy<r;++dy)
        {
            DrawSnowShell(batch,cx-r,cy+dy,band,cx,cy);
            DrawSnowShell(batch,cx+r,cy+dy,band,cx,cy);
        }
    }
    if(gabe_snow_chunk_stats.GetBool()&&gpGlobals->curtime>=s_snowNextStats)
    {
        s_snowNextStats=gpGlobals->curtime+1.0f;
        Msg("Snow chunks: %d/%d ready, %d detailed, %d built; %d fallback cells; %d/%d triangles; %d mesh locks\n",
            ready,count,detailed,built,fallback,s_snowAccepted,
            clamp(gabe_snow_mesh_budget.GetInt(),0,60000),s_snowFlushes);
    }
}

// Same signature as the V10 renderer: the first valid cell invokes the
// complete chunk pass, subsequent V10 calls are inexpensive no-ops.
static void DrawCell(CSnowBatch& batch,const SnowCell&,float depth,int,int,
                     int cx,int cy,int band,int range)
{
    RenderSnowChunks(batch,depth,cx,cy,band,range);
}
