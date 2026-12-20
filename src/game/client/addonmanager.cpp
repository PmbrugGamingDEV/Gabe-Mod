// Gabe-Mod native VGUI addon manager - CLIENT DLL only.
// Original compact, cool-gray layout using Source-era native controls.
#include "cbase.h"
#include "gabe_addons.h"
#include "filesystem.h"
#include "ienginevgui.h"
#include "igamesystem.h"
#include <vgui/ISurface.h>
#include <vgui/IScheme.h>
#include <vgui_controls/Frame.h>
#include <vgui_controls/PanelListPanel.h>
#include <vgui_controls/ScrollBar.h>
#include <vgui_controls/TextEntry.h>
#include <vgui_controls/Button.h>
#include <vgui_controls/Label.h>
#include "tier0/memdbgon.h"

namespace
{
    void Fill(int x, int y, int w, int h, Color c)
    {
        if (w <= 0 || h <= 0)return;
        vgui::surface()->DrawSetColor(c);
        vgui::surface()->DrawFilledRect(x, y, x + w, y + h);
    }
    void FittedText(vgui::HFont font, int x, int y, int width, const char* str, Color color)
    {
        if (!font || width < 8 || !str || !*str)return;
        wchar_t buf[256]; int n = 0;
        for (; n < 251 && str[n]; ++n)buf[n] = (unsigned char)str[n];
        buf[n] = 0; int tw = 0, th = 0;
        vgui::surface()->GetTextSize(font, buf, tw, th);
        if (tw > width)
        {
            do
            {
                if (n <= 0)return;
                --n; buf[n] = L'.'; buf[n + 1] = L'.'; buf[n + 2] = L'.'; buf[n + 3] = 0;
                vgui::surface()->GetTextSize(font, buf, tw, th);
            } while (tw > width);
            n += 3;
        }
        vgui::surface()->DrawSetTextFont(font);
        vgui::surface()->DrawSetTextColor(color);
        vgui::surface()->DrawSetTextPos(x, y);
        vgui::surface()->DrawPrintText(buf, n);
    }
    bool OwnIcon(const GabeAddonInstalled& entry, const char* name)
    {
        if (!entry.mounted || !*name)return false;
        char relative[320], resolved[1536], local[1536];
        Q_snprintf(relative, sizeof(relative), "materials/%s.vmt", name);
        if (!filesystem->RelativePathToFullPath(relative, "GAME", resolved, sizeof(resolved)))return false;
        Q_snprintf(local, sizeof(local), "%s/%s", entry.info.root, relative);
        for (char* p = resolved; *p; ++p)if (*p == '\\')*p = '/';
        for (char* p = local; *p; ++p)if (*p == '\\')*p = '/';
#ifdef _WIN32
        return !Q_stricmp(resolved, local);
#else
        return !Q_strcmp(resolved, local);
#endif
    }
    class CAddonRow : public vgui::Panel
    {
        DECLARE_CLASS_SIMPLE(CAddonRow, vgui::Panel);
    public:
        CAddonRow(vgui::Panel* parent, vgui::Panel* target, const GabeAddonInstalled& entry) :
            BaseClass(parent, "AddonRow"), m_entry(entry), m_texture(-1), m_font(0), m_title(0)
        {
            SetTall(98); SetPaintBackgroundEnabled(true); SetPaintBorderEnabled(false);
            char cmd[96]; Q_snprintf(cmd, sizeof(cmd), "toggle %s", entry.info.id);
            m_toggle = new vgui::Button(this, "ToggleAddon", entry.requested ? "Disable" : "Enable", target, cmd);
            // Never mount disabled content just to draw its icon.
            char icon[256]; Q_strncpy(icon, entry.info.icon, sizeof(icon));
            if (!OwnIcon(entry, icon))
                Q_snprintf(icon, sizeof(icon), "vgui/%s", entry.info.icon);
            if (entry.info.icon[0] && OwnIcon(entry, icon))
            {
                int id = vgui::surface()->CreateNewTextureID(false);
                if (id >= 0)
                {
                    vgui::surface()->DrawSetTextureFile(id, icon, 1, false);
                    if (vgui::surface()->IsTextureIDValid(id))m_texture = id;
                    else vgui::surface()->DestroyTextureID(id);
                }
            }
        }
        virtual ~CAddonRow()
        {
            if (m_texture >= 0 && vgui::surface())vgui::surface()->DestroyTextureID(m_texture);
        }
        virtual void ApplySchemeSettings(vgui::IScheme* scheme)
        {
            BaseClass::ApplySchemeSettings(scheme);
            m_font = scheme->GetFont("DefaultSmall", false);
            if (!m_font)m_font = scheme->GetFont("Default", false);
            m_title = scheme->GetFont("DefaultBold", false);
            if (!m_title)m_title = scheme->GetFont("Default", false);
        }
        virtual void PerformLayout()
        {
            BaseClass::PerformLayout();
            m_toggle->SetBounds(GetWide() - 104, 62, 94, 27);
        }
        virtual void PaintBackground()
        {
            const int w = GetWide(), h = GetTall();
            const bool pending = m_entry.requested != m_entry.mounted;
            Fill(0, 0, w, h, Color(48, 55, 66, 255));
            Fill(0, 0, 4, h, pending ? Color(226, 165, 70, 255) :
                m_entry.mounted ? Color(103, 171, 145, 255) : Color(111, 119, 132, 255));
            Fill(4, h - 1, w - 4, 1, Color(72, 83, 99, 255));
        }
        virtual void Paint()
        {
            const int w = GetWide();
            const int left = 76, right = w - 119, avail = right - left;
            bool pending = m_entry.requested != m_entry.mounted;
            Fill(13, 13, 52, 52, Color(30, 35, 43, 255));
            if (m_texture >= 0)
            {
                vgui::surface()->DrawSetColor(255, 255, 255, 255);
                vgui::surface()->DrawSetTexture(m_texture);
                vgui::surface()->DrawTexturedRect(14, 14, 64, 64);
            }
            else
            {
                // Neutral monogram rather than borrowing another addon's artwork.
                char letter[2] = { m_entry.info.name[0] ? m_entry.info.name[0] : '?',0 };
                FittedText(m_title, 32, 32, 28, letter, Color(172, 190, 210, 255));
            }
            FittedText(m_title, left, 9, avail, m_entry.info.name, Color(236, 241, 247, 255));
            char text[512];
            Q_snprintf(text, sizeof(text), "Author: %s", m_entry.info.author);
            FittedText(m_font, left, 29, avail, text, Color(194, 204, 216, 255));
            if (m_entry.mounted)
                Q_snprintf(text, sizeof(text), "v%s  |  %d maps", m_entry.info.version, m_entry.mapCount);
            else Q_snprintf(text, sizeof(text), "v%s  |  %s", m_entry.info.version, m_entry.info.id);
            FittedText(m_font, left, 45, avail, text, Color(168, 184, 201, 255));
            // Contact metadata is displayed only when supplied. Never open arbitrary URLs.
            const char* contact = m_entry.info.email[0] ? m_entry.info.email :
                (m_entry.info.website[0] ? m_entry.info.website : m_entry.info.id);
            FittedText(m_font, left, 63, avail, contact, Color(145, 160, 177, 255));
            if (m_entry.info.email[0] && m_entry.info.website[0])
                FittedText(m_font, left, 78, avail, m_entry.info.website, Color(145, 160, 177, 255));
            const char* status = pending ? (m_entry.requested ? "Enable queued" : "Disable queued") :
                (m_entry.mounted ? "Enabled" : "Disabled");
            Fill(w - 108, 9, 98, 30, pending ? Color(94, 72, 40, 255) :
                m_entry.mounted ? Color(42, 77, 67, 255) : Color(65, 71, 81, 255));
            FittedText(m_font, w - 103, 17, 88, status, pending ? Color(251, 203, 125, 255) :
                m_entry.mounted ? Color(153, 229, 190, 255) : Color(206, 212, 221, 255));
        }
    private:
        GabeAddonInstalled m_entry;
        int m_texture;
        vgui::HFont m_font, m_title;
        vgui::Button* m_toggle;
    };

    class CAddonManager : public vgui::Frame
    {
        DECLARE_CLASS_SIMPLE(CAddonManager, vgui::Frame);
    public:
        CAddonManager() :BaseClass(NULL, "GabeAddonManager"), m_ok(false), m_confirmQuit(false)
        {
            m_filter[0] = 0;
            SetParent(enginevgui->GetPanel(PANEL_GAMEUIDLL));
            SetTitle("Gabe-Mod | Addon Manager", true);
            SetSizeable(false); SetMoveable(true); SetDeleteSelfOnClose(false);
            SetMenuButtonVisible(false); SetMinimizeButtonVisible(false); SetMaximizeButtonVisible(false);
            m_search = new vgui::TextEntry(this, "SearchAddons");
            m_searchLabel = new vgui::Label(this, "SearchLabel", "Search");
            m_refresh = new vgui::Button(this, "RefreshAddons", "Refresh", this, "refresh");
            m_list = new vgui::PanelListPanel(this, "InstalledAddons");
            m_list->SetNumColumns(1); m_list->SetFirstColumnWidth(0); m_list->SetVerticalBufferPixels(5);
            m_empty = new vgui::Label(this, "EmptyHint", "No addons found. Install folders in addons/.");
            m_count = new vgui::Label(this, "AddonCount", "");
            m_status = new vgui::Label(this, "RestartStatus", "");
            m_quit = new vgui::Button(this, "QuitToApply", "Quit to apply", this, "quitapply");
            m_close = new vgui::Button(this, "CloseManager", "Close", this, "close");
            m_ok = true; SetVisible(false);
        }
        void Open()
        {
            int sw, sh; vgui::surface()->GetScreenSize(sw, sh);
            int w = MIN(560, sw - 20), h = MIN(458, sh - 20);
            if (w < 320 || h < 240)return;
            SetBounds((sw - w) / 2, (sh - h) / 2, w, h);
            SetVisible(true); MakePopup(); Activate();
            SetMouseInputEnabled(true); SetKeyBoardInputEnabled(true);
            m_filter[0] = 0; m_search->SetText(""); m_confirmQuit = false;
            GabeAddons_RefreshInstalled(); Rebuild(); InvalidateLayout(true); RequestFocus();
        }
        void HideManager()
        {
            SetVisible(false); SetMouseInputEnabled(false); SetKeyBoardInputEnabled(false); m_confirmQuit = false;
        }
        virtual void OnClose() { HideManager(); }
        virtual void OnKeyCodePressed(vgui::KeyCode code)
        {
            if (code == vgui::KeyCode::KEY_ESCAPE) { HideManager(); return; }
            BaseClass::OnKeyCodePressed(code);
        }
        virtual void ApplySchemeSettings(vgui::IScheme* scheme)
        {
            BaseClass::ApplySchemeSettings(scheme);
            if (!m_ok)return;
            m_empty->SetFgColor(Color(211, 219, 231, 255));
            m_count->SetFgColor(Color(26, 34, 45, 255));
            m_status->SetFgColor(Color(26, 34, 45, 255));
            m_searchLabel->SetFgColor(Color(26, 34, 45, 255));
        }
        virtual void PaintBackground()
        {
            Fill(0, 0, GetWide(), GetTall(), Color(123, 139, 158, 255));
            Fill(8, 66, GetWide() - 16, GetTall() - 132, Color(30, 36, 46, 255));
        }
        virtual void PerformLayout()
        {
            BaseClass::PerformLayout(); if (!m_ok)return;
            int w = GetWide(), h = GetTall();
            m_searchLabel->SetBounds(12, 33, 48, 24);
            m_search->SetBounds(63, 33, w - 170, 25);
            m_refresh->SetBounds(w - 99, 33, 87, 25);
            m_list->SetBounds(11, 69, w - 22, h - 138);
            m_empty->SetBounds(23, 80, w - 46, 30);
            m_count->SetBounds(12, h - 62, w - 205, 22);
            m_status->SetBounds(12, h - 36, w - 205, 23);
            m_quit->SetBounds(w - 188, h - 39, 104, 29);
            m_close->SetBounds(w - 78, h - 39, 66, 29);
        }
        virtual void OnThink()
        {
            BaseClass::OnThink(); if (!m_ok || !IsVisible())return;
            char filter[128]; m_search->GetText(filter, sizeof(filter));
            if (Q_stricmp(filter, m_filter))
            {
                Q_strncpy(m_filter, filter, sizeof(m_filter)); m_confirmQuit = false; Rebuild();
            }
        }
        virtual void OnCommand(const char* cmd)
        {
            if (!Q_stricmp(cmd, "close")) { HideManager(); return; }
            if (!Q_stricmp(cmd, "refresh"))
            {
                m_confirmQuit = false; GabeAddons_RefreshInstalled(); Rebuild(); return;
            }
            if (!Q_strnicmp(cmd, "toggle ", 7))
            {
                char id[64]; Q_strncpy(id, cmd + 7, sizeof(id));
                bool found = false, desired = false;
                for (int i = 0; i < GabeAddons_InstalledCount(); ++i)
                {
                    const GabeAddonInstalled* a = GabeAddons_GetInstalled(i);
                    if (a && !Q_stricmp(a->info.id, id)) { found = true; desired = !a->requested; break; }
                }
                bool success = found && GabeAddons_SetEnabled(id, desired);
                m_confirmQuit = false; GabeAddons_RefreshInstalled(); Rebuild();
                if (!success)m_status->SetText("Cannot write addon marker. Check permissions.");
                return;
            }
            if (!Q_stricmp(cmd, "quitapply"))
            {
                if (!GabeAddons_RestartRequired())return;
                if (!m_confirmQuit)
                {
                    m_confirmQuit = true; m_quit->SetText("Confirm quit");
                    m_status->SetText("Quit, then relaunch Gabe-Mod to apply.");
                }
                else
                {
                    HideManager();
                    engine->ClientCmd_Unrestricted("quit\n");
                }
                return;
            }
            BaseClass::OnCommand(cmd);
        }
    private:
        bool m_ok, m_confirmQuit;
        char m_filter[128];
        vgui::PanelListPanel* m_list;
        vgui::TextEntry* m_search;
        vgui::Label* m_searchLabel, * m_empty, * m_count, * m_status;
        vgui::Button* m_refresh, * m_quit, * m_close;

        void Rebuild()
        {
            int scroll = m_list->GetScrollbar() ? m_list->GetScrollbar()->GetValue() : 0;
            m_list->DeleteAllItems();
            int shown = 0, active = 0, total = GabeAddons_InstalledCount();
            for (int i = 0; i < total; ++i)
            {
                const GabeAddonInstalled* a = GabeAddons_GetInstalled(i);
                if (!a)continue;
                if (a->mounted)++active;
                if (m_filter[0] && !Q_stristr(a->info.name, m_filter) && !Q_stristr(a->info.author, m_filter) && !Q_stristr(a->info.id, m_filter))continue;
                m_list->AddItem(NULL, new CAddonRow(m_list, this, *a)); ++shown;
            }
            m_empty->SetVisible(shown == 0);
            m_empty->SetText(total ? "No addons match the search." : "No addons found. Install folders in addons/.");
            m_list->InvalidateLayout(true);
            if (m_list->GetScrollbar())m_list->GetScrollbar()->SetValue(scroll);
            char text[128]; Q_snprintf(text, sizeof(text), "%d installed  /  %d mounted  /  %d shown", total, active, shown);
            m_count->SetText(text);
            bool pending = GabeAddons_RestartRequired();
            m_status->SetText(pending ? "Restart required to apply changes." : "Installed states are up to date.");
            m_quit->SetEnabled(pending); m_quit->SetText("Quit to apply");
        }
    };
    CAddonManager* g_manager = NULL;
    class CAddonManagerSystem : public CAutoGameSystem
    {
    public:
        CAddonManagerSystem() :CAutoGameSystem("GabeAddonManager") {}
        virtual void LevelInitPreEntity() { if (g_manager)g_manager->HideManager(); }
        virtual void Shutdown() { delete g_manager; g_manager = NULL; }
    };
    CAddonManagerSystem s_managerSystem;
    void ToggleManager()
    {
        if (!enginevgui || !enginevgui->GetPanel(PANEL_GAMEUIDLL))return;
        if (!g_manager)g_manager = new CAddonManager;
        if (g_manager->IsVisible())g_manager->HideManager(); else g_manager->Open();
    }
}
CON_COMMAND(gabe_addons_manager, "Open the native Gabe-Mod addon manager.") { ToggleManager(); }
CON_COMMAND(gabemod_modmanager, "Open the native Gabe-Mod addon manager.") { ToggleManager(); }
