//========= Custom Camera FX System (Source 2007 Safe) ============//

#include "cbase.h"
#include "view_shared.h"
#include "viewrender.h"
#include "usermessages.h"
#include "materialsystem/imaterial.h"
#include "materialsystem/imaterialvar.h"
#include "tier0/vprof.h"
#include "c_weapon__stubs.h"
#include "cl_camerablur.h"
#include "cdll_util.h"
#include "input.h"
#include "c_baseplayer.h"
#include "in_buttons.h"
#include "usercmd.h"
#include "viewpostprocess.h"
#include "con_nprint.h"
#include "view_scene.h"
#include "materialsystem/itexture.h"
#include "materialsystem/imaterialsystem.h"

extern IViewRender* view;

#include "basehlcombatweapon_shared.h"

STUB_WEAPON_CLASS_IMPLEMENT(weapon_camera, C_WeaponCamera);

IMPLEMENT_CLIENTCLASS_DT(C_WeaponCamera, DT_WeaponCamera, CWeaponCamera)
RecvPropBool(RECVINFO(m_bViewLocked)),
RecvPropBool(RECVINFO(m_bAttack2Held)),
RecvPropFloat(RECVINFO(m_flRollAngle)),
END_RECV_TABLE()

bool C_WeaponCamera::OverrideViewAngles(void)
{
    C_BasePlayer* pPlayer = C_BasePlayer::GetLocalPlayer();

    if (!pPlayer || pPlayer->GetActiveWeapon() != this)
    {
        m_bLocalViewLocked = false;
        return false;
    }

    if (!m_bAttack2Held)
    {
        m_bLocalViewLocked = false;
        return false;
    }

    if (!m_bLocalViewLocked)
    {
        engine->GetViewAngles(m_angLockedView);

        pPlayer->m_vecUseAngles = m_angLockedView;
        m_bLocalViewLocked = true;
    }

    return true;
}

float C_WeaponCamera::GetCameraRoll() const
{
    return m_flRollAngle;
}

// --------------------------------------------------
// State
// --------------------------------------------------

static int   g_iMode = 0;
static float g_flTargetStrength = 0.0f;
static float g_flCurrentStrength = 0.0f;
static float g_flFadeSpeed = 3.0f;

static IMaterial* g_pScreenMat = NULL;
static const int CAMFX_MAX_MODE = 29;

static ConVar camfx_samples(
    "camfx_samples", "14", FCVAR_ARCHIVE,
    "Number of camera effect rendering samples.",
    true, 2.0f, true, 32.0f
);

static void InitCamBlurMaterial()
{
    if (g_pScreenMat)
        return;

    IMaterial* pMaterial = materials->FindMaterial(
        "effects/camerablur",
        TEXTURE_GROUP_CLIENT_EFFECTS
    );

    if (!pMaterial || pMaterial->IsErrorMaterial())
        return;

    pMaterial->IncrementReferenceCount();

    g_pScreenMat = pMaterial;
}

// --------------------------------------------------
// Mode Strength
// --------------------------------------------------

static float GetStrengthForMode(int mode)
{
    switch (mode)
    {
    case 0:  return 0.0f;
    case 1:  return 0.6f;
    case 2:  return 1.2f;
    case 3:  return 1.5f;
    case 4:  return 2.0f;
    case 5:  return 3.0f;
    case 6:  return 2.5f;
    case 7:  return 4.0f;
    case 8:  return 4.0f;
    case 9:  return 2.0f;
    case 10: return 3.5f;
    case 11: return 5.0f;
    case 12: return 6.0f;
    case 13: return 4.0f;
    case 14: return 5.0f;
    case 15: return 8.0f;
    case 16: return 6.0f;
    case 17: return 2.0f;
    case 18: return 3.0f;
    case 19: return 4.0f;
    case 20: return 8.0f;
    case 21: return 5.0f;
    case 22: return 7.0f;
    case 23: return 2.5f;
    case 24: return 5.0f;
    case 25: return 3.0f;
    case 26: return 4.0f;
    case 27: return 8.0f;
    case 28: return 7.0f;
    case 29: return 12.0f;
    }
    return 0.0f;
}

// --------------------------------------------------
// UserMessage
// --------------------------------------------------

static void __MsgFunc_CamBlur(bf_read& msg)
{
    g_iMode = msg.ReadByte();

    if (g_iMode < 0 || g_iMode > CAMFX_MAX_MODE)
        g_iMode = 0;

    g_flTargetStrength = GetStrengthForMode(g_iMode);
}

// --------------------------------------------------
// Drunk Wobble
// --------------------------------------------------

static void ApplyWobble(CViewSetup* pSetup)
{
    if (!pSetup)
        return;

    const float t = gpGlobals->curtime;

    switch (g_iMode)
    {
    case 11: // Too Much Beer
        pSetup->angles[ROLL] += sin(t * 2.0f) * 6.0f;
        pSetup->angles[YAW] += sin(t * 1.5f) * 0.5f;
        break;

    case 15: // Earthquake
        pSetup->angles[ROLL] += sin(t * 20.0f) * 1.5f;
        pSetup->angles[PITCH] += cos(t * 25.0f) * 0.8f;
        break;

    case 21: // Dizzy
        pSetup->angles[ROLL] += sin(t * 2.5f) * 12.0f;
        break;

    case 23: // Dream State
        pSetup->angles[ROLL] += sin(t * 0.5f) * 2.0f;
        break;

    case 26: // Oscillation
        pSetup->angles[ROLL] += sin(t * 2.0f) * 4.0f;
        break;

    case 27: // Extreme Drunk
        pSetup->angles[ROLL] += sin(t * 2.0f) * 18.0f;
        pSetup->angles[YAW] += sin(t * 1.5f) * 3.0f;
        pSetup->angles[PITCH] += cos(t * 1.2f) * 2.0f;
        break;

    case 29: // Total Insanity
        pSetup->angles[ROLL] += sin(t * 6.0f) * 15.0f;
        pSetup->angles[YAW] += sin(t * 8.0f) * 2.0f;
        pSetup->angles[PITCH] += cos(t * 7.0f) * 2.0f;
        break;
    }
}

// --------------------------------------------------
// Draw FX (Correct Framebuffer Copy)
// --------------------------------------------------

static const char* g_pszCamFXNames[] =
{
    "Calm",
    "Soft Smear",
    "Double Vision",
    "Screen Tear",
    "Pulse Warp",
    "Heavy Blur",
    "Spiral Drift",
    "Horizontal Collapse",
    "Vertical Collapse",
    "Shake Distortion",
    "TV Static",
    "Too Much Beer",
    "Reality Melting",
    "Radial Blur",
    "Tunnel Vision",
    "Earthquake",
    "Ghost Vision",
    "Breathing",
    "Heartbeat",
    "Water Vision",
    "Hyperspace",
    "Dizzy",
    "Glitch",
    "Dream State",
    "Shockwave",
    "Vibration",
    "Oscillation",
    "Extreme Drunk",
    "Dimensional Rift",
    "Total Insanity"
};


static void DrawFX(float strength)
{
    InitCamBlurMaterial();

    if (!g_pScreenMat || g_pScreenMat->IsErrorMaterial())
        return;

    CMatRenderContextPtr pRenderContext(materials);

    int x, y, w, h;
    pRenderContext->GetViewport(x, y, w, h);

    if (w <= 0 || h <= 0)
        return;

    // Capture the screen into the framebuffer texture.
    Rect_t actualRect;

    UpdateScreenEffectTexture(
        0, x, y, w, h, false, &actualRect
    );

    ITexture* pTexture = GetFullFrameFrameBufferTexture(0);

    if (!pTexture || pTexture->IsError())
        return;

    if (actualRect.width <= 1 || actualRect.height <= 1)
        return;

    const float t = gpGlobals->curtime;
    const int samples = clamp(camfx_samples.GetInt(), 2, 32);

    // Alpha parameter for progressive blending.
    bool bFoundAlpha = false;

    IMaterialVar* pAlpha = g_pScreenMat->FindVar(
        "$alpha", &bFoundAlpha, false
    );

    // Only perform screen effects when active.
    if (g_iMode != 0 && strength > 0.01f)
    {
        for (int i = 0; i < samples; ++i)
        {
            const float fraction =
                (float)i / (float)(samples - 1);

            const float offset = fraction * strength;

            float xOff = 0.0f;
            float yOff = 0.0f;

            float zoomX = 0.0f;
            float zoomY = 0.0f;

            switch (g_iMode)
            {
            case 1: // Soft Smear
                xOff = offset;
                break;

            case 2: // Double Vision
                xOff = (i % 2 == 0 ? -1.0f : 1.0f)
                    * strength * 2.0f;
                break;

            case 3: // Screen Tear
                xOff = sin(t * 8.0f + i * 2.0f)
                    * offset * 2.0f;
                break;

            case 4: // Pulse Warp
                xOff = sin(t * 5.0f) * offset;
                yOff = cos(t * 5.0f) * offset;
                break;

            case 5: // Heavy Blur
                xOff = offset;
                yOff = offset;
                break;

            case 6: // Spiral Drift
                xOff = sin(i + t) * offset;
                yOff = cos(i + t) * offset;
                break;

            case 7: // Horizontal Collapse
                xOff = offset * 4.0f;
                break;

            case 8: // Vertical Collapse
                yOff = offset * 4.0f;
                break;

            case 9: // Shake Distortion
                xOff = sin(t * 30.0f + i) * strength;
                yOff = cos(t * 25.0f + i) * strength;
                break;

            case 10: // TV Static
                xOff = sin(i * 12.9898f + t * 30.0f)
                    * offset;
                yOff = cos(i * 78.233f + t * 30.0f)
                    * offset;
                break;

            case 11: // Too Much Beer
                xOff = sin(t * 2.0f) * offset * 3.0f;
                yOff = cos(t * 1.5f) * offset * 3.0f;
                break;

            case 12: // Reality Melting
                xOff = sin(t * i) * offset * 5.0f;
                yOff = cos(t * i) * offset * 5.0f;
                break;
            case 13: // Radial Blur
                zoomX = offset * 0.012f;
                zoomY = zoomX;
                break;

            case 14: // Tunnel Vision
                zoomX = offset * 0.035f;
                zoomY = zoomX;
                break;

            case 15: // Earthquake
                xOff = sin(t * 40.0f + i * 0.4f)
                    * offset * 3.0f;

                yOff = cos(t * 35.0f + i * 0.6f)
                    * offset * 3.0f;
                break;

            case 16: // Ghost Vision
                xOff = sin(i * 2.094f)
                    * strength * 4.0f;

                yOff = cos(i * 2.094f)
                    * strength * 2.0f;
                break;

            case 17: // Breathing
                zoomX = (sin(t * 1.5f) + 1.0f)
                    * strength * 0.015f;

                zoomY = zoomX;
                break;

            case 18: // Heartbeat
            {
                float pulse = MAX(0.0f, sinf(t * 7.0f));

                pulse = pulse * pulse * pulse * pulse;

                zoomX = pulse * strength * 0.04f;
                zoomY = zoomX;
                break;
            }

            case 19: // Water Vision
                xOff = sin(t * 3.0f + i * 0.8f)
                    * offset * 2.0f;

                yOff = cos(t * 2.5f + i * 0.5f)
                    * offset * 2.0f;

                zoomX = (sin(t * 2.0f + i) + 1.0f)
                    * offset * 0.005f;
                break;

            case 20: // Hyperspace
                zoomX = offset * 0.045f;
                zoomY = zoomX;
                break;

            case 21: // Dizzy
                xOff = sin(t * 4.0f + i * 0.5f)
                    * offset * 3.0f;

                yOff = cos(t * 4.0f + i * 0.5f)
                    * offset * 3.0f;
                break;

            case 22: // Glitch
            {
                float tick = floorf(t * 12.0f);

                xOff = sin(tick * 12.9898f + i * 78.233f)
                    * offset * 4.0f;

                yOff = cos(tick * 4.123f + i * 17.32f)
                    * offset;

                zoomX = fabsf(sin(tick + i))
                    * offset * 0.01f;
                break;
            }

            case 23: // Dream State
                xOff = sin(t * 0.7f + i * 0.3f)
                    * offset * 2.0f;

                yOff = cos(t * 0.5f + i * 0.3f)
                    * offset * 2.0f;

                zoomX = offset * 0.008f;
                zoomY = zoomX;
                break;

            case 24: // Shockwave
                zoomX = (sin(t * 6.0f - fraction * 6.28f)
                    + 1.0f) * offset * 0.02f;

                zoomY = zoomX;
                break;

            case 25: // Vibration
                xOff = sin(t * 65.0f + i)
                    * offset;

                yOff = cos(t * 70.0f + i)
                    * offset;
                break;

            case 26: // Oscillation
                xOff = sin(t * 2.0f)
                    * offset * 5.0f;

                yOff = cos(t * 1.0f)
                    * offset;
                break;

            case 27: // Extreme Drunk
                xOff = sin(t * 2.0f + i * 0.4f)
                    * offset * 4.0f;

                yOff = cos(t * 1.5f + i * 0.4f)
                    * offset * 4.0f;

                zoomX = (sin(t) + 1.0f)
                    * offset * 0.01f;

                zoomY = zoomX;
                break;

            case 28: // Dimensional Rift
                zoomX = (sin(t * 4.0f + i) + 1.0f)
                    * offset * 0.025f;

                zoomY = (cos(t * 4.0f + i) + 1.0f)
                    * offset * 0.025f;

                xOff = sin(t * 8.0f + i)
                    * offset * 2.0f;
                break;

            case 29: // Total Insanity
                xOff = sin(t * 15.0f + i * 2.0f)
                    * offset * 5.0f;

                yOff = cos(t * 12.0f + i * 3.0f)
                    * offset * 5.0f;

                zoomX = (sin(t * 5.0f + i) + 1.0f)
                    * offset * 0.015f;

                zoomY = (cos(t * 6.0f + i) + 1.0f)
                    * offset * 0.015f;
                break;
            }

            // Running average of framebuffer samples.
            // Requires an alpha-blended VMT.
            if (bFoundAlpha && pAlpha)
            {
                pAlpha->SetFloatValue(
                    1.0f / (float)(i + 1)
                );
            }

            const float minX = (float)actualRect.x;
            const float minY = (float)actualRect.y;

            const float maxX = minX + actualRect.width - 1.0f;
            const float maxY = minY + actualRect.height - 1.0f;

            const float halfW = (maxX - minX) * 0.5f;
            const float halfH = (maxY - minY) * 0.5f;

            const float centerX = minX + halfW;
            const float centerY = minY + halfH;

            // Limit excessive zoom.
            zoomX = clamp(zoomX, 0.0f, 0.65f);
            zoomY = clamp(zoomY, 0.0f, 0.65f);

            // Limit displacement.
            xOff = clamp(xOff, -halfW * 0.4f, halfW * 0.4f);
            yOff = clamp(yOff, -halfH * 0.4f, halfH * 0.4f);

            // Keep the entire sample rectangle inside
            // the captured framebuffer.
            const float sampleHalfW = MIN(
                halfW * (1.0f - zoomX),
                halfW - fabsf(xOff)
            );

            const float sampleHalfH = MIN(
                halfH * (1.0f - zoomY),
                halfH - fabsf(yOff)
            );

            const float srcX0 = centerX + xOff - sampleHalfW;
            const float srcY0 = centerY + yOff - sampleHalfH;

            const float srcX1 = centerX + xOff + sampleHalfW;
            const float srcY1 = centerY + yOff + sampleHalfH;

            pRenderContext->DrawScreenSpaceRectangle(
                g_pScreenMat,
                0, 0,
                w, h,
                srcX0,
                srcY0,
                srcX1,
                srcY1,
                pTexture->GetActualWidth(),
                pTexture->GetActualHeight()
            );
        }
    }

    // Restore the material alpha.
    if (bFoundAlpha && pAlpha)
    {
        pAlpha->SetFloatValue(1.0f);
    }

    // --------------------------------------
    // Draw mode name (colored)
    // --------------------------------------

    con_nprint_s info;
    info.index = 0;
    info.time_to_live = 0.1f;
    info.fixed_width_font = false;

    info.color[0] = 255;
    info.color[1] = 255;
    info.color[2] = 255;

    switch (g_iMode)
    {
    case 0:
        info.color[0] = 150;
        info.color[1] = 255;
        info.color[2] = 150;
        break;

    case 1:
        info.color[0] = 200;
        info.color[1] = 200;
        info.color[2] = 255;
        break;

    case 2:
        info.color[0] = 255;
        info.color[1] = 255;
        info.color[2] = 200;
        break;

    case 3:
        info.color[0] = 255;
        info.color[1] = 100;
        info.color[2] = 100;
        break;

    case 4:
        info.color[0] = 255;
        info.color[1] = 0;
        info.color[2] = 255;
        break;

    case 5:
        info.color[0] = 255;
        info.color[1] = 180;
        info.color[2] = 0;
        break;

    case 6:
        info.color[0] = 0;
        info.color[1] = 255;
        info.color[2] = 255;
        break;

    case 7:
        info.color[0] = 255;
        info.color[1] = 255;
        info.color[2] = 0;
        break;

    case 8:
        info.color[0] = 180;
        info.color[1] = 180;
        info.color[2] = 255;
        break;

    case 9:
        info.color[0] = 255;
        info.color[1] = 120;
        info.color[2] = 0;
        break;

    case 10:
        info.color[0] = 200;
        info.color[1] = 200;
        info.color[2] = 200;
        break;

    case 11:
        info.color[0] = 255;
        info.color[1] = 0;
        info.color[2] = 0;
        break;

    case 12:
        info.color[0] = 255;
        info.color[1] = 0;
        info.color[2] = 150;
        break;
    }

    info.color[0] /= 255.0f;
    info.color[1] /= 255.0f;
    info.color[2] /= 255.0f;

    engine->Con_NXPrintf(
        &info,
        "View: %s",
        g_pszCamFXNames[g_iMode]
    );
}


// --------------------------------------------------
// Public Hooks
// --------------------------------------------------

void CamBlur_Init()
{
    usermessages->HookMessage("CamBlur", __MsgFunc_CamBlur);
}

void CamBlur_OnOverrideView(CViewSetup* pSetup)
{
    ApplyWobble(pSetup);
}

void CamBlur_PostRender()
{
    VPROF("CamBlur_PostRender");

    static int s_iLastRenderFrame = -1;

    // Only apply the effect once per engine frame.
    if (s_iLastRenderFrame == gpGlobals->framecount)
        return;

    s_iLastRenderFrame = gpGlobals->framecount;

    g_flCurrentStrength = Approach(
        g_flTargetStrength,
        g_flCurrentStrength,
        gpGlobals->frametime * g_flFadeSpeed
    );

    if (g_iMode == 0)
        return;

    if (g_flCurrentStrength <= 0.01f)
        return;

    DrawFX(g_flCurrentStrength);
}