// Gabe-Mod - Local map browser for Source SDK Base 2013 Multiplayer.
// Build in the HL2MP CLIENT DLL only.
#include "cbase.h"
#include "ienginevgui.h"
#include "igamesystem.h"
#include "filesystem.h"
#include "gabe_addons.h"
#include "tier1/utlvector.h"
#include <vgui/ISurface.h>
#include <vgui/IScheme.h>
#include <vgui/IInput.h>
#include <vgui_controls/Frame.h>
#include <vgui_controls/Button.h>
#include <vgui_controls/ScrollBar.h>
#include <vgui_controls/TextEntry.h>
#include <vgui_controls/ComboBox.h>
#include <vgui_controls/CheckButton.h>
#include <vgui_controls/Label.h>
#include "tier0/memdbgon.h"

// Keep the dropdown size, indexing and limits in one place.
enum
{
    NEWGAME_MIN_PLAYERS = 1,
    NEWGAME_MAX_PLAYERS = 32,
    NEWGAME_PLAYER_OPTIONS = NEWGAME_MAX_PLAYERS - NEWGAME_MIN_PLAYERS + 1
};

static ConVar gabemod_newgame_maxplayers(
    "gabemod_newgame_maxplayers", "1", FCVAR_ARCHIVE,
    "Maximum players for local games started from the map browser.",
    true, float(NEWGAME_MIN_PLAYERS), true, float(NEWGAME_MAX_PLAYERS));

static ConVar gabemod_newgame_lan(
    "gabemod_newgame_lan", "0", FCVAR_ARCHIVE,
    "Start local games in LAN mode.");

static ConVar gabemod_newgame_filters(
    "gabemod_newgame_filters", "0", FCVAR_ARCHIVE,
    "Show the search and category controls in the map browser.");

namespace
{
    enum
    {
        CAT_SANDBOX, CAT_CHAPTERS, CAT_DM, CAT_CS,
        CAT_EPISODES, CAT_HL2, CAT_OTHER, CAT_ADDONS, CAT_COUNT
    };

    static const char* g_categories[] =
    {
        "Sandbox", "Half-Life 2", "Half-Life 2: Deathmatch",
        "Counter-Strike: Source", "Half-Life 2 Episodes",
        "Half-Life 2 (other maps)", "Other maps", "Addon maps"
    };

    struct ChapterInfo
    {
        const char* map;
        const char* label;
        const char* preview;
    };

    static const ChapterInfo g_chapters[] =
    {
        { "d1_trainstation_01", "Chapter 1", "chapter1" },
        { "d1_trainstation_05", "Chapter 2", "chapter2" },
        { "d1_canals_01", "Chapter 3", "chapter3" },
        { "d1_canals_06", "Chapter 4", "chapter4" },
        { "d1_eli_01", "Chapter 5", "chapter5" },
        { "d1_town_01", "Chapter 6", "chapter6" },
        { "d2_coast_01", "Chapter 7", "chapter7" },
        { "d2_coast_09", "Chapter 8", "chapter8" },
        { "d2_prison_01", "Chapter 9", "chapter9" },
        { "d2_prison_06", "Chapter 9a", "chapter9a" },
        { "d3_c17_01", "Chapter 10", "chapter10" },
        { "d3_c17_06a", "Chapter 11", "chapter11" },
        { "d3_citadel_01", "Chapter 12", "chapter12" },
        { "d3_breen_01", "Chapter 13", "chapter13" }
    };
    enum { CHAPTER_COUNT = sizeof(g_chapters) / sizeof(g_chapters[0]) };

    struct MapEntry
    {
        char name[128];
        char label[128];
        char preview[256];
        char author[128], pack[128];
        int addonIndex, addonOrder;
        int category;
        int chapterOrder;
        int texture;
        bool textureAttempted;
        vgui::Button* button;
    };
    struct MapTile { int index, x, y, w, h; bool plain; };
    struct MapHeading { int category, y, count, addonIndex; };

    static bool StartsWith(const char* s, const char* prefix)
    {
        return Q_strnicmp(s, prefix, Q_strlen(prefix)) == 0;
    }

    static bool SafeMapName(const char* s)
    {
        if (!s || !*s || Q_strlen(s) >= 128)
            return false;

        for (const char* p = s; *p; ++p)
        {
            if (!((*p >= 'a' && *p <= 'z') ||
                (*p >= 'A' && *p <= 'Z') ||
                (*p >= '0' && *p <= '9') ||
                *p == '_' || *p == '-'))
                return false;
        }

        return true;
    }

    static int FindChapter(const char* name)
    {
        for (int i = 0; i < CHAPTER_COUNT; ++i)
            if (!Q_stricmp(name, g_chapters[i].map))
                return i;

        return -1;
    }

    static int CategoryFor(const char* name, int chapter)
    {
        if (chapter >= 0)
            return CAT_CHAPTERS;
        if (StartsWith(name, "gm_") || StartsWith(name, "build_") ||
            StartsWith(name, "gabe") || StartsWith(name, "sandbox_") ||
            StartsWith(name, "construct") || StartsWith(name, "flatgrass"))
            return CAT_SANDBOX;
        if (StartsWith(name, "dm_"))
            return CAT_DM;
        if (StartsWith(name, "de_") || StartsWith(name, "cs_") ||
            StartsWith(name, "as_"))
            return CAT_CS;
        if (StartsWith(name, "ep1_") || StartsWith(name, "ep2_"))
            return CAT_EPISODES;
        if (StartsWith(name, "d1_") || StartsWith(name, "d2_") ||
            StartsWith(name, "d3_"))
            return CAT_HL2;
        return CAT_OTHER;
    }

    // ISurface accepts material names relative to materials/, without .vmt.
    // Also check vgui/ because mounted games often store their icons there.
    static bool UseMaterial(MapEntry& map, const char* relative)
    {
        char full[320];
        Q_snprintf(full, sizeof(full), "materials/%s.vmt", relative);
        if (filesystem->FileExists(full, "GAME"))
        {
            Q_strncpy(map.preview, relative, sizeof(map.preview));
            return true;
        }

        Q_snprintf(full, sizeof(full), "materials/vgui/%s.vmt", relative);
        if (filesystem->FileExists(full, "GAME"))
        {
            Q_snprintf(map.preview, sizeof(map.preview), "vgui/%s", relative);
            return true;
        }

        return false;
    }

    static void FindPreview(MapEntry& map)
    {
        char path[256];

        Q_snprintf(path, sizeof(path), "gabemod/maps/%s", map.name);
        if (UseMaterial(map, path))
            return;

        Q_snprintf(path, sizeof(path), "maps/menu_thumb_%s", map.name);
        if (UseMaterial(map, path))
            return;

        Q_snprintf(path, sizeof(path), "maps/%s", map.name);
        if (UseMaterial(map, path))
            return;

        if (map.chapterOrder >= 0)
        {
            Q_snprintf(path, sizeof(path), "chapters/%s",
                g_chapters[map.chapterOrder].preview);
            UseMaterial(map, path);
        }
    }

    static void ApplyAddonInfo(MapEntry& map)
    {
        map.addonIndex = -1; map.addonOrder = 1000000;
        const GabeAddonMap* meta = GabeAddons_FindMap(map.name);
        if (!meta)return;
        const GabeAddonInfo* addon = GabeAddons_Get(meta->addon);
        if (!addon)return;
        map.category = CAT_ADDONS; map.chapterOrder = -1;
        map.addonIndex = meta->addon; map.addonOrder = meta->order;
        Q_strncpy(map.label, meta->title, sizeof(map.label));
        Q_strncpy(map.author, meta->credits, sizeof(map.author));
        Q_strncpy(map.pack, addon->name, sizeof(map.pack));
        map.preview[0] = 0;
        if (!meta->material[0] || !UseMaterial(map, meta->material))FindPreview(map);
    }

    static int __cdecl CompareMaps(const MapEntry* a, const MapEntry* b)
    {
        if (a->category != b->category)
            return a->category - b->category;
        if (a->category == CAT_CHAPTERS)
            return a->chapterOrder - b->chapterOrder;
        if (a->category == CAT_ADDONS)
        {
            if (a->addonIndex != b->addonIndex)return a->addonIndex - b->addonIndex;
            if (a->addonOrder != b->addonOrder)return a->addonOrder - b->addonOrder;
        }
        return Q_stricmp(a->name, b->name);
    }

    // Every custom rectangle is clipped to the grid, regardless of VGUI state.
    static void Fill(int x, int y, int w, int h, Color color, int pw, int ph)
    {
        if (w <= 0 || h <= 0)
            return;
        const int x0 = max(0, x), y0 = max(0, y);
        const int x1 = min(pw, x + w), y1 = min(ph, y + h);
        if (x1 <= x0 || y1 <= y0)
            return;

        vgui::surface()->DrawSetColor(color);
        vgui::surface()->DrawFilledRect(x0, y0, x1, y1);
    }

    static void Rounded(int x, int y, int w, int h, Color c, int pw, int ph)
    {
        Fill(x + 3, y, w - 6, h, c, pw, ph);
        Fill(x + 1, y + 1, 2, h - 2, c, pw, ph);
        Fill(x + w - 3, y + 1, 2, h - 2, c, pw, ph);
        Fill(x, y + 3, 1, h - 6, c, pw, ph);
        Fill(x + w - 1, y + 3, 1, h - 6, c, pw, ph);
    }

    static int FontHeight(vgui::HFont font)
    {
        return font ? max(1, vgui::surface()->GetFontTall(font)) : 12;
    }

    // Draw a complete line only when it fits vertically. Horizontal clipping
    // uses measured text width (including the actual ellipsis width).
    static void DrawTextInRect(vgui::HFont font, int x, int y,
        int boxW, int boxH, const char* value, Color color, int pw, int ph)
    {
        if (!font || !value || !*value || x < 0 || y < 0 ||
            x >= pw || y >= ph || boxW <= 0 || boxH <= 0)
            return;

        boxW = min(boxW, pw - x);
        boxH = min(boxH, ph - y);
        if (FontHeight(font) > boxH)
            return;

        wchar_t wide[256];
        int n = 0;
        while (n < 255 && value[n])
        {
            wide[n] = static_cast<unsigned char>(value[n]);
            ++n;
        }
        wide[n] = 0;

        int tw, th;
        vgui::surface()->GetTextSize(font, wide, tw, th);
        if (th > boxH)
            return;

        if (tw > boxW)
        {
            n = min(n, 252);
            // Measure the complete resulting string, not an estimated width.
            for (;;)
            {
                wide[n] = L'.';
                wide[n + 1] = L'.';
                wide[n + 2] = L'.';
                wide[n + 3] = 0;
                vgui::surface()->GetTextSize(font, wide, tw, th);
                if (tw <= boxW && th <= boxH)
                {
                    n += 3;
                    break;
                }
                if (n == 0)
                    return;
                --n;
            }
        }

        vgui::surface()->DrawSetTextFont(font);
        vgui::surface()->DrawSetTextColor(color);
        vgui::surface()->DrawSetTextPos(x, y);
        vgui::surface()->DrawPrintText(wide, n);
    }

    // Crop both vertices and UV coordinates. Partially visible previews scroll
    // smoothly without stretching or drawing across the title bar/scrollbar.
    static void DrawPreview(int texture, int x, int y, int w, int h,
        int pw, int ph)
    {
        if (texture < 0 || w <= 0 || h <= 0)
            return;

        int x0 = max(0, x), y0 = max(0, y);
        int x1 = min(pw, x + w), y1 = min(ph, y + h);
        if (x1 <= x0 || y1 <= y0)
            return;

        float u0 = float(x0 - x) / w;
        float v0 = float(y0 - y) / h;
        float u1 = float(x1 - x) / w;
        float v1 = float(y1 - y) / h;

        vgui::surface()->DrawSetColor(255, 255, 255, 255);
        vgui::surface()->DrawSetTexture(texture);
        vgui::surface()->DrawTexturedSubRect(x0, y0, x1, y1, u0, v0, u1, v1);
    }

    // A genuine scheme-styled VGUI button, with wheel events forwarded
    // to the grid so scrolling also works when the pointer is over a button.
    class CMapButton : public vgui::Button
    {
        DECLARE_CLASS_SIMPLE(CMapButton, vgui::Button);
    public:
        CMapButton(vgui::Panel* parent, const char* command)
            : BaseClass(parent, "MapButton", "", parent, command)
        {
            SetKeyBoardInputEnabled(false);
            SetContentAlignment(vgui::Label::a_center);
            SetTextInset(6, 0);
        }

        virtual void OnMouseWheeled(int delta)
        {
            GetParent()->OnMouseWheeled(delta);
        }

        virtual void ApplySchemeSettings(vgui::IScheme* scheme)
        {
            BaseClass::ApplySchemeSettings(scheme);
            vgui::HFont font = scheme->GetFont("DefaultSmall", false);
            if (!font)
                font = scheme->GetFont("Default", false);
            if (font)
                SetFont(font);
            SetContentAlignment(vgui::Label::a_center);
            SetTextInset(6, 0);
        }
    };

    class CMapGrid : public vgui::Panel
    {
        DECLARE_CLASS_SIMPLE(CMapGrid, vgui::Panel);
    public:
        CMapGrid(vgui::Panel* parent, vgui::ScrollBar* scroll)
            : BaseClass(parent, "MapGrid"),
            m_scroll(scroll), m_selected(-1), m_contentHeight(0),
            m_filterCategory(-1), m_lastButtonScroll(-1),
            m_rebuildPending(false), m_font(0), m_small(0), m_header(0)
        {
            m_filter[0] = 0;
            SetMouseInputEnabled(true);
            SetPaintBackgroundEnabled(false);
        }

        virtual ~CMapGrid()
        {
            ReleaseButtons();
            ReleaseTextures();
        }

        virtual void ApplySchemeSettings(vgui::IScheme* scheme)
        {
            BaseClass::ApplySchemeSettings(scheme);
            m_font = scheme->GetFont("Default", false);
            m_small = scheme->GetFont("DefaultSmall", false);
            if (!m_small)
                m_small = m_font;
            m_header = m_font;
            InvalidateLayout();
        }

        void ScanMaps()
        {
            GabeAddons_EnsureMounted();
            ReleaseButtons();
            ReleaseTextures();
            m_maps.RemoveAll();
            m_selected = -1;

            FileFindHandle_t handle = FILESYSTEM_INVALID_FIND_HANDLE;
            const char* entry = filesystem->FindFirstEx("maps/*.bsp", "GAME", &handle);

            while (entry)
            {
                int len = Q_strlen(entry);
                if (!filesystem->FindIsDirectory(handle) &&
                    len > 4 && len - 4 < 128 &&
                    !Q_stricmp(entry + len - 4, ".bsp"))
                {
                    char mapName[128];
                    Q_memcpy(mapName, entry, len - 4);
                    mapName[len - 4] = 0;

                    if (SafeMapName(mapName) && !StartsWith(mapName, "background") &&
                        !StartsWith(mapName, "intro") && !Contains(mapName))
                    {
                        MapEntry map;
                        Q_memset(&map, 0, sizeof(map));
                        map.texture = -1;
                        Q_strncpy(map.name, mapName, sizeof(map.name));
                        map.chapterOrder = FindChapter(map.name);
                        map.category = CategoryFor(map.name, map.chapterOrder);
                        Q_strncpy(map.label, map.chapterOrder >= 0 ?
                            g_chapters[map.chapterOrder].label : map.name,
                            sizeof(map.label));
                        FindPreview(map);
                        ApplyAddonInfo(map);
                        m_maps.AddToTail(map);
                    }
                }
                entry = filesystem->FindNext(handle);
            }

            if (handle != FILESYSTEM_INVALID_FIND_HANDLE)
                filesystem->FindClose(handle);

            // Explicit catalog entries also cover maps a wildcard enumeration
            // might not expose (e.g. mounted content). Loader checks existence.
            for (int i = 0; i < GabeAddons_MapCount(); ++i)
            {
                const GabeAddonMap* meta = GabeAddons_GetMap(i);
                if (!meta || !SafeMapName(meta->map) || Contains(meta->map))continue;
                MapEntry map; Q_memset(&map, 0, sizeof(map)); map.texture = -1; map.chapterOrder = -1;
                Q_strncpy(map.name, meta->map, sizeof(map.name));
                ApplyAddonInfo(map);
                if (map.category == CAT_ADDONS)m_maps.AddToTail(map);
            }
            m_maps.Sort(CompareMaps);
            Rebuild(true);
        }

        void SetFilter(const char* filter, int category)
        {
            if (category == m_filterCategory && !Q_stricmp(filter, m_filter))
                return;
            Q_strncpy(m_filter, filter, sizeof(m_filter));
            m_filterCategory = category;
            m_selected = -1;
            Rebuild(true);
        }

        const MapEntry* Selected() const
        {
            return m_selected >= 0 && m_selected < m_maps.Count() ?
                &m_maps[m_selected] : NULL;
        }

        void Rebuild(bool reset)
        {
            m_tiles.RemoveAll();
            m_headings.RemoveAll();

            const int w = GetWide(), h = GetTall();
            const int gap = 8, margin = 7;
            // Adapt down to two or one column on very narrow screens.
            const int columns = w >= 350 ? 3 : (w >= 220 ? 2 : 1);
            const int tw = (w - 2 * margin - (columns - 1) * gap) / columns;
            const int lineH = FontHeight(m_small);
            const int previewH = max(1, (tw - 6) * 9 / 16);
            const int th = 3 + previewH + 4 + lineH + 2 + lineH + 4;
            const int buttonH = max(26, lineH + 12);

            int y = 8;

            if (tw >= 20 && h > 0)
            {
                const int order[] = { CAT_SANDBOX, CAT_CS, CAT_CHAPTERS,
                    CAT_DM, CAT_EPISODES, CAT_HL2, CAT_ADDONS, CAT_OTHER };

                for (int group = 0; group < CAT_COUNT; ++group)
                {
                    const int cat = order[group];
                    if (m_filterCategory >= 0 && cat != m_filterCategory)
                        continue;

                    // Addon maps have a filter of their own and a separate
                    // titled section for each pack, even when names overlap.
                    int groups = cat == CAT_ADDONS ? GabeAddons_Count() : 1;
                    for (int pack = 0; pack < groups; ++pack)
                    {
                        int addon = cat == CAT_ADDONS ? pack : -1;
                        int count = 0;
                        for (int i = 0; i < m_maps.Count(); ++i)
                            if (MatchesGroup(i, cat, addon))++count;
                        if (!count)continue;
                        MapHeading heading;
                        heading.category = cat; heading.addonIndex = addon;
                        heading.y = y; heading.count = count;
                        m_headings.AddToTail(heading);
                        y += FontHeight(m_header) + 9;
                        for (int pass = 0; pass < 2; ++pass)
                        {
                            bool plain = pass != 0;
                            const int rowH = plain ? buttonH : th;
                            // Full-width native buttons retain title and author
                            // when an addon has no usable preview.
                            const int cols = plain && cat == CAT_ADDONS ? 1 : columns;
                            const int tileW = cols == 1 ? w - 2 * margin : tw;
                            int index = 0;
                            for (int i = 0; i < m_maps.Count(); ++i)
                            {
                                if (!MatchesGroup(i, cat, addon) || plain != (m_maps[i].preview[0] == 0))continue;
                                MapTile tile;
                                tile.index = i;
                                tile.x = margin + (index % cols) * (tileW + gap);
                                tile.y = y + (index / cols) * (rowH + gap);
                                tile.w = tileW; tile.h = rowH; tile.plain = plain;
                                m_tiles.AddToTail(tile); ++index;
                            }
                            y += ((index + cols - 1) / cols) * (rowH + gap);
                        }
                        y += 14;
                    }
                }
            }

            m_contentHeight = y;
            const int visible = max(1, h);
            const int maxScroll = max(0, m_contentHeight - visible);
            const int pos = reset ? 0 : clamp(m_scroll->GetValue(), 0, maxScroll);
            m_scroll->SetRange(0, max(m_contentHeight, visible));
            m_scroll->SetRangeWindow(visible);
            m_scroll->SetValue(pos);
            m_scroll->SetEnabled(maxScroll > 0);
            m_rebuildPending = false;
            UpdateButtons();
            Repaint();
        }

        virtual void PerformLayout()
        {
            BaseClass::PerformLayout();
            Rebuild(false);
        }

        virtual void OnThink()
        {
            BaseClass::OnThink();
            if (m_rebuildPending)
                Rebuild(false);
            else if (m_scroll->GetValue() != m_lastButtonScroll)
                UpdateButtons();
        }

        virtual void OnMouseWheeled(int delta)
        {
            m_scroll->SetValue(clamp(m_scroll->GetValue() - delta * 72,
                0, max(0, m_contentHeight - GetTall())));
            UpdateButtons();
            Repaint();
        }

        virtual void OnCommand(const char* cmd)
        {
            if (StartsWith(cmd, "mapbutton "))
            {
                const char* name = cmd + 10;
                if (!SafeMapName(name))
                    return;

                for (int i = 0; i < m_maps.Count(); ++i)
                {
                    if (!Q_stricmp(m_maps[i].name, name) &&
                        m_maps[i].button && m_maps[i].button->IsVisible())
                    {
                        m_selected = i;
                        GetParent()->OnCommand("launch");
                        return;
                    }
                }
                return;
            }
            BaseClass::OnCommand(cmd);
        }

        virtual void OnCursorMoved(int x, int y)
        {
            BaseClass::OnCursorMoved(x, y);
            Repaint();
        }

        virtual void OnCursorExited()
        {
            BaseClass::OnCursorExited();
            Repaint();
        }

        virtual void OnMousePressed(vgui::MouseCode code)
        {
            if (code != vgui::KeyCode::MOUSE_LEFT)
                return;

            int x, y;
            vgui::input()->GetCursorPos(x, y);
            ScreenToLocal(x, y);

            if (x < 0 || y < 0 || x >= GetWide() || y >= GetTall())
                return;

            y += m_scroll->GetValue();

            for (int i = 0; i < m_tiles.Count(); ++i)
            {
                const MapTile& t = m_tiles[i];
                if (!t.plain && x >= t.x && x < t.x + t.w &&
                    y >= t.y && y < t.y + t.h)
                {
                    m_selected = t.index;
                    Repaint();
                    GetParent()->OnCommand("launch");
                    return;
                }
            }
        }

        virtual void Paint()
        {
            const int w = GetWide(), h = GetTall();
            const int scroll = m_scroll->GetValue();
            const int lineH = FontHeight(m_small);

            Fill(0, 0, w, h, Color(145, 152, 166, 255), w, h);

            if (!m_tiles.Count())
            {
                DrawTextInRect(m_font, 14, 16, w - 28, h - 16,
                    "No maps match this filter.", Color(40, 44, 50, 255), w, h);
                return;
            }

            int mx, my;
            vgui::input()->GetCursorPos(mx, my);
            ScreenToLocal(mx, my);
            const bool mouseInside = mx >= 0 && mx < w && my >= 0 && my < h;

            for (int i = 0; i < m_headings.Count(); ++i)
            {
                const MapHeading& head = m_headings[i];
                int y = head.y - scroll;
                int hh = FontHeight(m_header);

                if (y < 0 || y + hh > h)
                    continue;

                char label[256];
                const GabeAddonInfo* a = GabeAddons_Get(head.addonIndex);
                if (a)Q_snprintf(label, sizeof(label), "Addon: %s - %s (%d)", a->name, a->author, head.count);
                else Q_snprintf(label, sizeof(label), "%s (%d)", g_categories[head.category], head.count);

                DrawTextInRect(m_header, 7, y, w - 14, hh,
                    label, Color(30, 33, 39, 255), w, h);
                Fill(7, y + hh + 3, w - 14, 1,
                    Color(105, 111, 123, 255), w, h);
            }

            for (int i = 0; i < m_tiles.Count(); ++i)
            {
                const MapTile& t = m_tiles[i];
                const int y = t.y - scroll;
                // Native child buttons paint themselves after the grid.
                if (t.plain || y + t.h <= 0 || y >= h)
                    continue;

                MapEntry& map = m_maps[t.index];
                bool selected = m_selected == t.index;
                bool hovered = mouseInside && mx >= t.x && mx < t.x + t.w &&
                    my >= y && my < y + t.h;

                Color border(67, 71, 78, 255), bg(58, 62, 69, 255);
                if (hovered || selected)
                {
                    border = Color(220, 225, 235, 255);
                    bg = Color(77, 83, 94, 255);
                }

                Rounded(t.x, y, t.w, t.h, border, w, h);
                Rounded(t.x + 2, y + 2, t.w - 4, t.h - 4, bg, w, h);

                const int ix = t.x + 3, iy = y + 3;
                const int iw = t.w - 6, ih = max(1, iw * 9 / 16);

                Fill(ix, iy, iw, ih, Color(77, 81, 89, 255), w, h);

                if (iy < h && iy + ih > 0)
                {
                    EnsureTexture(map);
                    if (map.texture >= 0)
                        DrawPreview(map.texture, ix, iy, iw, ih, w, h);
                    // Failed loads are moved to the button rows on the next think.

                }

                // Text never overlaps the preview, another line, or grid edges.
                const int labelY = iy + ih + 4;
                DrawTextInRect(m_small, t.x + 5, labelY,
                    t.w - 10, lineH, map.label, Color(239, 239, 239, 255), w, h);

                // For chapter tiles, show the actual map name. For other maps,
                // show the inferred map group (not an unverified author).
                char by[160];
                const char* detail = map.chapterOrder >= 0 ? map.name : g_categories[map.category];
                if (map.category == CAT_ADDONS)
                {
                    Q_snprintf(by, sizeof(by), "By %s", map.author);
                    detail = by;
                }

                DrawTextInRect(m_small, t.x + 5, labelY + lineH + 2,
                    t.w - 10, lineH, detail, Color(183, 187, 195, 255), w, h);
            }
        }

    private:
        void ReleaseButtons()
        {
            for (int i = 0; i < m_maps.Count(); ++i)
            {
                delete m_maps[i].button;
                m_maps[i].button = NULL;
            }
        }

        // Fit a button label to its real font and content area.
        void SetButtonCaption(vgui::Button* button, const char* name, int width)
        {
            if (m_small)
                button->SetFont(m_small);
            vgui::HFont font = button->GetFont();
            wchar_t text[132];
            int n = 0;
            while (n < 127 && name[n])
            {
                text[n] = static_cast<unsigned char>(name[n]);
                ++n;
            }
            text[n] = 0;

            if (font)
            {
                const int available = max(0, width - 16);
                int tw, th;
                vgui::surface()->GetTextSize(font, text, tw, th);
                if (tw > available)
                {
                    for (;;)
                    {
                        text[n] = L'.';
                        text[n + 1] = L'.';
                        text[n + 2] = L'.';
                        text[n + 3] = 0;
                        vgui::surface()->GetTextSize(font, text, tw, th);
                        if (tw <= available)
                            break;
                        if (n == 0)
                        {
                            text[0] = 0;
                            break;
                        }
                        --n;
                    }
                }
            }
            button->SetText(text);
        }

        void UpdateButtons()
        {
            m_lastButtonScroll = m_scroll->GetValue();
            const int w = GetWide(), h = GetTall();

            // Track which maps are fully visible. Hidden and filtered maps
            // never intercept input or draw any portions of their labels.
            CUtlVector<unsigned char> shown;
            shown.SetCount(m_maps.Count());
            for (int i = 0; i < shown.Count(); ++i)
                shown[i] = 0;

            for (int i = 0; i < m_tiles.Count(); ++i)
            {
                const MapTile& tile = m_tiles[i];
                if (!tile.plain)
                    continue;

                const int y = tile.y - m_lastButtonScroll;
                if (y < 0 || y + tile.h > h ||
                    tile.x < 0 || tile.x + tile.w > w)
                    continue;

                MapEntry& map = m_maps[tile.index];
                if (!map.button)
                {
                    char command[160];
                    Q_snprintf(command, sizeof(command), "mapbutton %s", map.name);
                    map.button = new CMapButton(this, command);
                }
                map.button->SetBounds(tile.x, y, tile.w, tile.h);
                if (map.category == CAT_ADDONS)
                {
                    char caption[256];
                    Q_snprintf(caption, sizeof(caption), "%s  |  By %s", map.label, map.author);
                    SetButtonCaption(map.button, caption, tile.w);
                }
                else SetButtonCaption(map.button, map.name, tile.w);
                map.button->SetVisible(true);
                shown[tile.index] = 1;
            }

            for (int i = 0; i < m_maps.Count(); ++i)
            {
                if (m_maps[i].button && !shown[i])
                {
                    m_maps[i].button->SetArmed(false);
                    m_maps[i].button->SetSelected(false);
                    m_maps[i].button->SetVisible(false);
                }
            }
        }

        void EnsureTexture(MapEntry& map)
        {
            if (map.textureAttempted || !map.preview[0])
                return;
            map.textureAttempted = true;

            int id = vgui::surface()->CreateNewTextureID(false);
            if (id < 0)
            {
                map.preview[0] = 0;
                m_rebuildPending = true;
                return;
            }

            vgui::surface()->DrawSetTextureFile(id, map.preview, 1, false);
            if (!vgui::surface()->IsTextureIDValid(id))
            {
                vgui::surface()->DestroyTextureID(id);
                map.preview[0] = 0;
                m_rebuildPending = true;
                return;
            }
            map.texture = id;
        }

        void ReleaseTextures()
        {
            if (!vgui::surface())
                return;

            for (int i = 0; i < m_maps.Count(); ++i)
            {
                if (m_maps[i].texture >= 0)
                    vgui::surface()->DestroyTextureID(m_maps[i].texture);
                m_maps[i].texture = -1;
                m_maps[i].textureAttempted = false;
            }
        }

        bool Contains(const char* name) const
        {
            for (int i = 0; i < m_maps.Count(); ++i)
                if (!Q_stricmp(m_maps[i].name, name))
                    return true;
            return false;
        }

        bool Matches(int i, int category) const
        {
            const MapEntry& e = m_maps[i];
            return e.category == category && (!m_filter[0] ||
                Q_stristr(e.name, m_filter) || Q_stristr(e.label, m_filter) ||
                Q_stristr(e.author, m_filter) || Q_stristr(e.pack, m_filter));
        }
        bool MatchesGroup(int i, int cat, int addon) const
        {
            return Matches(i, cat) && (cat != CAT_ADDONS || m_maps[i].addonIndex == addon);
        }

        vgui::ScrollBar* m_scroll;
        CUtlVector<MapEntry> m_maps;
        CUtlVector<MapTile> m_tiles;
        CUtlVector<MapHeading> m_headings;
        int m_selected, m_contentHeight, m_filterCategory;
        int m_lastButtonScroll;
        bool m_rebuildPending;
        char m_filter[128];
        vgui::HFont m_font, m_small, m_header;
    };

    class CNewGameMenu : public vgui::Frame
    {
        DECLARE_CLASS_SIMPLE(CNewGameMenu, vgui::Frame);
    public:
        CNewGameMenu()
            : BaseClass(NULL, "GabeModNewGame"), m_ready(false),
            m_seenGameUI(false), m_showFilters(false), m_lastScroll(-1),
            m_lastSlots(NEWGAME_MIN_PLAYERS), m_lastLan(false)
        {
            SetParent(enginevgui->GetPanel(PANEL_GAMEUIDLL));
            SetTitle("Start Local Game", true);
            SetSizeable(false);
            SetMoveable(false);
            SetDeleteSelfOnClose(false);
            SetMenuButtonVisible(false);
            SetMinimizeButtonVisible(false);
            SetMaximizeButtonVisible(false);

            m_search = new vgui::TextEntry(this, "Search");
            m_category = new vgui::ComboBox(this, "Category", 8, false);
            m_categoryIds[0] = m_category->AddItem("All map groups", NULL);
            for (int i = 0; i < CAT_COUNT; ++i)
                m_categoryIds[i + 1] = m_category->AddItem(g_categories[i], NULL);
            m_category->ActivateItemByRow(0);

            m_scroll = new vgui::ScrollBar(this, "MapScroll", true);
            m_grid = new CMapGrid(this, m_scroll);

            // Server options live in a fixed footer, outside the map grid.
            m_slotsLabel = new vgui::Label(this, "MaxPlayersLabel", "Max players:");
            m_slotsLabel->SetContentAlignment(vgui::Label::a_west);
            m_slots = new vgui::ComboBox(this, "MaxPlayers", 8, false);
            for (int slots = NEWGAME_MIN_PLAYERS; slots <= NEWGAME_MAX_PLAYERS; ++slots)
            {
                char label[12];
                Q_snprintf(label, sizeof(label), "%d", slots);
                m_slotsIds[slots - NEWGAME_MIN_PLAYERS] = m_slots->AddItem(label, NULL);
            }
            m_lan = new vgui::CheckButton(this, "LANServer", "LAN server");
            LoadServerOptions();

            m_ready = true;
            HideMenu();
        }

        void Open()
        {
            int sw, sh;
            vgui::surface()->GetScreenSize(sw, sh);
            const int w = min(490, sw - 24);
            const int h = min(800, sh - 44);
            if (w < 250 || h < 200)
                return;

            m_showFilters = gabemod_newgame_filters.GetBool();
            LoadServerOptions();

            if (!m_showFilters)
            {
                m_search->SetText("");
                m_category->ActivateItemByRow(0);
                m_grid->SetFilter("", -1);
            }

            SetBounds((sw - w) / 2, (sh - h) / 2, w, h);
            m_seenGameUI = enginevgui->IsGameUIVisible();
            if (!m_seenGameUI)
                engine->ClientCmd_Unrestricted("gameui_activate\n");

            SetVisible(true);
            MakePopup(false);
            SetMouseInputEnabled(true);
            SetKeyBoardInputEnabled(true);
            Activate();
            InvalidateLayout(true);
            m_grid->ScanMaps();
            SyncFilter();
            m_lastScroll = -1;
            RequestFocus();
        }

        void HideMenu()
        {
            SetVisible(false);
            SetMouseInputEnabled(false);
            SetKeyBoardInputEnabled(false);
        }

        virtual void OnClose()
        {
            HideMenu();
        }

        virtual void OnKeyCodePressed(vgui::KeyCode code)
        {
            if (code == vgui::KeyCode::KEY_ESCAPE)
            {
                HideMenu();
                return;
            }

            if (code == vgui::KeyCode::KEY_F5)
            {
                m_grid->ScanMaps();
                SyncFilter();
                return;
            }

            BaseClass::OnKeyCodePressed(code);
        }

        virtual void PaintBackground()
        {
            const int w = GetWide(), h = GetTall();
            Fill(0, 0, w, h, Color(184, 192, 211, 255), w, h);
            Fill(8, h - 36, w - 16, 28, Color(58, 62, 69, 255), w, h);
        }

        virtual void PerformLayout()
        {
            BaseClass::PerformLayout();
            if (!m_ready)
                return;

            const int w = GetWide(), h = GetTall();
            const int margin = 8, barW = 16, gap = 4;
            int top = 28;

            m_search->SetVisible(m_showFilters);
            m_category->SetVisible(m_showFilters);

            if (m_showFilters)
            {
                const int entryW = (w - 2 * margin - gap) / 2;
                m_search->SetBounds(margin, top, entryW, 24);
                m_category->SetBounds(margin + entryW + gap, top,
                    w - 2 * margin - gap - entryW, 24);
                top += 30;
            }

            const int footerY = h - margin - 28;
            const int gridW = max(1, w - 2 * margin - gap - barW);
            const int gridH = max(1, footerY - gap - top);
            m_grid->SetBounds(margin, top, gridW, gridH);
            m_scroll->SetBounds(margin + gridW + gap, top, barW, gridH);

            const int labelX = margin + 6;
            const int labelW = 76;
            const int slotsX = labelX + labelW + gap;
            const int slotsW = 56;
            const int lanX = slotsX + slotsW + gap + 4;

            m_slotsLabel->SetBounds(labelX, footerY + 2, labelW, 24);
            m_slotsLabel->SetFgColor(Color(239, 239, 239, 255));
            m_slots->SetBounds(slotsX, footerY + 2, slotsW, 24);
            m_lan->SetBounds(lanX, footerY + 2, max(1, w - margin - lanX), 24);

            m_grid->Rebuild(false);
        }

        virtual void OnThink()
        {
            BaseClass::OnThink();
            if (!m_ready || !IsVisible())
                return;

            if (enginevgui->IsGameUIVisible())
                m_seenGameUI = true;
            else if (m_seenGameUI)
            {
                HideMenu();
                return;
            }

            if (m_showFilters != gabemod_newgame_filters.GetBool())
            {
                m_showFilters = gabemod_newgame_filters.GetBool();
                InvalidateLayout(true);
            }

            SyncFilter();
            SyncServerOptions();

            const int scroll = m_scroll->GetValue();
            if (scroll != m_lastScroll)
            {
                m_lastScroll = scroll;
                m_grid->Repaint();
            }
        }

        virtual void OnCommand(const char* cmd)
        {
            if (!Q_strcmp(cmd, "cancel"))
            {
                HideMenu();
                return;
            }

            if (!Q_strcmp(cmd, "refresh"))
            {
                m_grid->ScanMaps();
                SyncFilter();
                return;
            }

            if (!Q_strcmp(cmd, "launch"))
            {
                const MapEntry* e = m_grid->Selected();
                if (!e || !SafeMapName(e->name))
                    return;

                char file[160];
                Q_snprintf(file, sizeof(file), "maps/%s.bsp", e->name);
                if (!filesystem->FileExists(file, "GAME"))
                {
                    m_grid->ScanMaps();
                    SyncFilter();
                    return;
                }

                // Every argument is either validated or an integer ConVar.
                // Use the unrestricted local client command API, not ServerCmd:
                // the player may still be at the main menu with no server.
                SyncServerOptions();
                const int slots = clamp(gabemod_newgame_maxplayers.GetInt(), int(NEWGAME_MIN_PLAYERS), int(NEWGAME_MAX_PLAYERS));
                const int lan = gabemod_newgame_lan.GetBool() ? 1 : 0;
                char command[256];
                Q_snprintf(command, sizeof(command),
                    "disconnect\nsv_lan %d\nmaxplayers %d\nmap %s\n",
                    lan, slots, e->name);

                HideMenu();
                engine->ClientCmd_Unrestricted(command);
                return;
            }

            BaseClass::OnCommand(cmd);
        }

    private:
        void LoadServerOptions()
        {
            m_lastSlots = clamp(gabemod_newgame_maxplayers.GetInt(), int(NEWGAME_MIN_PLAYERS), int(NEWGAME_MAX_PLAYERS));
            m_lastLan = gabemod_newgame_lan.GetBool();

            m_slots->ActivateItemByRow(m_lastSlots - NEWGAME_MIN_PLAYERS);
            m_lan->SetSelected(m_lastLan);
        }

        void SyncServerOptions()
        {
            int slots = m_lastSlots;
            const int id = m_slots->GetActiveItem();
            for (int i = 0; i < NEWGAME_PLAYER_OPTIONS; ++i)
            {
                if (m_slotsIds[i] == id)
                {
                    slots = i + NEWGAME_MIN_PLAYERS;
                    break;
                }
            }

            // Store user changes in the archived settings. If a console
            // command changed a setting instead, refresh the control.
            if (slots != m_lastSlots)
                gabemod_newgame_maxplayers.SetValue(slots);
            else
            {
                slots = clamp(gabemod_newgame_maxplayers.GetInt(), int(NEWGAME_MIN_PLAYERS), int(NEWGAME_MAX_PLAYERS));
                if (slots != m_lastSlots)
                    m_slots->ActivateItemByRow(slots - NEWGAME_MIN_PLAYERS);
            }
            m_lastSlots = slots;

            bool lan = m_lan->IsSelected();
            if (lan != m_lastLan)
                gabemod_newgame_lan.SetValue(lan ? 1 : 0);
            else
            {
                lan = gabemod_newgame_lan.GetBool();
                if (lan != m_lastLan)
                    m_lan->SetSelected(lan);
            }
            m_lastLan = lan;
        }

        void SyncFilter()
        {
            if (!m_showFilters)
            {
                m_grid->SetFilter("", -1);
                return;
            }

            char filter[128];
            m_search->GetText(filter, sizeof(filter));

            int cat = -1;
            int id = m_category->GetActiveItem();
            for (int i = 0; i < CAT_COUNT + 1; ++i)
                if (m_categoryIds[i] == id)
                {
                    cat = i - 1;
                    break;
                }

            m_grid->SetFilter(filter, cat);
        }

        bool m_ready, m_seenGameUI, m_showFilters;
        int m_lastScroll;
        int m_categoryIds[CAT_COUNT + 1];
        int m_lastSlots;
        bool m_lastLan;
        int m_slotsIds[NEWGAME_PLAYER_OPTIONS];
        vgui::Label* m_slotsLabel;
        vgui::ComboBox* m_slots;
        vgui::CheckButton* m_lan;
        vgui::TextEntry* m_search;
        vgui::ComboBox* m_category;
        vgui::ScrollBar* m_scroll;
        CMapGrid* m_grid;
    };

    static CNewGameMenu* g_menu = NULL;

    class CNewGameSystem : public CAutoGameSystem
    {
    public:
        CNewGameSystem() : CAutoGameSystem("GabeModNewGame") {}

        virtual void LevelInitPreEntity()
        {
            if (g_menu)
                g_menu->HideMenu();
        }

        virtual void Shutdown()
        {
            delete g_menu;
            g_menu = NULL;
        }
    };
    static CNewGameSystem g_newGameSystem;

    static void CC_GabeNewGame()
    {
        if (!enginevgui || !enginevgui->GetPanel(PANEL_GAMEUIDLL))
            return;

        if (!g_menu)
            g_menu = new CNewGameMenu;

        if (g_menu->IsVisible())
            g_menu->HideMenu();
        else
            g_menu->Open();
    }

    static ConCommand gabemod_newgame("gabemod_newgame", CC_GabeNewGame,
        "Open the Gabe-Mod local map browser.");
} // namespace
