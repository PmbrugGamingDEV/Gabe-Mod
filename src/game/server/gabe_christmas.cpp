// Gabe-Mod: server-only seasonal decorations for Source SDK 2013 MP.
// Compile in server.dll. Depends on the existing GABE_SHARED.H holiday API.
#include "cbase.h"
#include "GABE_SHARED.H"
#include "igamesystem.h"
#include "filesystem.h"
#include "engine/ivmodelinfo.h"
#include "Sprite.h"
#include "tier1/utlvector.h"
#include "tier0/memdbgon.h"

namespace
{
    ConVar gabe_christmas("gabe_christmas", "-1", FCVAR_NOTIFY, "-1 follows holiday, 0 off, 1 force Christmas.", true, -1, true, 1);
    ConVar gabe_christmas_trees("gabe_christmas_trees", "1", 0, "Automatically place decorated trees.", true, 0, true, 1);
    ConVar gabe_christmas_presents("gabe_christmas_presents", "1", 0, "Automatically place physical presents.", true, 0, true, 1);
    ConVar gabe_christmas_lights("gabe_christmas_lights", "1", 0, "Enable decorative bulbs.", true, 0, true, 1);
    ConVar gabe_christmas_blink("gabe_christmas_blink", "1", 0, "Animate tree/string lights.", true, 0, true, 1);
    ConVar gabe_christmas_max_trees("gabe_christmas_max_trees", "4", 0, "Automatic trees per map.", true, 0, true, 8);
    ConVar gabe_christmas_max_gifts("gabe_christmas_max_gifts", "16", 0, "Automatic presents per map.", true, 0, true, 32);
    ConVar gabe_christmas_tree_model("gabe_christmas_tree_model", "models/props_foliage/tree_pine01.mdl", 0, "Preferred tree model; reload map after changing.");
    ConVar gabe_christmas_gift_model("gabe_christmas_gift_model", "models/gabe/christmas/present.mdl", 0, "Preferred gift model; reload map after changing.");
    enum { MAX_TREES = 12, MAX_GIFTS = 48, MAX_LIGHTS = 256 };
    const char* BULB = "sprites/gabe_christmas_bulb.vmt";
    const char* BOW = "sprites/gabe_christmas_bow.vmt";
    const int COLORS[][3] = { { 255,55,55 },{ 75,255,90 },{ 255,215,65 },{ 70,155,255 },{ 255,90,230 },{ 255,235,190 } };
    struct Light { CHandle<CSprite> sprite; int color, phase; };
    struct Gift { EHANDLE box; CHandle<CSprite> bow; };
    struct Tree { EHANDLE tree; Vector ground; bool owned; int gifts; };

    bool Admin()
    {
        if (UTIL_IsCommandIssuedByServerAdmin())return true;
        Warning("Christmas placement requires server host/RCON.\n"); return false;
    }
    bool HolidayActive()
    {
        const int mode = gabe_christmas.GetInt();
        return mode == 1 || (mode == -1 && GabeEvents_IsActive(HOLIDAY_CHRISTMAS));
    }
    void Trace(const Vector& a, const Vector& b, unsigned int mask, CBaseEntity* skip, trace_t& tr)
    {
        UTIL_TraceLine(a, b, mask, skip, COLLISION_GROUP_NONE, &tr);
    }
    bool ClearHull(const Vector& p, const Vector& mins, const Vector& maxs, CBaseEntity* skip = NULL)
    {
        trace_t tr; UTIL_TraceHull(p, p, mins, maxs, MASK_SOLID, skip, COLLISION_GROUP_NONE, &tr);
        return !tr.startsolid && !tr.allsolid && tr.fraction >= 1.0f;
    }
    bool Ground(const Vector& around, Vector& ground, bool requireSky)
    {
        trace_t tr; Trace(around + Vector(0, 0, 96), around - Vector(0, 0, 384), MASK_SOLID_BRUSHONLY, NULL, tr);
        if (tr.startsolid || tr.allsolid || tr.fraction >= 1.0f || tr.plane.normal.z < 0.88f || (tr.surface.flags & SURF_SKY))return false;
        ground = tr.endpos + Vector(0, 0, 2);
        if (enginetrace->GetPointContents(ground + Vector(0, 0, 8)) & CONTENTS_WATER)return false;
        if (requireSky)
        {
            trace_t sky; Trace(ground + Vector(0, 0, 48), ground + Vector(0, 0, 8192), MASK_SOLID_BRUSHONLY, NULL, sky);
            if (sky.startsolid || sky.allsolid || (sky.fraction < 1.0f && !(sky.surface.flags & (SURF_SKY | SURF_SKY2D))))return false;
        }
        return true;
    }
    bool LookTrace(CBasePlayer* player, trace_t& tr, float dist = 1024.0f)
    {
        if (!player)return false;
        Vector dir; player->EyeVectors(&dir);
        Trace(player->EyePosition(), player->EyePosition() + dir * dist, MASK_SOLID, player, tr);
        return !tr.startsolid && tr.fraction < 1.0f;
    }
    bool ValidModel(const char* path)
    {
        return path && *path && !Q_strnicmp(path, "models/", 7) && filesystem->FileExists(path, "GAME");
    }
    bool Bounds(int index, Vector& mins, Vector& maxs)
    {
        const model_t* m = index > 0 ? modelinfo->GetModel(index) : NULL;
        if (!m)return false;
        modelinfo->GetModelBounds(m, mins, maxs);
        return maxs.z - mins.z > 1.0f;
    }

    class CGabeChristmas : public CAutoGameSystemPerFrame
    {
    public:
        CGabeChristmas() :CAutoGameSystemPerFrame("GabeChristmas"), m_ready(false), m_active(false),
            m_next(0), m_blink(0), m_treeIndex(0), m_giftIndex(0), m_totalGifts(0), m_autoTrees(0), m_autoGifts(0), m_cursor(1)
        {
            m_treeModel[0] = m_giftModel[0] = 0; m_bulb = BULB; m_bow = BOW;
        }
        virtual void LevelInitPreEntity()
        {
            m_trees.RemoveAll(); m_gifts.RemoveAll(); m_lights.RemoveAll();
            m_ready = false; m_active = false; m_totalGifts = m_autoTrees = m_autoGifts = 0; m_cursor = 1;
            m_treeModel[0] = m_giftModel[0] = 0; m_treeIndex = m_giftIndex = 0;
            const char* trees[] = { gabe_christmas_tree_model.GetString(),"models/props_foliage/tree_pine01.mdl",
                "models/props_foliage/tree_pine02.mdl","models/props_foliage/tree_pine03.mdl","models/props_foliage/tree_pine04.mdl",
                "models/gabe/christmas/tree.mdl" };
            for (int i = 0; i < ARRAYSIZE(trees); ++i)
                if (ValidModel(trees[i]))
                {
                    Q_strncpy(m_treeModel, trees[i], sizeof(m_treeModel)); m_treeIndex = CBaseEntity::PrecacheModel(m_treeModel); break;
                }
            const char* gifts[] = { gabe_christmas_gift_model.GetString(),"models/props_junk/wood_crate001a.mdl","models/props_junk/wood_crate002a.mdl" };
            for (int i = 0; i < ARRAYSIZE(gifts); ++i)
                if (ValidModel(gifts[i]))
                {
                    Q_strncpy(m_giftModel, gifts[i], sizeof(m_giftModel)); m_giftIndex = CBaseEntity::PrecacheModel(m_giftModel); break;
                }
            m_bulb = filesystem->FileExists("materials/sprites/gabe_christmas_bulb.vmt", "GAME") ? BULB : "sprites/glow01.vmt";
            m_bow = filesystem->FileExists("materials/sprites/gabe_christmas_bow.vmt", "GAME") ? BOW : NULL;
            CBaseEntity::PrecacheModel(m_bulb);
            if (m_bow)CBaseEntity::PrecacheModel(m_bow);
        }
        virtual void LevelInitPostEntity()
        {
            m_ready = true; m_next = gpGlobals->curtime + 2; m_blink = gpGlobals->curtime;
            Msg("Gabe Christmas: tree %s, gift %s. gabe_christmas_status for details.\n",
                m_treeModel[0] ? m_treeModel : "MISSING", m_giftModel[0] ? m_giftModel : "MISSING");
        }
        virtual void LevelShutdownPreEntity()
        {
            m_ready = false; m_active = false; m_trees.RemoveAll(); m_gifts.RemoveAll(); m_lights.RemoveAll();
        }
        void Clear()
        {
            for (int i = 0; i < m_lights.Count(); ++i)if (m_lights[i].sprite.Get())UTIL_Remove(m_lights[i].sprite.Get());
            for (int i = 0; i < m_gifts.Count(); ++i)
            {
                if (m_gifts[i].bow.Get())UTIL_Remove(m_gifts[i].bow.Get());
                if (m_gifts[i].box.Get())UTIL_Remove(m_gifts[i].box.Get());
            }
            for (int i = 0; i < m_trees.Count(); ++i)
                if (m_trees[i].owned && m_trees[i].tree.Get())UTIL_Remove(m_trees[i].tree.Get());
            m_lights.RemoveAll(); m_gifts.RemoveAll(); m_trees.RemoveAll();
            m_totalGifts = m_autoTrees = m_autoGifts = 0; m_next = gpGlobals->curtime + 3;
        }
        bool Ready()const { return m_ready && HolidayActive(); }
        virtual void FrameUpdatePostEntityThink()
        {
            if (!m_ready)return;
            bool active = HolidayActive();
            if (!active)
            {
                if (m_active || m_trees.Count() || m_gifts.Count() || m_lights.Count())Clear();
                m_active = false; return;
            }
            if (!m_active) { m_active = true; m_next = gpGlobals->curtime + 1; }
            float now = gpGlobals->curtime;
            if (now >= m_blink)
            {
                m_blink = now + 0.35f;
                for (int i = m_lights.Count() - 1; i >= 0; --i)
                {
                    Light& l = m_lights[i]; CSprite* sp = l.sprite.Get();
                    if (!sp) { m_lights.FastRemove(i); continue; }
                    const int* c = COLORS[l.color];
                    bool on = gabe_christmas_lights.GetBool();
                    int alpha = on ? (gabe_christmas_blink.GetBool() ? (int)(170 + 75 * (0.5f + 0.5f * sinf(now * 2.2f + l.phase))) : 225) : 0;
                    sp->SetTransparency(kRenderTransAdd, c[0], c[1], c[2], alpha, kRenderFxNone);
                }
            }
            if (now < m_next)return;
            m_next = now + 2.5f;
            // Limit work and never repeat a map's automatic gift budget after opening.
            for (int i = m_gifts.Count() - 1; i >= 0; --i)
                if (!m_gifts[i].box.Get())
                {
                    if (m_gifts[i].bow.Get())UTIL_Remove(m_gifts[i].bow.Get()); m_gifts.FastRemove(i);
                }
            for (int i = m_trees.Count() - 1; i >= 0; --i)
                if (!m_trees[i].tree.Get())m_trees.FastRemove(i);
            if (gabe_christmas_trees.GetBool() && m_autoTrees < gabe_christmas_max_trees.GetInt())
                AutoTree();
            if (gabe_christmas_presents.GetBool() && m_autoGifts < gabe_christmas_max_gifts.GetInt())
                AutoGift();
        }
        void Status()
        {
            Msg("Christmas active %d | holiday %s | mode %d | trees %d (automatic %d) | gifts %d (opened/placed budget %d) | lights %d\n",
                HolidayActive() ? 1 : 0, GabeEvents_GetHolidayName(), gabe_christmas.GetInt(),
                m_trees.Count(), m_autoTrees, m_gifts.Count(), m_totalGifts, m_lights.Count());
            Msg("Tree model: %s; Gift model: %s; bulb: %s; bow: %s\n",
                m_treeModel[0] ? m_treeModel : "MISSING", m_giftModel[0] ? m_giftModel : "MISSING", m_bulb, m_bow ? m_bow : "MISSING");
        }
        void ManualTree(CBasePlayer* p)
        {
            trace_t tr; Vector g;
            if (!Ready() || !LookTrace(p, tr) || !Ground(tr.endpos, g, false) || !CreateTree(g))
                Warning("Could not place tree: enable Christmas, aim at clear ground, and check model/status.\n");
        }
        void ManualGift(CBasePlayer* p)
        {
            trace_t tr; Vector g;
            if (!Ready() || !LookTrace(p, tr) || !Ground(tr.endpos, g, false) || !CreateGift(g))
                Warning("Could not place present: enable Christmas, aim at clear ground, and check model/status.\n");
        }
        void Decorate(CBasePlayer* p)
        {
            trace_t tr;
            if (!Ready() || !LookTrace(p, tr) || !tr.m_pEnt || tr.m_pEnt->IsWorld() || tr.m_pEnt->IsPlayer() || tr.m_pEnt->IsNPC())
            {
                Warning("Aim at an existing dynamic tree/prop. Baked map static props cannot be parented.\n"); return;
            }
            CBaseEntity* e = tr.m_pEnt;
            if (m_trees.Count() >= MAX_TREES)return;
            for (int i = 0; i < m_trees.Count(); ++i)if (m_trees[i].tree.Get() == e)return;
            Vector mins, maxs;
            if (!Bounds(e->GetModelIndex(), mins, maxs))return;
            Tree t; t.tree = e; t.owned = false; t.gifts = 0; t.ground = e->GetAbsOrigin() + Vector(0, 0, mins.z);
            m_trees.AddToTail(t); DecorateTree(e, mins, maxs);
        }
        void ManualString(CBasePlayer* p)
        {
            trace_t tr;
            if (!Ready() || !LookTrace(p, tr) || !gabe_christmas_lights.GetBool())return;
            Vector center = tr.endpos + tr.plane.normal * 5;
            Vector right; CrossProduct(tr.plane.normal, Vector(0, 0, 1), right);
            if (VectorNormalize(right) < 0.01f) { p->EyeVectors(NULL, &right); right.z = 0; VectorNormalize(right); }
            if (right.LengthSqr() < 0.1f)return;
            String(center - right * 90, center + right * 90, NULL);
        }
        void Open(CBasePlayer* p)
        {
            trace_t tr;
            if (!Ready() || !p || !p->IsAlive() || !LookTrace(p, tr, 110.0f))return;
            for (int i = 0; i < m_gifts.Count(); ++i)
            {
                Gift& g = m_gifts[i]; if (!g.box.Get() || g.box.Get() != tr.m_pEnt)continue;
                if (g.bow.Get())UTIL_Remove(g.bow.Get());
                UTIL_Remove(g.box.Get()); m_gifts.FastRemove(i);
                const int hp = MIN(p->GetMaxHealth(), p->GetHealth() + 25);
                if (p->GetHealth() < p->GetMaxHealth())p->SetHealth(hp);
                else { p->GiveAmmo(24, "Pistol", true); p->GiveAmmo(30, "SMG1", true); }
                ClientPrint(p, HUD_PRINTCENTER, "Merry Christmas! Present opened.");
                return;
            }
        }
    private:
        bool m_ready, m_active;
        float m_next, m_blink;
        int m_treeIndex, m_giftIndex, m_totalGifts, m_autoTrees, m_autoGifts, m_cursor;
        char m_treeModel[256], m_giftModel[256];
        const char* m_bulb, * m_bow;
        CUtlVector<Tree> m_trees;
        CUtlVector<Gift> m_gifts;
        CUtlVector<Light> m_lights;

        CBasePlayer* NextPlayer()
        {
            for (int i = 0; i < gpGlobals->maxClients; ++i)
            {
                int n = m_cursor++; if (m_cursor > gpGlobals->maxClients)m_cursor = 1;
                CBasePlayer* p = UTIL_PlayerByIndex(n); if (p && p->IsAlive())return p;
            }
            return NULL;
        }
        void Bulb(const Vector& pos, int color, float scale, CBaseEntity* parent)
        {
            if (!gabe_christmas_lights.GetBool() || m_lights.Count() >= MAX_LIGHTS)return;
            CSprite* sp = CSprite::SpriteCreate(m_bulb, pos, false); if (!sp)return;
            sp->SetScale(scale);
            const int* c = COLORS[color % ARRAYSIZE(COLORS)];
            sp->SetTransparency(kRenderTransAdd, c[0], c[1], c[2], 225, kRenderFxNone);
            if (parent)sp->SetParent(parent);
            Light l; l.sprite = sp; l.color = color % ARRAYSIZE(COLORS); l.phase = random->RandomInt(0, 20);
            m_lights.AddToTail(l);
        }
        void DecorateTree(CBaseEntity* e, const Vector& mins, const Vector& maxs)
        {
            const float height = maxs.z - mins.z;
            const float rx = MAX(8.0f, (maxs.x - mins.x) * 0.5f);
            const float ry = MAX(8.0f, (maxs.y - mins.y) * 0.5f);
            const float cx = (mins.x + maxs.x) * 0.5f, cy = (mins.y + maxs.y) * 0.5f;
            // Spiral bands tapered to the crown. Model silhouettes vary.
            for (int i = 0; i < 30; ++i)
            {
                float t = float(i) / 29.0f, z = 0.20f + t * 0.72f;
                float angle = t * 5.4f * 2 * M_PI;
                float taper = 1.12f - 0.85f * t;
                Vector local(cx + cosf(angle) * rx * taper, cy + sinf(angle) * ry * taper, mins.z + height * z);
                Vector world; VectorTransform(local, e->EntityToWorldTransform(), world);
                Bulb(world, i % ARRAYSIZE(COLORS), 0.15f, e);
            }
            Vector top; VectorTransform(Vector(cx, cy, maxs.z + 5), e->EntityToWorldTransform(), top);
            Bulb(top, 2, 0.34f, e);
        }
        void String(const Vector& a, const Vector& b, CBaseEntity* parent)
        {
            for (int i = 0; i < 13; ++i)
            {
                float t = float(i) / 12.0f;
                Vector pos = a + (b - a) * t; pos.z -= sinf(t * M_PI) * 15.0f;
                Bulb(pos, i % ARRAYSIZE(COLORS), 0.13f, parent);
            }
        }
        bool CreateTree(const Vector& ground)
        {
            if (m_trees.Count() >= MAX_TREES)return false;
            Vector mins, maxs; if (!Bounds(m_treeIndex, mins, maxs))return false;
            for (int i = 0; i < m_trees.Count(); ++i)
                if ((m_trees[i].ground - ground).LengthSqr() < 200 * 200)return false;
            Vector origin = ground - Vector(0, 0, mins.z);
            // A smaller trunk footprint plus the full height checks a real open column.
            if (!ClearHull(ground + Vector(0, 0, 2), Vector(-28, -28, 0), Vector(28, 28, MAX(32.0f, maxs.z - mins.z))))return false;
            CBaseEntity* e = CreateEntityByName("prop_dynamic_override"); if (!e)return false;
            e->KeyValue("model", m_treeModel); e->KeyValue("solid", "0");
            e->SetAbsOrigin(origin); e->SetAbsAngles(QAngle(0, 0, 0));
            if (DispatchSpawn(e) < 0)return false;
            e->Activate();
            Tree t; t.tree = e; t.ground = ground; t.owned = true; t.gifts = 0;
            m_trees.AddToTail(t); DecorateTree(e, mins, maxs);
            return true;
        }
        bool CreateGift(const Vector& ground)
        {
            if (m_gifts.Count() >= MAX_GIFTS)return false;
            Vector mins, maxs; if (!Bounds(m_giftIndex, mins, maxs))return false;
            Vector origin = ground - Vector(0, 0, mins.z) + Vector(0, 0, 3);
            if (!ClearHull(origin, mins, maxs))return false;
            CBaseEntity* e = CreateEntityByName("prop_physics_override"); if (!e)return false;
            e->KeyValue("model", m_giftModel);
            e->SetAbsOrigin(origin); e->SetAbsAngles(QAngle(0, 0, 0));
            if (DispatchSpawn(e) < 0)return false;
            e->Activate();
            if (!e->VPhysicsGetObject()) { UTIL_Remove(e); return false; }
            int color = random->RandomInt(0, 2);
            const int* c = COLORS[color];
            const bool custom = !Q_stricmp(m_giftModel, "models/gabe/christmas/present.mdl");
            if (!custom)e->SetRenderColor(c[0], c[1], c[2]);
            Gift g; g.box = e; g.bow = NULL;
            if (m_bow && !custom)
            {
                CSprite* bow = CSprite::SpriteCreate(m_bow, origin + Vector(0, 0, maxs.z + 2), false);
                if (bow) { bow->SetScale(0.48f); bow->SetTransparency(kRenderTransAlpha, 255, 255, 255, 255, kRenderFxNone); bow->SetParent(e); g.bow = bow; }
            }
            m_gifts.AddToTail(g); ++m_totalGifts; return true;
        }
        void AutoTree()
        {
            CBasePlayer* p = NextPlayer(); if (!p || m_treeIndex <= 0)return;
            for (int i = 0; i < 6; ++i)
            {
                float a = random->RandomFloat(0, 2 * M_PI), r = random->RandomFloat(220, 600);
                Vector candidate = p->GetAbsOrigin() + Vector(cosf(a) * r, sinf(a) * r, 0), g;
                if (!Ground(candidate, g, true))continue;
                if (CreateTree(g)) { ++m_autoTrees; return; }
            }
        }
        void AutoGift()
        {
            if (m_giftIndex <= 0)return;
            Vector center; int tree = -1;
            for (int i = 0; i < m_trees.Count(); ++i)
                if (m_trees[i].tree.Get() && m_trees[i].gifts < 5) { tree = i; break; }
            if (tree >= 0)center = m_trees[tree].ground;
            else
            {
                CBasePlayer* p = NextPlayer(); if (!p)return; center = p->GetAbsOrigin();
            }
            for (int i = 0; i < 6; ++i)
            {
                float a = random->RandomFloat(0, 2 * M_PI), r = random->RandomFloat(tree >= 0 ? 60 : 160, tree >= 0 ? 150 : 300);
                Vector g, candidate = center + Vector(cosf(a) * r, sinf(a) * r, 0);
                if (Ground(candidate, g, true) && CreateGift(g))
                {
                    ++m_autoGifts; if (tree >= 0)++m_trees[tree].gifts; return;
                }
            }
        }
    };
    CGabeChristmas g_Christmas;
}

CON_COMMAND_F(gabe_christmas_status, "Report holiday, active decorations and models.", FCVAR_GAMEDLL)
{
    g_Christmas.Status();
}
CON_COMMAND_F(gabe_christmas_clear, "Remove generated decorations; set gabe_christmas 0 to keep them off.", FCVAR_GAMEDLL)
{
    if (Admin())g_Christmas.Clear();
}
CON_COMMAND_F(gabe_christmas_place_tree, "Place decorated tree at crosshair (host).", FCVAR_GAMEDLL)
{
    if (Admin())g_Christmas.ManualTree(UTIL_GetCommandClient());
}
CON_COMMAND_F(gabe_christmas_place_gift, "Place a physical present at crosshair (host).", FCVAR_GAMEDLL)
{
    if (Admin())g_Christmas.ManualGift(UTIL_GetCommandClient());
}
CON_COMMAND_F(gabe_christmas_decorate, "Decorate a dynamic prop with lights (host).", FCVAR_GAMEDLL)
{
    if (Admin())g_Christmas.Decorate(UTIL_GetCommandClient());
}
CON_COMMAND_F(gabe_christmas_light_string, "Place a string of bulbs on an aimed surface (host).", FCVAR_GAMEDLL)
{
    if (Admin())g_Christmas.ManualString(UTIL_GetCommandClient());
}
CON_COMMAND_F(gabe_christmas_open, "Open a nearby aimed Christmas present.", FCVAR_GAMEDLL)
{
    g_Christmas.Open(UTIL_GetCommandClient());
}
