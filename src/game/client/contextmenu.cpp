// GabeMod context menu - client DLL, Source SDK 2013 MP
#include "cbase.h"
#include "gabe_permissions.h"
#include "c_baseplayer.h"
#include "c_baseentity.h"
#include "view.h"
#include <math.h>
#include "util_shared.h"
#include "ienginevgui.h"
#include "vgui/ISurface.h"
#include "vgui/IInput.h"
#include "vgui_controls/Panel.h"
#include "vgui_controls/Frame.h"
#include "vgui_controls/Label.h"
#include "vgui_controls/Button.h"
#include "vgui/IScheme.h"
#include "tier0/memdbgon.h"
using namespace vgui;

class CGabeContextMenu : public Panel
{
    DECLARE_CLASS_SIMPLE(CGabeContextMenu, Panel);
public:
    CGabeContextMenu(VPANEL parent) : BaseClass(NULL, "GabeContextMenu")
    {
        SetParent(parent);
        SetPaintBackgroundEnabled(false);
        SetPaintBorderEnabled(false);
        SetVisible(false);
        SetMouseInputEnabled(false);
        SetKeyBoardInputEnabled(false);
        m_pInfo = new Label(this, "Info", "Right-click an entity to edit it.");
        m_pInfo->SetMouseInputEnabled(false);
        m_pInfo->SetFgColor(Color(255, 255, 255, 255));
        m_bEditor = false; m_iTab = 0; m_x = 0; m_y = 0; m_font = INVALID_FONT;
        m_bLeft = false; m_bRight = false;
        m_hTarget = NULL;
        m_bOpen = false;
    }
    void Open()
    {
        if (!GabeMenuAllowed(sbox_contextmenu, "Context menu")) return;

        if (m_bOpen || !engine->IsInGame()) return;
        int w, h; surface()->GetScreenSize(w, h);
        SetBounds(0, 0, w, h);
        m_pInfo->SetBounds(18, 12, w - 36, 24);
        m_pInfo->SetText("Context Menu | Right-click an entity | Release C to close");
        m_hTarget = NULL;
        SetVisible(true);
        MakePopup(false);
        SetKeyBoardInputEnabled(false); // key-up must reach the engine binding
        SetMouseInputEnabled(true);
        MoveToFront();
        input()->SetCursorPos(w / 2, h / 2);
        m_bLeft = input()->IsMouseDown(MOUSE_LEFT); m_bRight = input()->IsMouseDown(MOUSE_RIGHT);
        m_bOpen = true;
    }
    void Close()
    {
        if (!m_bOpen) return;
        m_bEditor = false;
        SetMouseInputEnabled(false);
        SetKeyBoardInputEnabled(false);
        SetVisible(false);
        m_hTarget = NULL;
        m_bOpen = false;
    }
    struct Entry { const char* label; const char* cmd; };
    const Entry* Entries(int& n)
    {
        static const Entry physics[] = {
            {"Freeze","freeze"},{"Unfreeze","unfreeze"},{"Gravity off","gravityoff"},{"Gravity on","gravityon"},
            {"Stop movement","stop"},{"Wake physics","wake"},{"Mass: 1 kg","mass1"},{"Mass: 10 kg","mass10"},
            {"Mass: 50 kg","mass50"},{"Mass: 200 kg","mass200"},{"Mass: 1000 kg","mass1000"},
            {"Reset damping","damping0"},{"High damping","damping5"},{"Debris collision","collisionoff"},{"Normal collision","collisionon"} };
        static const Entry appearance[] = {
            {"White","white"},{"Red","red"},{"Green","green"},{"Blue","blue"},{"Yellow","yellow"},{"Purple","purple"},
            {"Black","black"},{"Orange","orange"},{"Opaque","opaque"},{"50% opacity","transparent"},
            {"Reset skin","skinreset"},{"Cycle bodygroup 1","bodygroup"},{"Reset bodygroups","bodyreset"} };
        static const Entry actions[] = { {"Duplicate prop","duplicate"},{"Extinguish","extinguish"},{"Ignite (5 seconds)","ignite"},{"Rotate 45 degrees","rotate"},{"Undo last spawn","undo"},{"Remove entity","remove"} };
        static const Entry inspect[] = { {"Print entity details","inspect"} };
        if (m_iTab == 0) { n = ARRAYSIZE(physics); return physics; } if (m_iTab == 1) { n = ARRAYSIZE(appearance); return appearance; }
        if (m_iTab == 2) { n = ARRAYSIZE(actions); return actions; } n = ARRAYSIZE(inspect); return inspect;
    }
    bool Hit(int x, int y, int a, int b, int w, int h) { return x >= a && y >= b && x < a + w && y < b + h; }
    void DrawTextAt(int x, int y, const char* text)
    {
        wchar_t wide[256]; int i = 0; for (; text[i] && i < 255; ++i) wide[i] = (unsigned char)text[i]; wide[i] = 0;
        surface()->DrawSetTextFont(m_font); surface()->DrawSetTextColor(255, 255, 255, 255);
        surface()->DrawSetTextPos(x, y); surface()->DrawPrintText(wide, i);
    }
    void DrawButton(int x, int y, int w, int h, const char* label, bool selected, int mx, int my)
    {
        int shade = selected ? 125 : (Hit(mx, my, x, y, w, h) ? 100 : 65);
        surface()->DrawSetColor(shade, shade, shade, 255); surface()->DrawFilledRect(x, y, x + w, y + h);
        surface()->DrawSetColor(145, 145, 145, 255); surface()->DrawOutlinedRect(x, y, x + w, y + h); DrawTextAt(x + 5, y + 5, label);
    }
    virtual void OnThink()
    {
        BaseClass::OnThink();
        if (!m_bOpen) return;
        if (!GabeMenuAllowed(sbox_contextmenu, "Context menu", false)) { Close(); return; }
        if (!engine->IsInGame() || !C_BasePlayer::GetLocalPlayer()) { Close(); return; }
        if (m_bEditor && !m_hTarget.Get()) m_bEditor = false;
        // One input path: poll press edges, independent of child VGUI action signals.
        bool l = input()->IsMouseDown(MOUSE_LEFT), r = input()->IsMouseDown(MOUSE_RIGHT);
        if (r && !m_bRight) SelectTarget();
        if (l && !m_bLeft) ClickEditor();
        m_bLeft = l; m_bRight = r;
        Repaint();
    }
    virtual void PaintBackground() {}
    virtual void Paint()
    {
        surface()->DrawSetColor(40, 40, 40, 220); surface()->DrawFilledRect(10, 8, MIN(GetWide() - 10, 650), 40);
        if (!m_bEditor) return;
        if (m_font == INVALID_FONT) { m_font = surface()->CreateFont(); surface()->SetFontGlyphSet(m_font, "Tahoma", 12, 500, 0, 0, ISurface::FONTFLAG_ANTIALIAS); }
        int mx, my; input()->GetCursorPos(mx, my); ScreenToLocal(mx, my);
        int x = m_x, y = m_y;
        surface()->DrawSetColor(45, 45, 45, 250); surface()->DrawFilledRect(x, y, x + 380, y + 300);
        surface()->DrawSetColor(150, 150, 150, 255); surface()->DrawOutlinedRect(x, y, x + 380, y + 300);
        char title[80]; Q_snprintf(title, sizeof(title), "Entity properties - #%d", m_hTarget.Get() ? m_hTarget->entindex() : 0); DrawTextAt(x + 8, y + 8, title);
        const char* tabs[] = { "Physics","Appearance","Actions","Inspect" };
        for (int i = 0; i < 4; ++i) DrawButton(x + 5 + i * 93, y + 30, 91, 24, tabs[i], i == m_iTab, mx, my);
        int n; const Entry* entries = Entries(n);
        for (int i = 0; i < n; ++i) DrawButton(x + 6 + (i % 2) * 185, y + 60 + (i / 2) * 28, 182, 25, entries[i].label, false, mx, my);
        if (m_iTab == 3) DrawTextAt(x + 8, y + 100, "Detailed properties are printed to console.");
    }
    void ClickEditor()
    {
        if (!m_bEditor)return;
        int x, y; input()->GetCursorPos(x, y); ScreenToLocal(x, y);
        for (int i = 0; i < 4; ++i) if (Hit(x, y, m_x + 5 + i * 93, m_y + 30, 91, 24)) { m_iTab = i; return; }
        int n; const Entry* entries = Entries(n);
        for (int i = 0; i < n; ++i) if (Hit(x, y, m_x + 6 + (i % 2) * 185, m_y + 60 + (i / 2) * 28, 182, 25)) { OnCommand(entries[i].cmd); return; }
        if (!Hit(x, y, m_x, m_y, 380, 300))m_bEditor = false;
    }
    void SelectTarget()
    {
        C_BasePlayer* player = C_BasePlayer::GetLocalPlayer();
        if (!player) return;
        int x, y, w, h; input()->GetCursorPos(x, y); surface()->GetScreenSize(w, h);
        // Construct a world ray from the cursor and current render camera.
        // FOV is the horizontal FOV at the engine's 4:3 reference aspect.
        Vector forward, right, up;
        AngleVectors(MainViewAngles(), &forward, &right, &up);
        float fov = player->GetFOV();
        float tangent = tanf(DEG2RAD(fov) * 0.5f);
        float vertical = tangent * 0.75f;
        float horizontal = vertical * float(w) / MAX(1, h);
        Vector direction = forward + right * ((2.0f * x / MAX(1, w) - 1.0f) * horizontal)
            + up * ((1.0f - 2.0f * y / MAX(1, h)) * vertical);
        VectorNormalize(direction);
        trace_t tr;
        Vector origin = MainViewOrigin();
        UTIL_TraceLine(origin, origin + direction * 2048.0f, MASK_SHOT, player, COLLISION_GROUP_NONE, &tr);
        C_BaseEntity* e = tr.m_pEnt;
        if (!e || e->entindex() <= 0 || e->IsPlayer())
        {
            m_hTarget = NULL;
            m_bEditor = false;
            m_pInfo->SetText("No editable entity under cursor.");
            return;
        }
        m_hTarget = e;
        char text[256];
        Q_snprintf(text, sizeof(text), "Selected entity #%d | model index %d", e->entindex(), e->GetModelIndex());
        m_pInfo->SetText(text);
        ScreenToLocal(x, y);
        m_x = clamp(x, 0, MAX(0, GetWide() - 380)); m_y = clamp(y, 0, MAX(0, GetTall() - 300));
        m_bEditor = true; m_iTab = 0;
    }
    virtual void OnCommand(const char* command)
    {
        C_BaseEntity* e = m_hTarget.Get();
        if (m_bOpen && e)
        {
            // Commands are fixed Menu entries; the server validates independently.
            char cmd[128]; Q_snprintf(cmd, sizeof(cmd), "gabe_context_action %d %s\n", e->entindex(), command);
            engine->ServerCmd(cmd, true);
            Msg("[Context] Sent: %s", cmd);
            if (!Q_stricmp(command, "remove")) m_bEditor = false;
        }
    }
private:
    Label* m_pInfo;
    bool m_bEditor, m_bLeft, m_bRight;
    int m_x, m_y, m_iTab;
    HFont m_font;
    CHandle<C_BaseEntity> m_hTarget;
    bool m_bOpen;
};
static CGabeContextMenu* g_pContext = NULL;
static void OpenContext()
{
    if (!engine->IsInGame()) return;
    if (!g_pContext) g_pContext = new CGabeContextMenu(enginevgui->GetPanel(PANEL_INGAMESCREENS));
    g_pContext->Open();
}
static void CloseContext() { if (g_pContext) g_pContext->Close(); }
static ConCommand context_open("context_open", OpenContext, "Open sandbox context menu", FCVAR_CLIENTDLL);
static ConCommand context_close("context_close", CloseContext, "Close sandbox context menu", FCVAR_CLIENTDLL);
