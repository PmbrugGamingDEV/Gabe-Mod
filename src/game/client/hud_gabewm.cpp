#include "cbase.h"
#include "hud.h"
#include "hudelement.h"
#include "iclientmode.h"

#include <vgui/ISurface.h>
#include <vgui/IScheme.h>
#include <vgui_controls/Panel.h>

#include "tier0/memdbgon.h"

ConVar cl_watermark("cl_watermark", "1", FCVAR_ARCHIVE);

class CHudWatermark : public CHudElement,
    public vgui::Panel
{
    DECLARE_CLASS_SIMPLE(CHudWatermark, vgui::Panel);

public:
    CHudWatermark(const char* pElementName)
        : CHudElement(pElementName),
        BaseClass(NULL, "HudWatermark")
    {
        SetParent(g_pClientMode->GetViewport());

        SetPaintBackgroundEnabled(false);
        SetMouseInputEnabled(false);
        SetKeyBoardInputEnabled(false);
        SetHiddenBits(0);

        m_hFont = 0;
        m_hSmallFont = 0;
    }

    virtual void ApplySchemeSettings(vgui::IScheme* pScheme)
    {
        BaseClass::ApplySchemeSettings(pScheme);

        m_hFont = pScheme->GetFont("Default", true);
        m_hSmallFont = pScheme->GetFont("DefaultSmall", true);

        SetPaintBackgroundEnabled(false);
    }

    virtual bool ShouldDraw()
    {
        return cl_watermark.GetBool() &&
            engine->IsInGame() &&
            CHudElement::ShouldDraw();
    }

    virtual void OnThink()
    {
        SetBounds(0, 0, ScreenWidth(), ScreenHeight());
    }

    virtual void Paint()
    {
        if (!m_hFont || !m_hSmallFont)
            return;

        int screenW = GetWide();
        int gradientWidth = XRES(110);
        int gradientHeight = YRES(23);

        // Horizontal fading background.
        for (int i = 0; i < gradientWidth; i++)
        {
            float fraction = (float)i / gradientWidth;
            int alpha = (int)(fraction * 110.0f);

            vgui::surface()->DrawSetColor(0, 0, 0, alpha);

            vgui::surface()->DrawFilledRect(
                screenW - gradientWidth + i,
                0,
                screenW - gradientWidth + i + 1,
                gradientHeight
            );
        }

        DrawWatermarkText(
            L"Gabe Mod 9.0",
            m_hFont,
            YRES(1),
            255
        );

        DrawWatermarkText(
            L"https://sites.google.com/view/pmbruggaming",
            m_hSmallFont,
            YRES(1) + vgui::surface()->GetFontTall(m_hFont),
            230
        );
    }

private:

    void DrawWatermarkText(
        const wchar_t* text,
        vgui::HFont font,
        int y,
        int alpha)
    {
        int width, height;

        vgui::surface()->GetTextSize(
            font, text, width, height
        );

        int x = GetWide() - width - XRES(2);

        vgui::surface()->DrawSetTextFont(font);

        // Black shadow.
        vgui::surface()->DrawSetTextColor(
            0, 0, 0, alpha
        );

        vgui::surface()->DrawSetTextPos(x + 1, y + 1);

        vgui::surface()->DrawPrintText(
            text, wcslen(text)
        );

        // White foreground.
        vgui::surface()->DrawSetTextColor(
            255, 255, 255, alpha
        );

        vgui::surface()->DrawSetTextPos(x, y);

        vgui::surface()->DrawPrintText(
            text, wcslen(text)
        );
    }

    vgui::HFont m_hFont;
    vgui::HFont m_hSmallFont;
};

DECLARE_HUDELEMENT(CHudWatermark);