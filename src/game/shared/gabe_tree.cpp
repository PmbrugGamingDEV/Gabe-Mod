#include "cbase.h"
#include "gabe_tree_shared.h"

#include "tier0/memdbgon.h"

ConVar gabe_tree_growthrate(
    "gabe_tree_growthrate", "1",
    FCVAR_ARCHIVE,
    "Procedural tree growth speed.",
    true, 0.0f, false, 0.0f
);

ConVar gabe_tree_growthinterval(
    "gabe_tree_growthinterval", "0.25",
    FCVAR_ARCHIVE
);

class CGabeTree : public CBaseEntity
{
public:
    DECLARE_CLASS(CGabeTree, CBaseEntity);
    DECLARE_SERVERCLASS();
    DECLARE_DATADESC();

    void Spawn();
    void Precache();
    void GrowthThink();

    void InputGrow(inputdata_t& inputdata);
    void InputSetAge(inputdata_t& inputdata);

    virtual int UpdateTransmitState()
    {
        return SetTransmitState(FL_EDICT_ALWAYS);
    }

    CNetworkVar(float, m_flTreeAge);
    CNetworkVar(int, m_iTreeSeed);
};

LINK_ENTITY_TO_CLASS(gabe_tree, CGabeTree);

IMPLEMENT_SERVERCLASS_ST(CGabeTree, DT_GabeTree)
SendPropFloat(
    SENDINFO(m_flTreeAge),
    16, 0,
    0.0f, GABE_TREE_MAX_AGE
),
SendPropInt(
    SENDINFO(m_iTreeSeed),
    31, SPROP_UNSIGNED
),
END_SEND_TABLE()

BEGIN_DATADESC(CGabeTree)

DEFINE_FIELD(m_flTreeAge, FIELD_FLOAT),
DEFINE_FIELD(m_iTreeSeed, FIELD_INTEGER),

DEFINE_THINKFUNC(GrowthThink),

DEFINE_INPUTFUNC(
    FIELD_VOID, "Grow", InputGrow
),

DEFINE_INPUTFUNC(
    FIELD_FLOAT, "SetAge", InputSetAge
),

END_DATADESC()

void CGabeTree::Precache()
{
    BaseClass::Precache();

    PrecacheModel("models/props_junk/PopCan01a.mdl");
}

void CGabeTree::Spawn()
{
    Precache();

    SetModel("models/props_junk/PopCan01a.mdl");

    RemoveEffects(EF_NODRAW);

    SetSolid(SOLID_NONE);
    SetMoveType(MOVETYPE_NONE);

    SetCollisionBounds(
        Vector(-256, -256, 0),
        Vector(256, 256, GABE_TREE_MAX_HEIGHT)
    );

    m_flTreeAge = 0.5f;
    m_iTreeSeed = RandomInt(1, 1000000000);

    SetThink(&CGabeTree::GrowthThink);

    SetNextThink(
        gpGlobals->curtime + 0.25f
    );
}

void CGabeTree::GrowthThink()
{
    float flInterval = MAX(
        0.05f,
        gabe_tree_growthinterval.GetFloat()
    );

    if (m_flTreeAge < GABE_TREE_MAX_AGE)
    {
        m_flTreeAge = MIN(
            GABE_TREE_MAX_AGE,
            m_flTreeAge +
            gabe_tree_growthrate.GetFloat() *
            flInterval
        );
    }

    SetNextThink(
        gpGlobals->curtime + flInterval
    );
}

void CGabeTree::InputGrow(inputdata_t& inputdata)
{
    m_flTreeAge = MIN(
        GABE_TREE_MAX_AGE,
        m_flTreeAge + 10.0f
    );
}

void CGabeTree::InputSetAge(inputdata_t& inputdata)
{
    m_flTreeAge = clamp(
        inputdata.value.Float(),
        0.0f,
        GABE_TREE_MAX_AGE
    );
}

CON_COMMAND(
    gabe_tree_plant,
    "Plant a procedural cottonwood tree."
)
{
    CBasePlayer* pPlayer = UTIL_GetCommandClient();

    if (!pPlayer)
        return;

    Vector vecForward;

    pPlayer->EyeVectors(&vecForward);

    trace_t tr;

    UTIL_TraceLine(
        pPlayer->EyePosition(),
        pPlayer->EyePosition() +
        vecForward * 4096.0f,
        MASK_SOLID,
        pPlayer,
        COLLISION_GROUP_NONE,
        &tr
    );

    if (!tr.DidHit() || tr.startsolid)
        return;

    CGabeTree* pTree =
        static_cast<CGabeTree*>(
            CreateEntityByName("gabe_tree")
            );

    if (!pTree)
        return;

    pTree->SetAbsOrigin(tr.endpos);
    pTree->SetAbsAngles(vec3_angle);

    DispatchSpawn(pTree);
    pTree->Activate();
}