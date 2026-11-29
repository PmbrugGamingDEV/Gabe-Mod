#include "cbase.h"
#include "hudelement.h"
#include "hud_macros.h"
#include "iclientmode.h"
#include "vgui/ISurface.h"
#include "vgui/IScheme.h"
#include "vgui/ILocalize.h"
#include "vgui_controls/Panel.h"
#include "tier0/memdbgon.h"

using namespace vgui;
class CHudMelonRacer : public CHudElement, public Panel
{
    DECLARE_CLASS_SIMPLE(CHudMelonRacer, Panel);
public:
    CHudMelonRacer(const char* name);
    void Init();
    void VidInit() { Reset(); }
    void Reset() { m_bActive = false; m_flReceived = 0; }
    bool ShouldDraw();
    void Paint();
    void ApplySchemeSettings(IScheme* scheme);
    void MsgFunc_MelonRaceHUD(bf_read& msg);
private:
    void Text(HFont font, int x, int y, const wchar_t* str, Color c, bool centered = false);
    void TimeRow(int x, int y, const wchar_t* label, float seconds, bool valid);
    bool m_bActive;
    int m_state, m_rank, m_lap, m_laps, m_cp, m_count, m_countdown, m_rows;
    float m_elapsed, m_current, m_last, m_best, m_speed, m_recover, m_flReceived;
    struct Row { int rank; bool local; char name[32]; } m_row[5];
    HFont m_small, m_large;
};
DECLARE_HUDELEMENT(CHudMelonRacer);
DECLARE_HUD_MESSAGE(CHudMelonRacer, MelonRaceHUD);
CHudMelonRacer::CHudMelonRacer(const char* name) :CHudElement(name), Panel(NULL, "HudMelonRacer")
{
    SetParent(g_pClientMode->GetViewport());
    SetPaintBackgroundEnabled(false); SetMouseInputEnabled(false); SetKeyBoardInputEnabled(false);
    SetHiddenBits(0); Reset();
}
void CHudMelonRacer::Init() { HOOK_HUD_MESSAGE(CHudMelonRacer, MelonRaceHUD); Reset(); }
void CHudMelonRacer::ApplySchemeSettings(IScheme* scheme)
{
    BaseClass::ApplySchemeSettings(scheme);
    m_small = scheme->GetFont("DefaultSmall", true);
    m_large = scheme->GetFont("DefaultLarge", true);
    if (!m_small) m_small = scheme->GetFont("Default", true);
    if (!m_large) m_large = m_small;
    SetBounds(0, 0, ScreenWidth(), ScreenHeight());
    SetPaintBackgroundEnabled(false);
}
bool CHudMelonRacer::ShouldDraw()
{
    return m_bActive && gpGlobals->curtime - m_flReceived < 2.0f && CHudElement::ShouldDraw();
}
void CHudMelonRacer::MsgFunc_MelonRaceHUD(bf_read& msg)
{
    m_bActive = msg.ReadByte() != 0;
    if (!m_bActive) return;
    m_state = msg.ReadByte(); m_rank = msg.ReadByte(); m_lap = msg.ReadByte(); m_laps = msg.ReadByte();
    m_cp = msg.ReadByte(); m_count = msg.ReadByte(); m_countdown = msg.ReadByte();
    m_elapsed = msg.ReadFloat(); m_current = msg.ReadFloat(); m_last = msg.ReadFloat();
    m_best = msg.ReadFloat(); m_speed = msg.ReadFloat(); m_recover = msg.ReadFloat();
    m_rows = msg.ReadByte(); if (m_rows > 5) m_rows = 5;
    for (int i = 0; i < m_rows; ++i) { m_row[i].rank = msg.ReadByte(); m_row[i].local = msg.ReadByte() != 0; msg.ReadString(m_row[i].name, sizeof(m_row[i].name)); }
    m_flReceived = gpGlobals->curtime;
}
void CHudMelonRacer::Text(HFont font, int x, int y, const wchar_t* str, Color c, bool centered)
{
    int w, h; surface()->GetTextSize(font, str, w, h); if (centered) x -= w / 2;
    surface()->DrawSetTextFont(font);
    surface()->DrawSetTextColor(0, 0, 0, 190); surface()->DrawSetTextPos(x + 1, y + 1); surface()->DrawPrintText(str, wcslen(str));
    surface()->DrawSetTextColor(c.r(), c.g(), c.b(), c.a()); surface()->DrawSetTextPos(x, y); surface()->DrawPrintText(str, wcslen(str));
}
void CHudMelonRacer::TimeRow(int x, int y, const wchar_t* label, float seconds, bool valid)
{
    wchar_t value[48];
    if (valid) { int ms = (int)(seconds * 1000.0f); V_swprintf_safe(value, L"%02d:%02d.%03d", ms / 60000, (ms / 1000) % 60, ms % 1000); }
    else V_swprintf_safe(value, L"N/A");
    Text(m_small, x, y, label, Color(220, 220, 210, 255));
    Text(m_small, x + XRES(76), y, value, Color(255, 255, 255, 255));
}
void CHudMelonRacer::Paint()
{
    int x = XRES(12), y = YRES(38), line = surface()->GetFontTall(m_small) + 2;
    Color white(245, 245, 235, 255), yellow(236, 219, 113, 255);
    wchar_t buf[128], name[64];
    float dt = MAX(0.0f, gpGlobals->curtime - m_flReceived);
    if (dt > 0.2f) dt = 0.2f;
    for (int i = 0; i < m_rows; ++i) {
        g_pVGuiLocalize->ConvertANSIToUnicode(m_row[i].name, name, sizeof(name));
        V_swprintf_safe(buf, L"%d. %ls", m_row[i].rank, name);
        Text(m_small, x, y, buf, m_row[i].local ? yellow : white); y += line;
    }
    y += line;
    TimeRow(x, y, L"Race time", m_elapsed + (m_state == 0 || m_state == 2 ? dt : 0), true); y += line;
    TimeRow(x, y, L"Current lap", m_current + (m_state == 0 || m_state == 2 ? dt : 0), true); y += line;
    TimeRow(x, y, L"Last lap", m_last, m_last > 0); y += line;
    TimeRow(x, y, L"Best lap", m_best, m_best > 0); y += line * 2;
    V_swprintf_safe(buf, L"Lap %d / %d", m_lap, m_laps); Text(m_small, x, y, buf, yellow); y += line;
    V_swprintf_safe(buf, L"Checkpoint %d / %d", m_cp, m_count); Text(m_small, x, y, buf, white); y += line;
    V_swprintf_safe(buf, L"Position %d    Speed %.0f", m_rank, m_speed); Text(m_small, x, y, buf, white);
    int cx = GetWide() / 2, cy = GetTall() * 38 / 100;
    if (m_state == 1) { V_swprintf_safe(buf, L"%d", m_countdown); Text(m_large, cx, cy, buf, yellow, true); Text(m_small, cx, cy + surface()->GetFontTall(m_large), L"Get ready", white, true); }
    else if (m_state == 2) { Text(m_large, cx, cy, L"Melon broken!", yellow, true); V_swprintf_safe(buf, L"Recovering in %.1f", MAX(0.0f, m_recover - dt)); Text(m_small, cx, cy + surface()->GetFontTall(m_large), buf, white, true); }
    else if (m_state == 3) { V_swprintf_safe(buf, L"Finished #%d", m_rank); Text(m_large, cx, cy, buf, yellow, true); }
    else if (m_elapsed < 1.0f) Text(m_large, cx, cy, L"GO!", yellow, true);
}
