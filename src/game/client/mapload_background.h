// Based on Maestra Fenix's custom loading screen (2017).
// HTML adaptation for Gabe Mod.

#ifndef MAPLOAD_BACKGROUND_H
#define MAPLOAD_BACKGROUND_H

#ifdef _WIN32
#pragma once
#endif

#include "vgui/ISurface.h"
#include "vgui_controls/EditablePanel.h"
#include "vgui_controls/HTML.h"
#include "ienginevgui.h"

class CMapLoadBG;

class CGabeLoadingHTML : public vgui::HTML
{
    DECLARE_CLASS_SIMPLE(CGabeLoadingHTML, vgui::HTML);

public:
    CGabeLoadingHTML(CMapLoadBG* parent);

    void OnFinishRequest(
        const char* url,
        const char* pageTitle,
        const CUtlMap<CUtlString, CUtlString>& headers
    ) override;

private:
    CMapLoadBG* m_pOwner;
};

class CMapLoadBG : public vgui::EditablePanel
{
    DECLARE_CLASS_SIMPLE(
        CMapLoadBG, vgui::EditablePanel);

public:
    CMapLoadBG(const char* panelName);
    ~CMapLoadBG();

    void Activate();

    void SetMapName(const char* mapName);
    void SetGamemode(const char* gamemode);

    void OnHTMLReady();
    void UpdateHTML();
    void ResizePanel();

protected:
    void ApplySchemeSettings(vgui::IScheme* pScheme) override;
    void PerformLayout() override;
    void PaintBackground() override;

    void OnMessage(
        const KeyValues* params,
        vgui::VPANEL fromPanel) override;

private:
    CGabeLoadingHTML* m_pHTML;

    bool m_bHTMLReady;

    char m_szMapName[256];
    char m_szGamemode[128];
};

#endif