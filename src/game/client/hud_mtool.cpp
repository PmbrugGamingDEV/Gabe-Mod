//=========================================================
// Gabe Mod – Multitool HUD (All Modes)
// Source SDK Base 2007 – HL2MP
//=========================================================

#include "cbase.h"
#include "hud.h"
#include "hudelement.h"
#include "hud_macros.h"
#include "iclientmode.h"
#include "vgui/IScheme.h"
#include "vgui/ISurface.h"
#include "vgui_controls/Panel.h"
#include "vgui/ILocalize.h"

#include "tier0/memdbgon.h"

using namespace vgui;

extern IClientMode* g_pClientMode;

//=========================================================
// MODE ENUM (must match server order)
//=========================================================

enum
{
    MODE_REMOVE = 0,
    MODE_DISTANCE,
    MODE_COLOR,
    MODE_CONSTRAINT,
    MODE_IGNITE,
    MODE_DUPLICATE,
    MODE_EXPLODE,
    MODE_POINTMESSAGE,
    MODE_LIGHT_WATERMELON,
    MODE_DECAL,
    MODE_MATERIAL,
    MODE_FACEPOSER,
    MODE_BALLOON,
    MODE_THRUSTER,
    MODE_ELASTIC,
    MODE_HYDRAULIC,
    MODE_MUSCLE,
    MODE_WINCH,
    MODE_MOTOR,
    MODE_BUOYANCY,
    MODE_HOVERBALL,
    MODE_UPRIGHT,
    MODE_MAGNET,
    MODE_WEIGHT,
    MODE_PHYSICAL,
    MODE_STACKER,
    MODE_EMITTER,
    MODE_LAMP,
    MODE_BUTTON,
    MODE_DOOR,
    MODE_FREEZE,
    MODE_GRAVITY,
    MODE_BRAKE,
    MODE_LAUNCH,
    MODE_ALIGN,
    MODE_OPACITY,
    MODE_DRAG,
    MODE_SPIN,
    MODE_WHEEL,
    MODE_NOCOLLIDE,
    MODE_SUSPENSION,
    MODE_PRECISION,
    MODE_COPYPROPERTIES,
    MODE_PROXIMITY,
    MODE_TIMER,
    MODE_MAX
};

//=========================================================

class CHudMultitool : public CHudElement, public Panel
{
public:
    DECLARE_CLASS_SIMPLE(CHudMultitool, Panel);

    CHudMultitool(const char* pElementName);

    virtual void ApplySchemeSettings(IScheme* pScheme);
    virtual bool ShouldDraw(void);
    virtual void Paint(void);
    virtual void OnScreenSizeChanged(int oldWide, int oldTall);

    void MsgFunc_MultitoolHUD(bf_read& msg);

private:
    HFont m_hTitleFont;
    HFont m_hFont;
    void DrawLine(HFont font, int x, int y, const wchar_t* text, Color color);
    void DrawSelection(int x, int& y, const wchar_t* label,
        const wchar_t* const* names, int count, int index);

    int m_Data[8];
    int m_iMode;
    int m_iColor;
    int m_iDecal;
    int m_iRenderFx;
    int m_iFace;
    int m_iConstraint;
    int m_iWatermelonColor;
    int m_iBalloonLift;
    int m_iThrusterPower;
};

DECLARE_HUDELEMENT(CHudMultitool);
DECLARE_HUD_MESSAGE(CHudMultitool, MultitoolHUD);

//=========================================================

CHudMultitool::CHudMultitool(const char* pElementName)
    : CHudElement(pElementName), Panel(NULL, "HudMultitool")
{
    SetParent(g_pClientMode->GetViewport());
    SetHiddenBits(HIDEHUD_PLAYERDEAD);
    SetMouseInputEnabled(false);
    SetKeyBoardInputEnabled(false);
    m_hTitleFont = INVALID_FONT;
    m_hFont = INVALID_FONT;
    SetPaintBackgroundEnabled(false);

    HOOK_HUD_MESSAGE(CHudMultitool, MultitoolHUD);

    for (int i = 0; i < 8; ++i) m_Data[i] = 0;
    m_iMode = 0;
    m_iColor = 0;
    m_iDecal = 0;
    m_iRenderFx = 0;
    m_iFace = 0;
    m_iConstraint = 0;
    m_iWatermelonColor = 0;
    m_iBalloonLift = 0;
    m_iThrusterPower = 0;
}

//=========================================================

void CHudMultitool::ApplySchemeSettings(IScheme* pScheme)
{
    BaseClass::ApplySchemeSettings(pScheme);

    // Use scheme fonts so video mode changes do not invalidate custom glyphs.
    m_hTitleFont = pScheme->GetFont("Trebuchet24", true);
    if (m_hTitleFont == INVALID_FONT)
        m_hTitleFont = pScheme->GetFont("DefaultLarge", true);
    m_hFont = pScheme->GetFont("DefaultSmall", true);
    if (m_hFont == INVALID_FONT)
        m_hFont = pScheme->GetFont("Default", true);
    if (m_hTitleFont == INVALID_FONT)
        m_hTitleFont = m_hFont;
    SetPaintBackgroundEnabled(false);
    SetPaintBorderEnabled(false);

    int w, h;
    surface()->GetScreenSize(w, h);
    SetPos(0, 0);
    SetSize(w, h);
}

//=========================================================

bool CHudMultitool::ShouldDraw(void)
{
    if (!CHudElement::ShouldDraw())
        return false;

    C_BasePlayer* pPlayer = C_BasePlayer::GetLocalPlayer();
    if (!pPlayer)
        return false;

    C_BaseCombatWeapon* pWeapon = pPlayer->GetActiveWeapon();
    if (!pWeapon)
        return false;

    if (FClassnameIs(pWeapon, "weapon_multitool"))
        return true;

    return false;
}

//=========================================================

void CHudMultitool::MsgFunc_MultitoolHUD(bf_read& msg)
{
    if (msg.GetNumBytesLeft() < 9) return;
    m_iMode = msg.ReadByte();
    for (int i = 0; i < 8; ++i) m_Data[i] = msg.ReadByte();
    m_iColor = m_Data[0]; m_iDecal = m_Data[1]; m_iRenderFx = m_Data[2];
    m_iFace = m_Data[3]; m_iConstraint = m_Data[4]; m_iWatermelonColor = m_Data[5];
    m_iBalloonLift = m_Data[6]; m_iThrusterPower = m_Data[7];
}

//=========================================================

void CHudMultitool::DrawLine(HFont font, int x, int y,
    const wchar_t* text, Color color)
{
    if (font == INVALID_FONT || !text || !text[0])
        return;
    surface()->DrawSetTextFont(font);
    surface()->DrawSetTextColor(0, 0, 0, 210);
    surface()->DrawSetTextPos(x + 1, y + 1);
    surface()->DrawPrintText(text, wcslen(text));
    surface()->DrawSetTextColor(color.r(), color.g(), color.b(), color.a());
    surface()->DrawSetTextPos(x, y);
    surface()->DrawPrintText(text, wcslen(text));
}

void CHudMultitool::DrawSelection(int x, int& y, const wchar_t* label,
    const wchar_t* const* names, int count, int index)
{
    DrawLine(m_hFont, x, y, label, Color(230, 230, 230, 255));
    int labelW, labelH;
    surface()->GetTextSize(m_hFont, label, labelW, labelH);
    DrawLine(m_hFont, x + labelW + 6, y,
        (index >= 0 && index < count) ? names[index] : L"Unknown",
        Color(255, 255, 255, 255));
    y += surface()->GetFontTall(m_hFont) + 3;
}

void CHudMultitool::Paint(void)
{
    if (m_hFont == INVALID_FONT || m_hTitleFont == INVALID_FONT)
        return;

    struct ToolInfo { const wchar_t* title; const wchar_t* description; };
    static const ToolInfo tools[] =
    {
        { L"Remove", L"Remove objects from the world." },
        { L"Distance", L"Measure distances between points." },
        { L"Color", L"Change the color of objects." },
        { L"Constraint", L"Connect objects using physics constraints." },
        { L"Ignite", L"Set objects on fire." },
        { L"Duplicator", L"Duplicate objects." },
        { L"Explode", L"Create explosions." },
        { L"Point Message", L"Place messages in the world." },
        { L"Light Watermelon", L"Create a colored watermelon light." },
        { L"Decal", L"Apply decals to surfaces." },
        { L"Render FX", L"Change the rendering effect of objects." },
        { L"Faceposer", L"Change facial expressions." },
        { L"Balloon", L"Create balloons with adjustable lift." },
        { L"Thruster", L"Left: mount thruster. Right: toggle thruster." },
        { L"Elastic", L"Left: select two props. Right: remove link." },
        { L"Hydraulics", L"Left: select two props. Right: extend or retract." },
        { L"Muscle", L"Left: select two props. Right: remove link." },
        { L"Winch", L"Left: select two props. Right: reel in or out." },
        { L"Motor", L"Left: spin prop around its local Z axis. Right: remove." },
        { L"Buoyancy", L"Left: add lift in water. Right: remove." },
        { L"Hover-Ball", L"Left: create/update hoverball. Right: remove." },
        { L"Keep Upright", L"Left: stabilize orientation. Right: remove." },
        { L"Magnetise", L"Left: attract nearby physics props. Right: remove." },
        { L"Weight", L"Left: set mass. Right: read mass." },
        { L"Physical Properties", L"Left: set gravity and damping. Right: toggle gravity." },
        { L"Stacker", L"Left: stack copies above a physics prop." },
        { L"Emitter", L"Left: place selected emitter. Right: remove." },
        { L"Lamp", L"Left: place spotlight. Right: remove. Undo supported." },
        { L"Buttons", L"Left: press an existing map button." },
        { L"Door", L"Left: toggle an existing map door." },
        { L"Freeze", L"Left: freeze prop. Right: unfreeze." },
        { L"Gravity", L"Left: disable gravity. Right: enable gravity." },
        { L"Brake", L"Left: stop linear and angular motion." },
        { L"Launcher", L"Left: launch prop. Right: stop motion." },
        { L"Align", L"Left: level and snap yaw. Right: reset angles." },
        { L"Opacity", L"Left: apply alpha. Right: restore opacity." },
        { L"Air Drag", L"Left: enable drag. Right: disable drag." },
        { L"Spin", L"Left: spin prop. Right: stop rotation." },
        { L"Wheel", L"Left: mount wheel. Right: reverse existing wheel." },
        { L"No Collide", L"Left: select two props. Right: restore collisions." },
        { L"Suspension", L"Left: select two props. Right: remove suspension." },
        { L"Precision Placement", L"Left: select prop, then destination. Right: cancel." },
        { L"Property Copier", L"Right: copy properties. Left: apply properties." },
        { L"Proximity Switch", L"Left: attach sensor. Right: remove sensor." },
        { L"Timer", L"Left: attach timer. Right: remove timer." }
    };

    if (m_iMode < 0 || m_iMode >= ARRAYSIZE(tools))
        return;

    int sw, sh;
    surface()->GetScreenSize(sw, sh);
    const int x = MAX(12, sw / 50);
    int y = MAX(10, sh / 45);
    static const wchar_t* constraintTitles[] = { L"Ball Socket", L"Weld", L"Rope", L"Slider", L"Axis / Hinge" };
    const wchar_t* title = tools[m_iMode].title;
    if (m_iMode == MODE_CONSTRAINT && m_iConstraint >= 0 && m_iConstraint < ARRAYSIZE(constraintTitles))
        title = constraintTitles[m_iConstraint];
    DrawLine(m_hTitleFont, x, y, title, Color(255, 255, 255, 255));
    y += surface()->GetFontTall(m_hTitleFont) + 3;
    DrawLine(m_hFont, x, y, (m_iMode == MODE_CONSTRAINT ? L"Left: select two attachment points. Right: cancel or clear." : tools[m_iMode].description), Color(240, 240, 240, 255));
    y += surface()->GetFontTall(m_hFont) + 5;

    static const wchar_t* colors[] =
    {
        L"Red", L"Orange", L"Yellow", L"Green",
        L"Blue", L"Indigo", L"Purple", L"Violet",
        L"Pink", L"Black", L"White", L"Rainbow"
    };

    static const wchar_t* decals[] =
    {
        L"YellowBlood",
        L"Bigshot",
        L"RedGlowFade",
        L"BeerSplash",
        L"Blood",
        L"Scorch",
        L"ManhackCut",
        L"FadingScorch",
        L"Rollermine.Crater",
        L"Impact.Concrete",
        L"Impact.Metal",
        L"Impact.Glass",
        L"Impact.Sand"
    };

    static const wchar_t* fx[] =
    {
        L"None",
        L"Pulse Slow",
        L"Pulse Fast",
        L"Pulse Wide",
        L"Fade Slow",
        L"Fade Fast",
        L"Solid Slow",
        L"Solid Fast",
        L"Strobe Slow",
        L"Strobe Fast",
        L"Strobe Faster",
        L"Flicker Slow",
        L"Flicker Fast",
        L"No Dissipation",
        L"Distort",
        L"Hologram",
        L"Explode",
        L"Glow Shell",
        L"Clamp Min Scale"
    };

    static const wchar_t* faces[] =
    {
        L"Smile", L"Sad", L"Angry",
        L"Scared", L"Surprised", L"Neutral"
    };

    static const wchar_t* wheelModels[] = { L"Car wheel", L"Small tire", L"Medium tire", L"Large tire", L"Saw blade", L"Oil drum", L"Watermelon", L"Metal bucket", L"Propane tank", L"Wooden crate", L"Washing machine", L"Gas canister" };
    static const wchar_t* directions[] = { L"Into face", L"Away from face", L"Surface up", L"Surface down", L"Surface right", L"Surface left" };
    static const wchar_t* rotation[] = { L"Forward", L"Reverse" };
    static const wchar_t* axles[] = { L"Auto", L"X", L"Y", L"Z" };
    static const wchar_t* keys[] = { L"Always active", L"Numpad 1", L"Numpad 2", L"Numpad 3", L"Numpad 4", L"Numpad 5", L"Numpad 6", L"Numpad 7", L"Numpad 8", L"Numpad 9", L"Numpad 0" };
    static const wchar_t* ropeMaterials[] = { L"Cable", L"Rope", L"Chain", L"Red laser", L"Blue electricity", L"Physics beam", L"X-Beam" };
    static const wchar_t* emitters[] = { L"Sparks", L"Steam", L"Heat distortion", L"Smoke", L"Dark smoke", L"Mist" };
    wchar_t details[160] = { 0 };
    switch (m_iMode)
    {
    case MODE_COLOR:
    case MODE_LIGHT_WATERMELON:
        if (m_Data[1])
            _snwprintf(details, ARRAYSIZE(details), L"RGB: %d, %d, %d", m_Data[2], m_Data[3], m_Data[4]);
        else DrawSelection(x, y, L"Color:", colors, ARRAYSIZE(colors), m_iMode == MODE_COLOR ? m_iColor : m_iWatermelonColor);
        break;
    case MODE_DECAL: DrawSelection(x, y, L"Decal:", decals, ARRAYSIZE(decals), m_iDecal); break;
    case MODE_MATERIAL: DrawSelection(x, y, L"Effect:", fx, ARRAYSIZE(fx), m_iRenderFx); break;
    case MODE_FACEPOSER: DrawSelection(x, y, L"Expression:", faces, ARRAYSIZE(faces), m_iFace); break;
    case MODE_CONSTRAINT:
        if (m_iConstraint == 2)
        {
            DrawSelection(x, y, L"Material:", ropeMaterials, ARRAYSIZE(ropeMaterials), m_Data[0]);
            _snwprintf(details, ARRAYSIZE(details), L"Width: %d.%d   Extra: %d   Segments: %d", m_Data[1] / 10, m_Data[1] % 10, m_Data[2] + 256 * m_Data[3], m_Data[5]);
        }
        else if (m_iConstraint == 3) _snwprintf(details, ARRAYSIZE(details), L"Travel: %d units", m_Data[6] + 256 * m_Data[7]);
        break;
    case MODE_BALLOON:
        _snwprintf(details, ARRAYSIZE(details), L"Lift setting: %d", m_Data[0] + 256 * m_Data[1]); break;
    case MODE_THRUSTER:
        DrawSelection(x, y, L"Direction:", directions, ARRAYSIZE(directions), m_Data[0]);
        DrawSelection(x, y, L"Activation:", keys, ARRAYSIZE(keys), m_Data[1]);
        _snwprintf(details, ARRAYSIZE(details), L"Force: %d", m_Data[2] + 256 * m_Data[3]); break;
    case MODE_WHEEL:
        DrawSelection(x, y, L"Model:", wheelModels, ARRAYSIZE(wheelModels), m_Data[0]);
        DrawSelection(x, y, L"Initial direction:", rotation, ARRAYSIZE(rotation), m_Data[1]);
        DrawSelection(x, y, L"Axle:", axles, ARRAYSIZE(axles), m_Data[2]);
        DrawSelection(x, y, L"Activation:", keys, ARRAYSIZE(keys), m_Data[3]);
        _snwprintf(details, ARRAYSIZE(details), L"Speed: %d deg/s   Torque: %d", m_Data[4] + 256 * m_Data[5], m_Data[6] + 256 * m_Data[7]); break;
    case MODE_HOVERBALL:
        DrawSelection(x, y, L"Activation:", keys, ARRAYSIZE(keys), m_Data[3]);
        _snwprintf(details, ARRAYSIZE(details), L"Height offset: %d   Damping: %d.%d", m_Data[0] + 256 * m_Data[1] - 256, m_Data[2] / 10, m_Data[2] % 10); break;
    case MODE_EMITTER:
        DrawSelection(x, y, L"Type:", emitters, ARRAYSIZE(emitters), m_Data[0]);
        _snwprintf(details, ARRAYSIZE(details), L"Rate: %d", m_Data[1]); break;
    case MODE_LAMP:
        _snwprintf(details, ARRAYSIZE(details), L"Length: %d   Width: %d", m_Data[0] + 256 * m_Data[1], m_Data[2]); break;
    case MODE_PROXIMITY:
    case MODE_TIMER:
        if (m_Data[0] > 0) DrawSelection(x, y, L"Output:", keys, ARRAYSIZE(keys), m_Data[0]);
        if (m_iMode == MODE_TIMER) { int n = m_Data[1] + 256 * m_Data[2]; _snwprintf(details, ARRAYSIZE(details), L"Interval: %d.%d s", n / 10, n % 10); }
        else _snwprintf(details, ARRAYSIZE(details), L"Radius: %d units", m_Data[1] + 256 * m_Data[2]);
        break;
    }
    details[ARRAYSIZE(details) - 1] = 0;
    DrawLine(m_hFont, x, y, details, Color(230, 230, 230, 255));
}

void CHudMultitool::OnScreenSizeChanged(int oldWide, int oldTall)
{
    BaseClass::OnScreenSizeChanged(oldWide, oldTall);
    int w, h;
    surface()->GetScreenSize(w, h);
    SetBounds(0, 0, w, h);
    InvalidateLayout(true, true);
}
