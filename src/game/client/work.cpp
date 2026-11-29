#include "cbase.h"
#include "gabe_tree_shared.h"

#include "materialsystem/imaterialsystem.h"
#include "materialsystem/imaterial.h"
#include "materialsystem/imesh.h"

#include "model_types.h"
#include "engine/iclientleafsystem.h"
#include "tier0/memdbgon.h"


class C_GabeTree : public C_BaseEntity
{
public:
    DECLARE_CLASS(C_GabeTree, C_BaseEntity);
    DECLARE_CLIENTCLASS();

    C_GabeTree();

    virtual void OnDataChanged(
        DataUpdateType_t updateType
    );

    virtual bool ShouldDraw()
    {
        return true;
    }

    virtual int DrawModel(int flags);

    virtual RenderGroup_t GetRenderGroup()
    {
        return RENDER_GROUP_OPAQUE_ENTITY;
    }

    virtual void GetRenderBounds(
        Vector& mins,
        Vector& maxs
    );

private:

    void GenerateTree();

    void AddBranch(
        const Vector& start,
        const Vector& end,
        float startRadius,
        float endRadius,
        int generation
    );

    void DrawCylinder(
        IMatRenderContext* pContext,
        const GabeTreeBranch_t& branch,
        int sides
    );

    void DrawLeaves(
        IMatRenderContext* pContext,
        const GabeTreeBranch_t& branch
    );

    float TreeRandom();

    float m_flTreeAge;
    int m_iTreeSeed;

    unsigned int m_iRandomState;

    CUtlVector<GabeTreeBranch_t> m_Branches;

    IMaterial* m_pBarkMaterial;
    IMaterial* m_pLeafMaterial;

    float m_flLastGeneratedAge;
};

IMPLEMENT_CLIENTCLASS_DT(
    C_GabeTree,
    DT_GabeTree,
    CGabeTree
)
RecvPropFloat(RECVINFO(m_flTreeAge)),
RecvPropInt(RECVINFO(m_iTreeSeed)),
END_RECV_TABLE()


C_GabeTree::C_GabeTree()
{
    m_flTreeAge = 0.0f;
    m_iTreeSeed = 1;

    m_iRandomState = 1;

    m_pBarkMaterial = NULL;
    m_pLeafMaterial = NULL;

    m_flLastGeneratedAge = -1.0f;
}

float C_GabeTree::TreeRandom()
{
    m_iRandomState =
        m_iRandomState * 1664525u +
        1013904223u;

    return float(
        m_iRandomState & 0x00FFFFFF
        ) / 16777215.0f;
}

void C_GabeTree::OnDataChanged(
    DataUpdateType_t updateType
)
{
    BaseClass::OnDataChanged(updateType);

    if (updateType == DATA_UPDATE_CREATED)
    {
        Msg("GabeTree CLIENT: Received entity %d\n", entindex());

        m_pBarkMaterial = materials->FindMaterial(
            "gabe/vegetation/bark",
            TEXTURE_GROUP_OTHER
        );

        m_pLeafMaterial = materials->FindMaterial(
            "gabe/vegetation/leaf",
            TEXTURE_GROUP_OTHER
        );

        GenerateTree();

        if (RenderHandle() == INVALID_CLIENT_RENDER_HANDLE)
        {
            ClientLeafSystem()->AddRenderable(
                this,
                RENDER_GROUP_OPAQUE_ENTITY
            );
        }

        DevMsg("GabeTree: Client entity created (index %d, age %.2f)\n",
            entindex(), m_flTreeAge);
    }

    if (fabs(
        m_flTreeAge - m_flLastGeneratedAge
    ) >= 0.25f)
    {
        GenerateTree();
    }
}

void C_GabeTree::GetRenderBounds(
    Vector& mins,
    Vector& maxs
)
{
    mins.Init(-512, -512, -16);
    maxs.Init(512, 512, GABE_TREE_MAX_HEIGHT + 128);
}

void C_GabeTree::AddBranch(
    const Vector& start,
    const Vector& end,
    float startRadius,
    float endRadius,
    int generation
)
{
    if (m_Branches.Count() >=
        GABE_TREE_MAX_BRANCHES)
    {
        return;
    }

    GabeTreeBranch_t branch;

    branch.vecStart = start;
    branch.vecEnd = end;

    branch.flStartRadius = startRadius;
    branch.flEndRadius = endRadius;

    branch.iGeneration = generation;

    m_Branches.AddToTail(branch);
}

void C_GabeTree::GenerateTree()
{
    m_Branches.RemoveAll();
    m_iRandomState = m_iTreeSeed;
    m_flLastGeneratedAge = m_flTreeAge;
    float maturity = m_flTreeAge / GABE_TREE_MAX_AGE;
    if (maturity < 0.0f) maturity = 0.0f;
    if (maturity > 1.0f) maturity = 1.0f;
    float height = 8.0f + (GABE_TREE_MAX_HEIGHT - 8.0f) * maturity;
    float radius = 0.4f + 20.0f * maturity;
    Vector previous;
    previous.Init(0.0f, 0.0f, 0.0f);
    for (int i = 0; i < 24; ++i)
    {
        float t0 = (float)i / 24.0f;
        float t1 = (float)(i + 1) / 24.0f;
        Vector next;
        next.x = sinf(t1 * 3.0f) * maturity * 8.0f;
        next.y = cosf(t1 * 4.0f) * maturity * 5.0f;
        next.z = t1 * height;
        float r0 = radius * (1.0f - t0);
        float r1 = radius * (1.0f - t1);
        if (r0 < 0.08f) r0 = 0.08f;
        if (r1 < 0.05f) r1 = 0.05f;
        AddBranch(previous, next, r0, r1, 0);
        float chance = TreeRandom();
        float angle = TreeRandom() * 6.2831853f;
        float lengthFactor = TreeRandom();
        float rise = TreeRandom();
        if (i > 4 && i < 22 && chance > 0.35f)
        {
            float growth = (maturity - t1 * 0.45f) * 2.0f;
            if (growth < 0.0f) growth = 0.0f;
            if (growth > 1.0f) growth = 1.0f;
            float length = (30.0f + lengthFactor * 170.0f) * growth;
            if (length > 2.0f)
            {
                Vector branchEnd;
                branchEnd.x = next.x + cosf(angle) * length;
                branchEnd.y = next.y + sinf(angle) * length;
                branchEnd.z = next.z + length * (0.3f + rise * 0.5f);
                float branchRadius = r1 * 0.4f;
                if (branchRadius < 0.1f) branchRadius = 0.1f;
                AddBranch(next, branchEnd, branchRadius, 0.05f, 1);
            }
        }
        previous.x = next.x;
        previous.y = next.y;
        previous.z = next.z;
    }
}

void C_GabeTree::DrawCylinder(
    IMatRenderContext* pContext,
    const GabeTreeBranch_t& branch,
    int sides
)
{
    if (!m_pBarkMaterial)
        return;

    Vector vecAxis =
        branch.vecEnd - branch.vecStart;

    if (VectorNormalize(vecAxis) < 0.001f)
        return;

    Vector vecRight;
    Vector vecUp;

    VectorVectors(
        vecAxis,
        vecRight,
        vecUp
    );

    pContext->Bind(m_pBarkMaterial);

    IMesh* pMesh =
        pContext->GetDynamicMesh();

    CMeshBuilder builder;

    builder.Begin(
        pMesh,
        MATERIAL_QUADS,
        sides
    );

    for (int i = 0; i < sides; i++)
    {
        float a0 =
            float(i) / sides * 2.0f * M_PI;

        float a1 =
            float(i + 1) / sides * 2.0f * M_PI;

        Vector n0 =
            vecRight * cosf(a0) +
            vecUp * sinf(a0);

        Vector n1 =
            vecRight * cosf(a1) +
            vecUp * sinf(a1);

        Vector vertices[4];

        vertices[0] =
            branch.vecStart +
            n0 * branch.flStartRadius;

        vertices[1] =
            branch.vecStart +
            n1 * branch.flStartRadius;

        vertices[2] =
            branch.vecEnd +
            n1 * branch.flEndRadius;

        vertices[3] =
            branch.vecEnd +
            n0 * branch.flEndRadius;

        for (int v = 0; v < 4; v++)
        {
            Vector pos =
                GetAbsOrigin() + vertices[v];

            Vector normal =
                (v == 0 || v == 3) ? n0 : n1;

            builder.Position3fv(pos.Base());
            builder.Normal3fv(normal.Base());

            builder.Color4ub(
                255, 255, 255, 255
            );

            builder.TexCoord2f(
                0,
                (v == 0 || v == 3) ?
                float(i) / sides :
                float(i + 1) / sides,

                v < 2 ? 0.0f : 1.0f
            );

            builder.AdvanceVertex();
        }
    }

    builder.End();

    pMesh->Draw();
}

void C_GabeTree::DrawLeaves(
    IMatRenderContext* pContext,
    const GabeTreeBranch_t& branch
)
{
    if (!m_pLeafMaterial)
        return;

    if (branch.iGeneration == 0)
        return;

    const int iLeafCount = 12;

    float flMaturity = clamp(
        m_flTreeAge / GABE_TREE_MAX_AGE,
        0.0f, 1.0f
    );

    float flLeafSize =
        3.0f + flMaturity * 7.0f;

    Vector vecDirection =
        branch.vecEnd - branch.vecStart;

    Vector vecAxis = vecDirection;

    if (VectorNormalize(vecAxis) < 0.001f)
        return;

    Vector vecRight;
    Vector vecUp;

    VectorVectors(vecAxis, vecRight, vecUp);

    pContext->Bind(m_pLeafMaterial);

    IMesh* pMesh =
        pContext->GetDynamicMesh();

    CMeshBuilder builder;

    builder.Begin(
        pMesh,
        MATERIAL_QUADS,
        iLeafCount
    );

    for (int i = 0; i < iLeafCount; i++)
    {
        float t =
            float(i + 1) / iLeafCount;

        float angle = i * 2.399963f;

        Vector vecOut =
            vecRight * cosf(angle) +
            vecUp * sinf(angle);

        Vector center =
            GetAbsOrigin() +
            branch.vecStart +
            vecDirection * t +
            vecOut * flLeafSize;

        Vector horizontal =
            vecOut * flLeafSize;

        Vector vertical(
            0, 0, flLeafSize
        );

        Vector verts[4];

        verts[0] = center - horizontal - vertical;
        verts[1] = center + horizontal - vertical;
        verts[2] = center + horizontal + vertical;
        verts[3] = center - horizontal + vertical;

        for (int v = 0; v < 4; v++)
        {
            builder.Position3fv(
                verts[v].Base()
            );

            builder.Normal3f(0, 0, 1);

            builder.Color4ub(
                255, 255, 255, 255
            );

            builder.TexCoord2f(
                0,
                (v == 1 || v == 2) ? 1 : 0,
                v >= 2 ? 0 : 1
            );

            builder.AdvanceVertex();
        }
    }

    builder.End();

    pMesh->Draw();
}

int C_GabeTree::DrawModel(int flags)
{
    static float flNextDebug = 0.0f;
    if (gpGlobals->curtime >= flNextDebug)
    {
        DevMsg("GabeTree: Drawing %d branches, age %.2f, flags %d\n",
            m_Branches.Count(), m_flTreeAge, flags);
        flNextDebug = gpGlobals->curtime + 1.0f;
    }

    static bool bReported = false;

    if (!bReported)
    {
        Msg("GabeTree CLIENT: DrawModel called!\n");
        bReported = true;
    }

    if (!(flags & STUDIO_RENDER))
        return 0;

    CMatRenderContextPtr pContext(materials);

    for (int i = 0; i < m_Branches.Count(); i++)
    {
        const GabeTreeBranch_t& branch =
            m_Branches[i];

        DrawCylinder(
            pContext,
            branch,
            branch.iGeneration == 0 ?
            GABE_TREE_TRUNK_SIDES :
            GABE_TREE_BRANCH_SIDES
        );

        DrawLeaves(
            pContext,
            branch
        );
    }

    return 1;
}
