// Included INSIDE c_gabe_snow.cpp's snow namespace, after SampleCell.
// Reuses the current terrain cache; this is cosmetic client-side transport.
static ConVar gabe_snow_drift_enabled("gabe_snow_drift_enabled", "1", FCVAR_ARCHIVE,
    "Enable wind transport and local snow deposition.");
static ConVar gabe_snow_drift_strength("gabe_snow_drift_strength", "1", FCVAR_ARCHIVE,
    "Wind redistribution strength.", true, 0, true, 3);
static ConVar gabe_snow_drift_shelter_budget("gabe_snow_drift_shelter_budget", "48", FCVAR_ARCHIVE,
    "Outdoor drift shelter rays per simulation update.", true, 0, true, 128);

static unsigned int s_driftEpoch = 1;
static float s_lastDriftTick = -1.0f;
static unsigned int s_driftRayCursor = 0;
static bool s_driftHadSnow = false;

static void ClearDrifts()
{
    ++s_driftEpoch;
    s_lastDriftTick = -1;
    s_driftRayCursor = 0;
    s_driftHadSnow = false;
}

static float DriftGroundZ(const SnowCell& c)
{
    return (c.corner[0].z + c.corner[1].z + c.corner[2].z + c.corner[3].z) * 0.25f;
}

// Map-session backing store, independent of the camera-centered terrain
// ring and mesh LRU. A physical surface is identified by XY and height,
// not the viewer's 128-unit elevation band.
enum { SNOW_MEMORY_SETS=32768, SNOW_MEMORY_WAYS=4 };
struct SnowMemory
{
    int x,y,z;
    unsigned int epoch,touch;
    float mass,base,shelter;
};
static SnowMemory s_snowMemory[SNOW_MEMORY_SETS][SNOW_MEMORY_WAYS];

static SnowMemory* SnowMemoryAt(int x,int y,float z,bool create)
{
    const int h=(int)floorf(z*0.25f+0.5f);
    unsigned int hash=(unsigned int)x*73856093u ^ (unsigned int)y*19349663u ^ (unsigned int)h*83492791u;
    hash^=hash>>16;hash*=0x7feb352du;hash^=hash>>15;
    SnowMemory* set=s_snowMemory[hash&(SNOW_MEMORY_SETS-1)];
    SnowMemory* oldest=&set[0];
    for(int i=0;i<SNOW_MEMORY_WAYS;++i)
    {
        SnowMemory& m=set[i];
        if(m.epoch==s_driftEpoch&&m.x==x&&m.y==y&&m.z==h)return &m;
        if(m.epoch!=s_driftEpoch ||
           (oldest->epoch==s_driftEpoch && m.touch<oldest->touch))oldest=&m;
    }
    if(!create)return NULL;
    oldest->x=x;oldest->y=y;oldest->z=h;oldest->epoch=s_driftEpoch;
    oldest->touch=0;oldest->mass=oldest->base=oldest->shelter=0;
    return oldest;
}

static void RememberSnow(const SnowCell& c)
{
    SnowMemory* m=SnowMemoryAt(c.x,c.y,DriftGroundZ(c),true);
    m->mass=c.driftMass;m->base=c.driftBase;m->shelter=c.driftShelter;
    m->touch=(unsigned int)gpGlobals->framecount;
}

static float DriftNormalZ(const SnowCell& c)
{
    const float sx = (c.corner[1].z + c.corner[2].z - c.corner[0].z - c.corner[3].z) / (2.0f * CELL_SIZE);
    const float sy = (c.corner[2].z + c.corner[3].z - c.corner[0].z - c.corner[1].z) / (2.0f * CELL_SIZE);
    return 1.0f / sqrtf(1.0f + sx*sx + sy*sy);
}

static bool DriftCell(const SnowCell& c, int x, int y, int band)
{
    return Known(c, x, y, band) && c.valid;
}

static float DriftMass(const SnowCell& c, float depth)
{
    if(c.driftEpoch==s_driftEpoch)
        return GabeSnowDrift::UpdateMass(c.driftMass,c.driftBase,depth,DriftNormalZ(c));
    SnowMemory* m=SnowMemoryAt(c.x,c.y,DriftGroundZ(c),false);
    if(m) return GabeSnowDrift::UpdateMass(m->mass,m->base,depth,DriftNormalZ(c));
    return GabeSnowDrift::UpdateMass(0,0,depth,DriftNormalZ(c));
}

static float DriftShelter(const SnowCell& c, const Vector& heading)
{
    const Vector start((c.x + 0.5f) * CELL_SIZE, (c.y + 0.5f) * CELL_SIZE,
                       DriftGroundZ(c) + 14.0f);
    trace_t tr;
    WorldTrace(start, start - heading * 128.0f, MASK_SOLID_BRUSHONLY, tr);
    if (tr.startsolid || tr.allsolid) return 0.6f;
    if (tr.fraction >= 1.0f || (tr.surface.flags & (SURF_SKY | SURF_SKY2D))) return 0.0f;
    return GabeSnowDrift::Clamp(1.0f - tr.fraction * 0.8f, 0, 1);
}

static void MoveDrift(SnowCell& from, SnowCell& to, float amount, float cap)
{
    float flux = GabeSnowDrift::Transfer(
        GabeSnowDrift::Min(from.driftMass, from.driftMass + from.driftDelta),
        to.driftMass + to.driftDelta, cap, amount);
    from.driftDelta -= flux;
    to.driftDelta += flux;
}

static void UpdateSnowDrifts(int cx, int cy, int band, int range, float depth)
{
    if (depth <= 0.04f)
    {
        if (s_driftHadSnow) ClearDrifts();
        return;
    }
    s_driftHadSnow = true;
    const float now = gpGlobals->curtime;
    if (now < s_lastDriftTick) ClearDrifts();
    if (s_lastDriftTick >= 0 && now - s_lastDriftTick < 0.25f) return;
    const float dt = s_lastDriftTick < 0 ? 0.25f : clamp(now - s_lastDriftTick, 0.0f, 0.5f);
    s_lastDriftTick = now;
    s_driftHadSnow = true;

    const float temp = gabe_snow_temperature.GetFloat();
    Vector heading = Gabe_WeatherWind(now);
    heading.z = 0;
    const float mph = VectorNormalize(heading) / 17.6f;
    const float cap = GabeSnowDrift::Capacity(depth);
    const float mobility = clamp(GabeSnowDrift::Mobility(mph, temp, Gabe_IsSnowing(), dt) *
                                 gabe_snow_drift_strength.GetFloat(), 0.0f, 0.30f);
    const bool enabled = gabe_snow_drift_enabled.GetBool();

    // Initialize and update deposition/melting once per fixed-ish tick.
    // A one-cell halo supplies interpolation at the visible radius.
    const int simRange = MIN(MAX_RANGE + 1, range + 1);
    for (int dy = -simRange; dy <= simRange; ++dy)
        for (int dx = -simRange; dx <= simRange; ++dx)
        {
            const int x = cx + dx, y = cy + dy;
            SnowCell& cell = Cell(x, y);
            if (!DriftCell(cell, x, y, band)) continue;
            if (cell.driftEpoch != s_driftEpoch)
            {
                cell.driftEpoch = s_driftEpoch;
                SnowMemory* m=SnowMemoryAt(x,y,DriftGroundZ(cell),false);
                cell.driftMass=m?m->mass:0;
                cell.driftBase=m?m->base:0;
                cell.driftShelter=m?m->shelter:0;
            }
            cell.driftMass = enabled
                ? GabeSnowDrift::UpdateMass(cell.driftMass, cell.driftBase, depth, DriftNormalZ(cell))
                : GabeSnowDrift::UpdateMass(0, 0, depth, DriftNormalZ(cell));
            cell.driftBase = depth;
            cell.driftDelta = 0;
        }
    if (!enabled)
    {
        for(int dy=-simRange;dy<=simRange;++dy)
            for(int dx=-simRange;dx<=simRange;++dx)
            {
                SnowCell& c=Cell(cx+dx,cy+dy);
                if(DriftCell(c,cx+dx,cy+dy,band))RememberSnow(c);
            }
        return;
    }

    // Re-probe upwind shelter on a bounded round-robin schedule, spending
    // three quarters of the ray budget close to the viewer. No per-vertex traces.
    if (mph > 1.0f)
    {
        const int budget = gabe_snow_drift_shelter_budget.GetInt();
        const int nearRange = MIN(12, simRange);
        for (int k = 0; k < budget; ++k)
        {
            const int r = k % 4 == 0 ? simRange : nearRange;
            const unsigned int w = 2u * r + 1u;
            const unsigned int index = (s_driftRayCursor * 131u + 17u) % (w*w);
            ++s_driftRayCursor;
            const int x = cx + (int)(index % w) - r, y = cy + (int)(index / w) - r;
            SnowCell& c = Cell(x, y);
            if (DriftCell(c, x, y, band) && c.driftEpoch == s_driftEpoch)
                c.driftShelter = GabeSnowDrift::Mix(c.driftShelter, DriftShelter(c, heading), 0.65f);
        }
    }

    // Synchronous mass transfers use pending deltas, not an in-place conveyor.
    // Directional flux goes to downwind neighbors. Adjacent snowbanks also
    // relax under gravity; shelter reduces scouring and encourages drifting.
    const float axisTotal = fabsf(heading.x) + fabsf(heading.y);
    const int sx = heading.x < 0 ? -1 : 1, sy = heading.y < 0 ? -1 : 1;
    for (int dy = -range; dy <= range; ++dy)
        for (int dx = -range; dx <= range; ++dx)
        {
            const int x = cx + dx, y = cy + dy;
            if (dx*dx + dy*dy > range*range) continue;
            SnowCell& a = Cell(x, y);
            if (!DriftCell(a, x, y, band) || a.driftEpoch != s_driftEpoch) continue;
            if (mobility > 0.0f && axisTotal > 0.001f)
            {
                const int wx[2] = { sx, 0 }, wy[2] = { 0, sy };
                const float weights[2] = { fabsf(heading.x)/axisTotal, fabsf(heading.y)/axisTotal };
                for (int j = 0; j < 2; ++j)
                {
                    const int tx = dx + wx[j], ty = dy + wy[j];
                    if (tx*tx + ty*ty > range*range || weights[j] <= 0.0f) continue;
                    SnowCell& b = Cell(x+wx[j], y+wy[j]);
                    if (!DriftCell(b, x+wx[j], y+wy[j], band) || b.driftEpoch != s_driftEpoch) continue;
                    if(fabsf(DriftGroundZ(b)-DriftGroundZ(a))>24.0f)continue;
                    MoveDrift(a, b, GabeSnowDrift::WindRequest(a.driftMass, mobility, weights[j],
                              a.driftShelter, b.driftShelter, DriftGroundZ(b) - DriftGroundZ(a)), cap);
                }
            }
            const int gx[2] = { 1, 0 }, gy[2] = { 0, 1 };
            for (int j = 0; j < 2; ++j)
            {
                const int tx = dx + gx[j], ty = dy + gy[j];
                if (tx*tx + ty*ty > range*range) continue;
                SnowCell& b = Cell(x+gx[j], y+gy[j]);
                if (!DriftCell(b, x+gx[j], y+gy[j], band) || b.driftEpoch != s_driftEpoch) continue;
                const float groundDiff = DriftGroundZ(a) - DriftGroundZ(b);
                // Avoid pouring snow between separate levels or over cliffs.
                if (fabsf(groundDiff) > 24.0f) continue;
                const float diff = groundDiff + a.driftMass - b.driftMass;
                const float amount = GabeSnowDrift::SettleRequest(diff, dt, temp);
                if (diff > 0) MoveDrift(a, b, amount, cap);
                else MoveDrift(b, a, amount, cap);
            }
        }
    for (int dy = -range; dy <= range; ++dy)
        for (int dx = -range; dx <= range; ++dx)
        {
            if (dx*dx + dy*dy > range*range) continue;
            SnowCell& c = Cell(cx+dx, cy+dy);
            if (DriftCell(c, cx+dx, cy+dy, band) && c.driftEpoch == s_driftEpoch)
            {
                c.driftMass = clamp(c.driftMass + c.driftDelta, 0.0f, cap);
                // Do not relax to a camera-dependent baseline near the edge.
                // The active simulation freezes when it streams out.
            }
        }
    // Commit all sampled cells, including the interpolation halo, after flux.
    for(int dy=-simRange;dy<=simRange;++dy)
        for(int dx=-simRange;dx<=simRange;++dx)
        {
            SnowCell& c=Cell(cx+dx,cy+dy);
            if(DriftCell(c,cx+dx,cy+dy,band))RememberSnow(c);
        }

}

// Continuous field sampled at world-space vertices. All adjacent cells use
// the same four center samples, including at edges regardless of tessellation.
static float DriftShape(const Vector& p, int band, float depth)
{
    const float gx = p.x / CELL_SIZE - 0.5f, gy = p.y / CELL_SIZE - 0.5f;
    const int ix = (int)floorf(gx), iy = (int)floorf(gy);
    const float u = gx - ix, v = gy - iy;
    float mass = 0, valid = 0;
    for (int j = 0; j < 2; ++j)
        for (int i = 0; i < 2; ++i)
        {
            const float weight = (i ? u : 1.0f-u) * (j ? v : 1.0f-v);
            const SnowCell& c = Cell(ix+i, iy+j);
            if (!DriftCell(c, ix+i, iy+j, band)) continue;
            // Reject separate levels even within the same 128-unit band.
            if (fabsf(DriftGroundZ(c) - p.z) > CELL_SIZE + 8.0f) continue;
            valid += weight;
            mass += weight * DriftMass(c, depth);
        }
    // A traced valid tile is real ground all the way to its boundary.
    // Do not erase its snow merely because a neighboring tile failed
    // the planar test or belongs to another elevation.
    return valid>0.0001f ? GabeSnowDrift::ShapeDepth(mass/valid,1.0f,p.x,p.y) : -0.3f;
}
