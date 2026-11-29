// Based on Maestra Fenix's custom loading screen (2017).
// HTML adaptation for Gabe Mod.

#include "cbase.h"
#include "mapload_background.h"
#include "filesystem.h"
#include "KeyValues.h"

#include <vgui/IPanel.h>
#include <vgui/IVGui.h>
#include <ctype.h>

#include "tier0/memdbgon.h"

using namespace vgui;

ConVar gabe_loading_debug(
    "gabe_loading_debug", "0",
    FCVAR_CLIENTDLL,
    "Draw a red loading screen for debugging."
);

//-----------------------------------------------------------------------------
// HTML browser
//-----------------------------------------------------------------------------

CGabeLoadingHTML::CGabeLoadingHTML(CMapLoadBG* parent)
    : BaseClass(parent, "LoadingHTML", true)
{
    m_pOwner = parent;

    SetVisible(true);
    SetEnabled(true);

    SetScrollbarsEnabled(false);
    SetContextMenuEnabled(false);

    SetMouseInputEnabled(false);
    SetKeyBoardInputEnabled(false);
}

void CGabeLoadingHTML::OnFinishRequest(
    const char* url,
    const char* pageTitle,
    const CUtlMap<CUtlString, CUtlString>& headers)
{
    BaseClass::OnFinishRequest(url, pageTitle, headers);

    Msg("[Gabe Loading] Browser finished: %s\n", url);

    if (m_pOwner)
        m_pOwner->OnHTMLReady();
}

//-----------------------------------------------------------------------------
// Loading background
//-----------------------------------------------------------------------------

CMapLoadBG::CMapLoadBG(const char* panelName)
    : BaseClass(NULL, panelName)
{
    m_pHTML = NULL;
    m_bHTMLReady = false;

    Q_strncpy(m_szMapName, "Unknown",
        sizeof(m_szMapName));

    Q_strncpy(m_szGamemode, "Sandbox",
        sizeof(m_szGamemode));

    VPANEL parent = enginevgui->GetPanel(PANEL_GAMEUIDLL);

    if (!parent)
    {
        Warning("[Gabe Loading] GameUI parent unavailable!\n");
    }

    SetParent(parent);

    SetMouseInputEnabled(false);
    SetKeyBoardInputEnabled(false);

    SetPaintEnabled(true);
    SetPaintBackgroundEnabled(true);
    SetPaintBorderEnabled(false);

    SetProportional(false);
    SetAlpha(255);

    SetBgColor(Color(20, 20, 20, 255));

    m_pHTML = new CGabeLoadingHTML(this);

    ResizePanel();

    char path[4096];
    char url[8192];

    if (filesystem->RelativePathToFullPath(
        "resource/loading/index.html",
        "GAME", path, sizeof(path)))
    {
        V_FixSlashes(path, '/');

        Q_snprintf(url, sizeof(url),
            "file:///%s", path);

        Msg("[Gabe Loading] Opening: %s\n", url);

        m_pHTML->OpenURL(url, NULL, true);
    }
    else
    {
        Warning("[Gabe Loading] HTML not found!\n");
    }

    InvalidateLayout(true, true);

    Msg("[Gabe Loading] Background created.\n");
}

CMapLoadBG::~CMapLoadBG()
{}

//-----------------------------------------------------------------------------
// Activation
//-----------------------------------------------------------------------------

void CMapLoadBG::Activate()
{
    Msg("[Gabe Loading] Background activated.\n");

    ResizePanel();

    SetAlpha(255);
    SetVisible(true);

    SetMouseInputEnabled(false);
    SetKeyBoardInputEnabled(false);

    if (m_pHTML)
    {
        m_pHTML->SetVisible(!gabe_loading_debug.GetBool());
    }

    InvalidateLayout(true, false);

    UpdateHTML();
    Repaint();
}

void CMapLoadBG::OnMessage(
    const KeyValues* params,
    VPANEL fromPanel)
{
    if (params &&
        !Q_stricmp(params->GetName(), "Activate"))
    {
        Activate();
        return;
    }

    BaseClass::OnMessage(params, fromPanel);
}

//-----------------------------------------------------------------------------
// Layout
//-----------------------------------------------------------------------------

void CMapLoadBG::ResizePanel()
{
    int wide, tall;

    surface()->GetScreenSize(wide, tall);

    SetBounds(0, 0, wide, tall);

    if (m_pHTML)
    {
        m_pHTML->SetBounds(0, 0, wide, tall);
    }
}

void CMapLoadBG::ApplySchemeSettings(IScheme* pScheme)
{
    BaseClass::ApplySchemeSettings(pScheme);

    SetBgColor(Color(20, 20, 20, 255));
    SetAlpha(255);

    ResizePanel();
}

void CMapLoadBG::PerformLayout()
{
    BaseClass::PerformLayout();

    ResizePanel();
}

//-----------------------------------------------------------------------------
// Native fallback background
//-----------------------------------------------------------------------------

void CMapLoadBG::PaintBackground()
{
    if (gabe_loading_debug.GetBool())
    {
        surface()->DrawSetColor(255, 0, 0, 255);
    }
    else
    {
        surface()->DrawSetColor(20, 20, 20, 255);
    }

    surface()->DrawFilledRect(
        0, 0, GetWide(), GetTall());
}

//-----------------------------------------------------------------------------
// JavaScript validation
//-----------------------------------------------------------------------------

static bool IsSafeScriptString(const char* str)
{
    if (!str)
        return false;

    for (const char* p = str; *p; ++p)
    {
        if (!isalnum((unsigned char)*p) &&
            *p != '_' &&
            *p != '-' &&
            *p != ' ')
        {
            return false;
        }
    }

    return true;
}

//-----------------------------------------------------------------------------
// Browser ready
//-----------------------------------------------------------------------------

void CMapLoadBG::OnHTMLReady()
{
    m_bHTMLReady = true;

    Msg("[Gabe Loading] HTML is ready.\n");

    UpdateHTML();
}

void CMapLoadBG::UpdateHTML()
{
    if (!m_pHTML || !m_bHTMLReady)
        return;

    char js[1024];

    Q_snprintf(js, sizeof(js),
        "SetMap('%s');"
        "SetGamemode('%s');",
        m_szMapName,
        m_szGamemode);

    m_pHTML->RunJavascript(js);
}

//-----------------------------------------------------------------------------
// Loading information
//-----------------------------------------------------------------------------

void CMapLoadBG::SetMapName(const char* mapName)
{
    if (!IsSafeScriptString(mapName))
        return;

    Q_strncpy(m_szMapName, mapName,
        sizeof(m_szMapName));

    UpdateHTML();
}

void CMapLoadBG::SetGamemode(const char* gamemode)
{
    if (!IsSafeScriptString(gamemode))
        return;

    Q_strncpy(m_szGamemode, gamemode,
        sizeof(m_szGamemode));

    UpdateHTML();
}