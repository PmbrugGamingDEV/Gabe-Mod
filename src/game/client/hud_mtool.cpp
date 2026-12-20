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
#include "gabe_multitool_registry.h"

#include "tier0/memdbgon.h"

using namespace vgui;

extern IClientMode* g_pClientMode;

//=========================================================
// MODE ENUM (must match server order)
//=========================================================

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
#define GABE_MTOOL_WIDE(s) L##s
#define GABE_MTOOL_HUD(id,key,title,help,category,primary,secondary,flags,range) {GABE_MTOOL_WIDE(title), GABE_MTOOL_WIDE(help)},
    static const ToolInfo tools[] = { GABE_MULTITOOL_MODES(GABE_MTOOL_HUD) };
#undef GABE_MTOOL_HUD
#undef GABE_MTOOL_WIDE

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
    case MODE_SCALE:
        { int size = m_Data[0] + 256 * m_Data[1]; _snwprintf(details, ARRAYSIZE(details), L"Tap scale: %d.%02dx", size / 100, size % 100); }
        break;
    case MODE_REMOTE_CAMERA:
        if (m_Data[0]) _snwprintf(details, ARRAYSIZE(details), L"Keypad %d | FOV %d | Track %ls", m_Data[0] % 10, m_Data[1], m_Data[2] ? L"On" : L"Off");
        else _snwprintf(details, ARRAYSIZE(details), L"Choose a camera key in Tools.");
        break;
    case MODE_NEXTBOT_BEHAVIOR:
        { static const wchar_t* names[] = { L"Chase", L"Follow owner", L"Wander", L"Idle", L"Hide", L"Ambush" }; _snwprintf(details, ARRAYSIZE(details), L"Behavior: %ls", names[clamp(m_Data[0],0,5)]); } break;
    case MODE_NEXTBOT_SPEED: _snwprintf(details, ARRAYSIZE(details), L"Speed: %d", m_Data[0]+256*m_Data[1]); break;
    case MODE_NEXTBOT_HEALTH: _snwprintf(details, ARRAYSIZE(details), L"Health: %d", m_Data[0]+256*m_Data[1]); break;
    case MODE_NEXTBOT_DAMAGE: _snwprintf(details, ARRAYSIZE(details), L"Damage: %d", m_Data[0]+256*m_Data[1]); break;
    case MODE_NEXTBOT_VOLUME: _snwprintf(details, ARRAYSIZE(details), L"Volume: %d%%", m_Data[0]+256*m_Data[1]); break;
    case MODE_NEXTBOT_SIZE: _snwprintf(details, ARRAYSIZE(details), L"Sprite Size: %d%%", m_Data[0]+256*m_Data[1]); break;
    case MODE_MEASURE:
        _snwprintf(details, ARRAYSIZE(details), m_Data[0] ? L"Origin set. Select another point." : L"Select first point.");
        break;
    case MODE_BODYGROUP:
        _snwprintf(details, ARRAYSIZE(details), L"Selected bodygroup: %d", m_Data[0]); break;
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
