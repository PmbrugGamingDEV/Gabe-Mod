//=========================================================
// Gabe Mod - Notification HUD
// Source SDK Base 2007 / 2013
//
// GMod-style hints, undo messages and notifications.
//=========================================================

#include "cbase.h"
#include "gabe_achievements.h"
#include "hud.h"
#include "hudelement.h"
#include "hud_macros.h"
#include "iclientmode.h"
#include "c_baseplayer.h"
#include "c_basecombatweapon.h"
#include "filesystem.h"

#include <vgui/ISurface.h>
#include <vgui/IScheme.h>
#include <vgui_controls/Panel.h>

#include "tier1/utlvector.h"
#include <stdlib.h>

#include "tier0/memdbgon.h"

using namespace vgui;

//=========================================================
// ConVars
//=========================================================

static ConVar gabe_hints(
    "gabe_hints", "0", FCVAR_ARCHIVE,
    "Enable startup hints.");

static ConVar gabe_notification_sounds(
    "gabe_notification_sounds", "1", FCVAR_ARCHIVE,
    "Enable notification sounds.");

static ConVar gabe_notification_duration(
    "gabe_notification_duration", "7", FCVAR_ARCHIVE,
    "Startup notification duration.");

static ConVar gabe_notification_y(
    "gabe_notification_y", "0.78", FCVAR_ARCHIVE,
    "Vertical notification position.");

static ConVar gabe_notification_scale(
    "gabe_notification_scale", "1.0", FCVAR_ARCHIVE,
    "Notification size multiplier.");

static ConVar gabe_notification_alpha(
    "gabe_notification_alpha", "175", FCVAR_ARCHIVE,
    "Notification background opacity.");

static ConVar gabe_notification_max(
    "gabe_notification_max", "3", FCVAR_ARCHIVE,
    "Maximum visible notifications.");

static ConVar gabe_notification_startdelay(
    "gabe_notification_startdelay", "2", FCVAR_ARCHIVE,
    "Delay before startup hints appear.");

static ConVar gabe_notification_interval(
    "gabe_notification_interval", "12", FCVAR_ARCHIVE,
    "Interval between startup hints.");

//=========================================================
// Notification types
//=========================================================

static ConVar gabe_notification_events("gabe_notification_events", "1", FCVAR_ARCHIVE, "Notify when a new weapon is acquired.");
static ConVar gabe_notification_pickups("gabe_notification_pickups", "1", FCVAR_ARCHIVE, "Notify when health or armor is gained.");
static ConVar gabe_notification_repeat_hints("gabe_notification_repeat_hints", "0", FCVAR_ARCHIVE, "Repeat hints after the initial sequence.");

enum GabeNotificationType
{
    GABE_NOTIFY_HINT = 0,
    GABE_NOTIFY_GENERIC = 1,
    GABE_NOTIFY_ERROR = 2,
    GABE_NOTIFY_UNDO = 3,
    GABE_NOTIFY_SUCCESS = 4,
    GABE_NOTIFY_WARNING = 5,
    GABE_NOTIFY_SPAWN = 6,
    GABE_NOTIFY_REMOVE = 7,
    GABE_NOTIFY_WEAPON = 8,
    GABE_NOTIFY_HEALTH = 9,
    GABE_NOTIFY_ARMOR = 10,
    GABE_NOTIFY_AMMO = 11,
    GABE_NOTIFY_LIMIT = 12,
    GABE_NOTIFY_ACHIEVEMENT = 13,
    GABE_NOTIFY_PLAYER = 14,
    GABE_NOTIFY_SAVE = 15,
    GABE_NOTIFY_LOAD = 16,
    GABE_NOTIFY_TOOL = 17,
    GABE_NOTIFY_OBJECTIVE = 18,
    GABE_NOTIFY_MONEY = 19,
    GABE_NOTIFY_COUNT
};

static ConVar gabe_notification_sound_mode("gabe_notification_sound_mode", "1", FCVAR_ARCHIVE, "0 = original random drips, 1 = type-specific sounds.");
static ConVar gabe_notification_sound_interval("gabe_notification_sound_interval", "0.3", FCVAR_ARCHIVE, "Minimum seconds between notification sounds.");

struct GabeNotificationStyle_t
{
    const char* name;
    const wchar_t* icon;
    int r, g, b;
    const char* sound;
};

static const GabeNotificationStyle_t g_NotificationStyles[] =
{
    { "hint", L"?", 65, 165, 255, "ambient/water/drip1.wav" },
    { "info", L"i", 80, 190, 255, "buttons/button14.wav" },
    { "error", L"!", 255, 70, 55, "buttons/button10.wav" },
    { "undo", L"<", 255, 215, 75, "buttons/button15.wav" },
    { "success", L"+", 90, 230, 100, "buttons/button9.wav" },
    { "warning", L"!", 255, 185, 45, "buttons/button8.wav" },
    { "spawn", L"S", 110, 210, 255, "buttons/button24.wav" },
    { "remove", L"X", 240, 130, 90, "buttons/button16.wav" },
    { "weapon", L"W", 220, 220, 235, "items/gunpickup2.wav" },
    { "health", L"+", 100, 255, 125, "items/smallmedkit1.wav" },
    { "armor", L"A", 80, 170, 255, "items/battery_pickup.wav" },
    { "ammo", L"A+", 230, 210, 130, "items/ammo_pickup.wav" },
    { "limit", L"!", 255, 85, 60, "buttons/button10.wav" },
    { "achievement", L"*", 255, 215, 80, "ui/achievement_earned.wav" },
    { "player", L"P", 180, 215, 255, "buttons/button17.wav" },
    { "save", L"D", 130, 240, 190, "buttons/button3.wav" },
    { "load", L"L", 170, 190, 255, "buttons/button4.wav" },
    { "tool", L"T", 210, 165, 255, "buttons/button5.wav" },
    { "objective", L">", 255, 230, 130, "buttons/button6.wav" },
    { "money", L"$", 115, 230, 110, "buttons/button9.wav" },
};

static int GabeParseNotificationType(const char* value)
{
    if (!value || !value[0]) return GABE_NOTIFY_GENERIC;
    for (int i = 0; i < GABE_NOTIFY_COUNT; ++i)
        if (!Q_stricmp(value, g_NotificationStyles[i].name)) return i;
    char* end = NULL;
    long type = strtol(value, &end, 10);
    if (end && *end == 0 && end != value && type >= 0 && type < GABE_NOTIFY_COUNT)
        return (int)type;
    return GABE_NOTIFY_GENERIC;
}

//=========================================================
// Startup hints
//=========================================================

static const char* g_StartupHints[] =
{
    "Press Q to open the spawn menu.",
    "Hold C and right-click a prop to edit its properties.",
    "Press Z to undo your last spawned object."
};

//=========================================================
// Notification data
//=========================================================

struct GabeNotification_t
{
    wchar_t text[256];

    int type;

    float startTime;
    float duration;
    float currentY;

    bool initialized;
};

//=========================================================
// HUD declaration
//=========================================================

class CHudGabeNotifications :
    public CHudElement,
    public Panel
{
    DECLARE_CLASS_SIMPLE(
        CHudGabeNotifications, Panel);

public:

    CHudGabeNotifications(
        const char* pElementName);

    virtual void Init();
    virtual void VidInit();

    virtual void LevelInit();
    virtual void LevelShutdown();

    virtual void OnThink();
    virtual void Paint();

    virtual bool ShouldDraw();

    virtual void ApplySchemeSettings(
        IScheme* pScheme);

    void AddNotification(
        const char* text,
        int type,
        float duration);

    void AddUndoNotification(
        const char* name);

    void ClearNotifications();

private:

    void PollGameplay(C_BasePlayer* player, float now);
    void ResetGameplay();
    bool m_bPlayerSample;
    bool m_bWasAlive;
    int m_iLastHealth, m_iLastArmor;
    CHandle<C_BaseCombatWeapon> m_PreviousWeapons[MAX_WEAPONS];
    float m_flNextPoll, m_flReadyTime, m_flNextPickupNotice;
    void PlayNotificationSound(int type);

    void UpdateScreenBounds();
    void UpdateNotificationFonts();
    int m_iFontSize;
    int m_iIconSize;

    void DrawShadowedText(
        HFont font,
        const wchar_t* text,
        int x,
        int y,
        Color color);

    void DrawUndoIcon(
        int x,
        int y,
        int size,
        int alpha);

    CUtlVector<GabeNotification_t> m_Notifications;

    HFont m_hTextFont;
    HFont m_hIconFont;

    bool m_bStartupFinished;

    int m_iStartupIndex;

    float m_flNextHintTime;
};

DECLARE_HUDELEMENT(CHudGabeNotifications);

//=========================================================
// Constructor
//=========================================================

CHudGabeNotifications::CHudGabeNotifications(
    const char* pElementName)
    : CHudElement(pElementName),
    BaseClass(NULL, "HudGabeNotifications")
{
    SetParent(g_pClientMode->GetViewport());

    SetPaintBackgroundEnabled(false);
    SetPaintBorderEnabled(false);

    SetMouseInputEnabled(false);
    SetKeyBoardInputEnabled(false);

    SetProportional(false);

    SetHiddenBits(HIDEHUD_MISCSTATUS);

    ResetGameplay();
    m_iFontSize = 0;
    m_iIconSize = 0;
    m_hTextFont = INVALID_FONT;
    m_hIconFont = INVALID_FONT;

    m_bStartupFinished = false;
    m_iStartupIndex = 0;
    m_flNextHintTime = 0.0f;

    SetVisible(true);
}

//=========================================================
// Initialization
//=========================================================

void CHudGabeNotifications::Init()
{
    ClearNotifications();
}

void CHudGabeNotifications::VidInit()
{
    UpdateScreenBounds();

    InvalidateLayout(true, true);
}

void CHudGabeNotifications::LevelInit()
{
    ClearNotifications();
    ResetGameplay();

    m_bStartupFinished = false;
    m_iStartupIndex = 0;
    m_flNextHintTime = 0.0f;

    UpdateScreenBounds();

    SetVisible(true);
}

void CHudGabeNotifications::LevelShutdown()
{
    ClearNotifications();
    ResetGameplay();

    m_bStartupFinished = true;
    m_flNextHintTime = 0.0f;
}

//=========================================================
// Scheme
//=========================================================

void CHudGabeNotifications::ApplySchemeSettings(
    IScheme* pScheme)
{
    BaseClass::ApplySchemeSettings(pScheme);

    m_iFontSize = 0;
    m_iIconSize = 0;
    SetPaintBackgroundEnabled(false);
    SetPaintBorderEnabled(false);
    UpdateScreenBounds();
}

void CHudGabeNotifications::UpdateNotificationFonts()
{
    int sw, sh;
    surface()->GetScreenSize(sw, sh);
    if (sh <= 0) return;

    const float scale = clamp((float)sh / 1080.0f, 0.65f, 3.0f)
        * clamp(gabe_notification_scale.GetFloat(), 0.5f, 3.0f);
    const int textSize = MAX(12, (int)(18.0f * scale + 0.5f));
    const int iconSize = MAX(16, (int)(24.0f * scale + 0.5f));

    if (m_hTextFont == INVALID_FONT)
        m_hTextFont = surface()->CreateFont();
    if (m_hIconFont == INVALID_FONT)
        m_hIconFont = surface()->CreateFont();

    if (m_iFontSize != textSize)
    {
        if (surface()->SetFontGlyphSet(m_hTextFont, "Tahoma", textSize,
            700, 0, 0, ISurface::FONTFLAG_ANTIALIAS))
            m_iFontSize = textSize;
    }
    if (m_iIconSize != iconSize)
    {
        if (surface()->SetFontGlyphSet(m_hIconFont, "Tahoma", iconSize,
            700, 0, 0, ISurface::FONTFLAG_ANTIALIAS))
            m_iIconSize = iconSize;
    }
}

//=========================================================
// Screen resolution
//=========================================================

void CHudGabeNotifications::UpdateScreenBounds()
{
    int w, h;

    surface()->GetScreenSize(w, h);

    if (w <= 0 || h <= 0)
        return;

    if (GetWide() != w || GetTall() != h)
    {
        SetBounds(0, 0, w, h);
    }

    UpdateNotificationFonts();
}

//=========================================================
// Sound
//=========================================================

static bool GabeTryNotificationSound(const char* sound)
{
    if (!filesystem || !sound || !sound[0]) return false;
    char path[256];
    Q_snprintf(path, sizeof(path), "sound/%s", sound);
    if (!filesystem->FileExists(path, "GAME")) return false;
    surface()->PlaySound(sound);
    return true;
}

void CHudGabeNotifications::PlayNotificationSound(int type)
{
    if (!gabe_notification_sounds.GetBool()) return;
    type = clamp(type, 0, (int)GABE_NOTIFY_COUNT - 1);
    if (gabe_notification_sound_mode.GetBool() &&
        GabeTryNotificationSound(g_NotificationStyles[type].sound)) return;

    // Original drip fallback for missing assets or legacy sound mode.
    char sound[128];
    Q_snprintf(sound, sizeof(sound), "ambient/water/drip%d.wav", RandomInt(1, 4));
    if (!GabeTryNotificationSound(sound))
        GabeTryNotificationSound("buttons/button14.wav");
}

//=========================================================
// Add generic notification
//=========================================================

void CHudGabeNotifications::AddNotification(
    const char* text,
    int type,
    float duration)
{
    if (!text || !text[0])
        return;

    GabeNotification_t notification;

    V_UTF8ToUnicode(
        text,
        notification.text,
        sizeof(notification.text));

    notification.type = clamp(
        type,
        (int)GABE_NOTIFY_HINT,
        (int)GABE_NOTIFY_COUNT - 1);

    notification.startTime =
        gpGlobals->realtime;

    notification.duration =
        clamp(duration, 1.0f, 60.0f);

    notification.currentY = 0.0f;
    notification.initialized = false;

    const int maxNotifications = clamp(
        gabe_notification_max.GetInt(),
        1, 6);

    while (m_Notifications.Count() >=
        maxNotifications)
    {
        m_Notifications.Remove(0);
    }

    m_Notifications.AddToTail(notification);

    static float lastSound = -100.0f;
    if (gpGlobals->realtime < lastSound || gpGlobals->realtime - lastSound >= clamp(gabe_notification_sound_interval.GetFloat(), 0.0f, 5.0f))
    {
        PlayNotificationSound(notification.type);
        lastSound = gpGlobals->realtime;
    }

    Repaint();
}

//=========================================================
// Undo notification
//=========================================================

void CHudGabeNotifications::AddUndoNotification(
    const char* name)
{
    if (!name || !name[0])
        name = "Entity";

    char text[256];

    Q_snprintf(
        text,
        sizeof(text),
        "Undone %s",
        name);

    AddNotification(
        text,
        GABE_NOTIFY_UNDO,
        4.0f);
}

//=========================================================
// Clear notifications
//=========================================================

void CHudGabeNotifications::ClearNotifications()
{
    m_Notifications.RemoveAll();

    Repaint();
}

//=========================================================
// Visibility
//=========================================================

bool CHudGabeNotifications::ShouldDraw()
{
    // Do not check the notification count here.
    // The HUD must remain active so startup hints
    // can be generated even when the list is empty.

    if (!engine->IsInGame())
        return false;

    if (engine->IsLevelMainMenuBackground())
        return false;

    return CHudElement::ShouldDraw();
}

//=========================================================
// Startup hints and notification cleanup
//=========================================================

void CHudGabeNotifications::OnThink()
{
    BaseClass::OnThink();

    UpdateScreenBounds();

    const float now = gpGlobals->realtime;

    // Remove expired notifications.

    for (int i = m_Notifications.Count() - 1;
        i >= 0; --i)
    {
        const GabeNotification_t& n =
            m_Notifications[i];

        if (now >= n.startTime + n.duration)
        {
            m_Notifications.Remove(i);
        }
    }

    if (!engine->IsInGame())
        return;

    if (engine->IsLevelMainMenuBackground())
        return;

    C_BasePlayer* pPlayer =
        C_BasePlayer::GetLocalPlayer();

    if (!pPlayer) { ResetGameplay(); return; }
    PollGameplay(pPlayer, now);
    if (!pPlayer->IsAlive()) return;

    if (!gabe_hints.GetBool() ||
        m_bStartupFinished)
    {
        return;
    }

    // Begin the sequence after entering the map.

    if (m_flNextHintTime == 0.0f)
    {
        m_flNextHintTime =
            now + MAX(
                0.0f,
                gabe_notification_startdelay.GetFloat());
    }

    if (now < m_flNextHintTime)
        return;

    if (m_iStartupIndex >=
        ARRAYSIZE(g_StartupHints))
    {
        if (!gabe_notification_repeat_hints.GetBool()) { m_bStartupFinished = true; return; }
        m_iStartupIndex = 0;
    }

    AddNotification(
        g_StartupHints[m_iStartupIndex],
        GABE_NOTIFY_HINT,
        gabe_notification_duration.GetFloat());

    ++m_iStartupIndex;

    m_flNextHintTime =
        now + MAX(
            10.0f,
            gabe_notification_interval.GetFloat());

    if (m_iStartupIndex >= ARRAYSIZE(g_StartupHints))
    {
        if (gabe_notification_repeat_hints.GetBool()) m_flNextHintTime = now + 30.0f;
        else m_bStartupFinished = true;
    }
}

void CHudGabeNotifications::ResetGameplay()
{
    m_bPlayerSample = false;
    m_bWasAlive = false;
    m_iLastHealth = m_iLastArmor = 0;
    m_flNextPoll = m_flReadyTime = m_flNextPickupNotice = 0.0f;
    for (int i = 0; i < MAX_WEAPONS; ++i)
        m_PreviousWeapons[i] = NULL;
}

void CHudGabeNotifications::PollGameplay(C_BasePlayer* p, float now)
{
    if (!gabe_notification_events.GetBool()) { ResetGameplay(); return; }
    if (now < m_flNextPoll) return;
    m_flNextPoll = now + 0.2f;
    if (!p->IsAlive()) { ResetGameplay(); return; }

    const int health = p->GetHealth();
    if (!m_bPlayerSample || !m_bWasAlive)
        m_flReadyTime = now + 1.0f; // Ignore initial spawn loadout.
    const bool notify = m_bPlayerSample && now >= m_flReadyTime;
    int newCount = 0;
    C_BaseCombatWeapon* newest = NULL;
    for (int i = 0; i < MAX_WEAPONS; ++i)
    {
        C_BaseCombatWeapon* weapon = p->GetWeapon(i);
        if (!weapon) continue;
        bool known = false;
        for (int j = 0; j < MAX_WEAPONS; ++j)
            if (m_PreviousWeapons[j].Get() == weapon) { known = true; break; }
        if (!known) { ++newCount; newest = weapon; }
    }
    for (int i = 0; i < MAX_WEAPONS; ++i)
        m_PreviousWeapons[i] = p->GetWeapon(i);

    char msg[256];
    if (notify && newCount > 0)
    {
        if (newCount == 1 && newest)
        {
            const char* name = newest->GetClassname();
            if (!Q_strnicmp(name, "weapon_", 7)) name += 7;
            char readable[128];
            Q_strncpy(readable, name, sizeof(readable));
            for (char* c = readable; *c; ++c) if (*c == '_') *c = ' ';
            if (readable[0] >= 'a' && readable[0] <= 'z') readable[0] -= 'a' - 'A';
            Q_snprintf(msg, sizeof(msg), "Weapon acquired: %s", readable);
        }
        else Q_snprintf(msg, sizeof(msg), "%d weapons acquired", newCount);
        AddNotification(msg, GABE_NOTIFY_WEAPON, 3.0f);
        m_flNextPickupNotice = now + 1.5f;
    }
    else if (notify && gabe_notification_pickups.GetBool() && now >= m_flNextPickupNotice)
    {
        const int hp = MAX(0, health - m_iLastHealth);
        if (hp > 0)
        {
            if (hp) Q_snprintf(msg, sizeof(msg), "Health +%d", hp);
            AddNotification(msg, GABE_NOTIFY_HEALTH, 3.0f);
            m_flNextPickupNotice = now + 1.5f;
        }
    }
    m_bPlayerSample = m_bWasAlive = true;
    m_iLastHealth = health;
}

//=========================================================
// Shadowed text
//=========================================================

void CHudGabeNotifications::DrawShadowedText(
    HFont font,
    const wchar_t* text,
    int x,
    int y,
    Color color)
{
    if (!text || font == INVALID_FONT)
        return;

    const int length = wcslen(text);

    surface()->DrawSetTextFont(font);

    // Black shadow.

    surface()->DrawSetTextColor(
        0, 0, 0, color.a());

    surface()->DrawSetTextPos(
        x + 1, y + 1);

    surface()->DrawPrintText(
        text, length);

    // Foreground text.

    surface()->DrawSetTextColor(
        color.r(),
        color.g(),
        color.b(),
        color.a());

    surface()->DrawSetTextPos(x, y);

    surface()->DrawPrintText(
        text, length);
}

//=========================================================
// Draw undo arrow
// No external texture required.
//=========================================================

void CHudGabeNotifications::DrawUndoIcon(
    int x,
    int y,
    int size,
    int alpha)
{
    const int thickness = MAX(2, size / 8);

    const int left = x + size / 5;
    const int right = x + size * 4 / 5;

    const int top = y + size / 4;
    const int bottom = y + size * 3 / 4;

    const int middle = (top + bottom) / 2;

    surface()->DrawSetColor(
        255, 215, 75, alpha);

    // Horizontal section.

    surface()->DrawFilledRect(
        left,
        top,
        right,
        top + thickness);

    // Right side of the returning arrow.

    surface()->DrawFilledRect(
        right - thickness,
        top,
        right,
        bottom);

    surface()->DrawFilledRect(
        left + size / 4,
        bottom - thickness,
        right,
        bottom);

    // Arrowhead.

    for (int i = 0; i < thickness; ++i)
    {
        surface()->DrawLine(
            left,
            top + i,
            left + size / 4,
            middle + i);

        surface()->DrawLine(
            left,
            top + i,
            left + size / 4,
            y + i);
    }
}

//=========================================================
// Draw notifications
//=========================================================

void CHudGabeNotifications::Paint()
{
    if (m_hTextFont == INVALID_FONT)
        return;

    if (m_Notifications.Count() == 0)
        return;

    int sw, sh;

    GetSize(sw, sh);

    const float now = gpGlobals->realtime;

    const float scale = clamp((float)sh / 1080.0f, 0.65f, 3.0f)
        * clamp(gabe_notification_scale.GetFloat(), 0.5f, 3.0f);

    const int textTall = surface()->GetFontTall(m_hTextFont);
    const int iconTall = (m_hIconFont != INVALID_FONT)
        ? surface()->GetFontTall(m_hIconFont) : textTall;

    const int rowH = MAX((int)(36.0f * scale),
        MAX(textTall + (int)(12.0f * scale),
            iconTall + (int)(8.0f * scale)));
    const int spacing = MAX(2, (int)(5.0f * scale));
    const int rightMargin = (int)(24.0f * scale);
    const int iconW = MAX(iconTall + (int)(10.0f * scale),
        (int)(36.0f * scale));

    const int visible = MIN(m_Notifications.Count(), MAX(1, (sh - 16) / (rowH + spacing)));
    const int firstVisible = m_Notifications.Count() - visible;
    const int totalHeight = visible * (rowH + spacing);

    int targetY = (int)(
        sh * clamp(
            gabe_notification_y.GetFloat(),
            0.0f, 0.95f));

    // Prevent the notification stack from extending
    // below the bottom of the screen.

    targetY = MAX(
        0,
        MIN(targetY,
            sh - totalHeight - 8));

    for (int i = firstVisible;
        i < m_Notifications.Count();
        ++i)
    {
        GabeNotification_t& n =
            m_Notifications[i];

        const float age =
            now - n.startTime;

        const float remaining =
            n.duration - age;

        if (remaining <= 0.0f)
            continue;

        // Fade-in and fade-out.

        const float fadeIn =
            clamp(age / 0.25f,
                0.0f, 1.0f);

        const float fadeOut =
            clamp(remaining / 0.65f,
                0.0f, 1.0f);

        const float opacity =
            fadeIn * fadeOut;

        const int alpha =
            (int)(opacity * 255.0f);

        wchar_t displayText[256];
        memcpy(displayText, n.text, sizeof(displayText));
        displayText[255] = 0;
        int textW, textH;
        surface()->GetTextSize(m_hTextFont, displayText, textW, textH);
        const int maxTextW = MAX(0, sw - rightMargin - iconW - (int)(16 * scale) - 4);
        if (textW > maxTextW)
        {
            int len = (int)wcslen(displayText);
            while (len > 0 && textW > maxTextW)
            {
                --len;
                displayText[len] = 0;
                surface()->GetTextSize(m_hTextFont, displayText, textW, textH);
            }
        }

        const int boxW =
            textW + iconW +
            (int)(16 * scale);

        // Slide in from the right.

        float slide = 1.0f - fadeIn;

        slide *= slide;

        int x =
            sw - boxW - rightMargin +
            (int)(slide * (boxW + 20));

        // Slide out when expiring.

        if (remaining < 0.65f)
        {
            float exitSlide =
                1.0f - fadeOut;

            x += (int)(
                exitSlide * exitSlide *
                (boxW + rightMargin));
        }

        // Smooth vertical stacking.

        if (!n.initialized)
        {
            n.currentY = (float)targetY;
            n.initialized = true;
        }

        n.currentY = Approach(
            (float)targetY,
            n.currentY,
            MAX(0.0f, gpGlobals->frametime) *
            450.0f);

        const int y =
            (int)n.currentY;

        // Drop shadow.

        surface()->DrawSetColor(
            0, 0, 0,
            (int)(opacity * 75));

        surface()->DrawFilledRect(
            x + 2,
            y + 2,
            x + boxW + 2,
            y + rowH + 2);

        // Main translucent background.

        surface()->DrawSetColor(
            20, 20, 20,
            (int)(opacity * clamp(
                gabe_notification_alpha.GetInt(),
                0, 255)));

        surface()->DrawFilledRect(
            x,
            y,
            x + boxW,
            y + rowH);

        // Slight top highlight.

        surface()->DrawSetColor(
            255, 255, 255,
            (int)(opacity * 25));

        surface()->DrawFilledRect(
            x,
            y,
            x + boxW,
            y + 1);

        // Notification icon.

        const GabeNotificationStyle_t& style = g_NotificationStyles[
            clamp(n.type, 0, (int)GABE_NOTIFY_COUNT - 1)];
        const wchar_t* icon = style.icon;
        Color iconColor(style.r, style.g, style.b, alpha);

        // Undo notifications have a custom arrow.

        if (n.type == GABE_NOTIFY_UNDO)
        {
            const int arrowSize =
                MIN(rowH - 6, iconW - 6);

            DrawUndoIcon(
                x + (iconW - arrowSize) / 2,
                y + (rowH - arrowSize) / 2,
                arrowSize,
                alpha);
        }
        else if (m_hIconFont != INVALID_FONT)
        {
            int iconTextW, iconTextH;

            surface()->GetTextSize(
                m_hIconFont,
                icon,
                iconTextW,
                iconTextH);

            DrawShadowedText(
                m_hIconFont,
                icon,
                x + (iconW - iconTextW) / 2,
                y + (rowH - iconTall) / 2,
                iconColor);
        }

        // Notification message.

        DrawShadowedText(
            m_hTextFont,
            displayText,
            x + iconW,
            y + (rowH - textTall) / 2,
            Color(255, 255, 255, alpha));

        targetY += rowH + spacing;
    }
}

//=========================================================
// Public helper functions
//=========================================================

void GabeNotification(
    const char* text,
    int type,
    float duration)
{
    CHudGabeNotifications* pHUD =
        GET_HUDELEMENT(CHudGabeNotifications);

    if (pHUD)
    {
        pHUD->AddNotification(
            text,
            type,
            duration);
    }
}

// Use the existing gold achievement notification style and its sound settings.
void GabeAchievementNotify(const char *title)
{
    char text[160];
    Q_snprintf(text, sizeof(text), "Achievement unlocked: %s", title);
    GabeNotification(text, GABE_NOTIFY_ACHIEVEMENT, 7.0f);
    Msg("%s\n", text);
}

void GabeUndoNotification(const char* name)
{
    CHudGabeNotifications* pHUD =
        GET_HUDELEMENT(CHudGabeNotifications);

    if (pHUD)
    {
        pHUD->AddUndoNotification(name);
    }
}

//=========================================================
// General notification command
//=========================================================

CON_COMMAND_F(
    gabe_notify,
    "gabe_notify <message> [type ID or name] [duration]",
    FCVAR_CLIENTDLL | FCVAR_SERVER_CAN_EXECUTE)
{
    if (args.ArgC() < 2)
    {
        Msg(
            "Usage: gabe_notify "
            "<message> [type ID or name] [duration]\n");

        return;
    }

    const int type =
        args.ArgC() >= 3
        ? GabeParseNotificationType(args[2])
        : GABE_NOTIFY_GENERIC;

    const float duration =
        args.ArgC() >= 4
        ? atof(args[3])
        : 5.0f;

    GabeNotification(
        args[1],
        type,
        duration);
}

//=========================================================
// Undo notification command
//=========================================================

CON_COMMAND_F(
    gabe_notify_undo,
    "Display an undo notification.",
    FCVAR_CLIENTDLL)
{
    if (args.ArgC() < 2)
    {
        GabeUndoNotification("Entity");
        return;
    }

    GabeUndoNotification(args[1]);
}

//=========================================================
// Clear all notifications
//=========================================================

CON_COMMAND_F(
    gabe_notify_clear,
    "Clear all notifications.",
    FCVAR_CLIENTDLL)
{
    CHudGabeNotifications* pHUD =
        GET_HUDELEMENT(CHudGabeNotifications);

    if (pHUD)
    {
        pHUD->ClearNotifications();
    }
}

CON_COMMAND_F(gabe_notify_types, "List notification types.", FCVAR_CLIENTDLL)
{
    for (int i = 0; i < GABE_NOTIFY_COUNT; ++i)
        Msg("%d = %s (%s)\n", i, g_NotificationStyles[i].name, g_NotificationStyles[i].sound);
}
