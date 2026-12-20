// GabeMod spawn menu: Source SDK Base 2013 (client DLL)
// Place in game/client/hl2mp/ or another compiled client folder.
#include "cbase.h"
#include "c_baseanimating.h"
#include "c_baseplayer.h"
#include "studio.h"
#include "gabe_permissions.h"
#include "gabe_multitool_registry.h"
#include "gabe_nextbot_def.h"
#include "igamesystem.h"
#include <math.h>
#include "tier0/platform.h"
#include <vgui/IVGui.h>
#include <vgui/ISurface.h>
#include <vgui/IInput.h>
#include <vgui/KeyCode.h>
#include <vgui_controls/Frame.h>
#include <vgui_controls/ScrollBar.h>
#include <vgui_controls/Slider.h>
#include <vgui_controls/Panel.h>
#include <vgui_controls/Button.h>
#include <vgui_controls/Label.h>
#include <vgui_controls/TextEntry.h>
#include <vgui_controls/ComboBox.h>
#include <vgui_controls/ImagePanel.h>
#include <vgui/IScheme.h>
#include <vgui/IPanel.h>
#include "matsys_controls/mdlpanel.h"
#include "matsys_controls/matsyscontrols.h"
#include "filesystem.h"
#include "ienginevgui.h"
#include "tier1/KeyValues.h"
#include "tier1/strtools.h"
#include "tier1/utlvector.h"
#include "vscript_shared.h"
#include "gabe_spawnmenu.h"
#include "vgui_all.h"
#include <stdlib.h>
#include <string.h>

#ifdef CLIENT_DLL
#include "cdll_client_int.h"
extern IVEngineClient* engine;
#endif

// memdbgon must be the last include!
#include "tier0/memdbgon.h"

using namespace vgui;
class CGabeNextBotClientAssets : public CAutoGameSystem
{
public:
    CGabeNextBotClientAssets() : CAutoGameSystem("GabeNextBotClientAssets") {}
    virtual void LevelInitPreEntity()
    {
        FileFindHandle_t h;
        const char *file=filesystem->FindFirstEx("settings/nextbots/*.txt","MOD",&h);
        if (!file) return;
        int count=0;
        while (file && count<128)
        {
            GabeNextBotDef d;
            if (!filesystem->FindIsDirectory(h) && GabeNextBotLoad(file,d,true)) ++count;
            file=filesystem->FindNext(h);
        }
        filesystem->FindClose(h);
    }
};
static CGabeNextBotClientAssets g_GabeNextBotClientAssets;
// Key bindings execute a client command, which explicitly forwards to the server.
// Avoid relying on the engine's implicit forwarding of a server-only command.
static const char* const g_GabeDeviceKeyNames[] = {
    "", "KP_END", "KP_DOWNARROW", "KP_PGDN", "KP_LEFTARROW", "KP_5",
    "KP_RIGHTARROW", "KP_HOME", "KP_UPARROW", "KP_PGUP", "KP_INS"
};
static void GabeBindDeviceKey(int key)
{
    if (key < 1 || key>10) return;
    char cmd[128]; Q_snprintf(cmd, sizeof(cmd), "bind \"%s\" \"gabe_device_key %d\"\n", g_GabeDeviceKeyNames[key], key);
    engine->ClientCmd_Unrestricted(cmd);
}

// Independent popup: no keyboard focus is given to the entry until Q is released.
static char g_szPointMessageText[256] = "Customize Me!";
static bool g_bPointMessagePopupOpen = false;

class CGabePointMessageDialog : public vgui::Frame
{
    DECLARE_CLASS_SIMPLE(CGabePointMessageDialog, vgui::Frame);
    class CEntry : public vgui::TextEntry
    {
        DECLARE_CLASS_SIMPLE(CEntry, vgui::TextEntry);
    public:
        CEntry(Panel* parent) : BaseClass(parent, "MessageText") {}
        virtual void OnKeyCodeTyped(KeyCode code)
        {
            if (code == KEY_ENTER || code == KEY_PAD_ENTER || code == KEY_ESCAPE)
            {
                GetParent()->OnCommand(code == KEY_ESCAPE ? "cancel" : "apply");
                return;
            }
            BaseClass::OnKeyCodeTyped(code);
        }
    };
    CEntry* m_pEntry;
    bool m_bWaitingForRelease;
public:
    CGabePointMessageDialog(VPANEL parent) : BaseClass(NULL, "PointMessageDialog")
    {
        SetParent(parent);
        SetTitle("Edit Point Message", true);
        SetSize(400, 140);
        SetSizeable(false);
        SetDeleteSelfOnClose(true);
        Label* label = new Label(this, "Prompt", "Enter the message to place in the world:");
        label->SetBounds(12, 32, 376, 20);
        m_pEntry = new CEntry(this);
        m_pEntry->SetBounds(12, 55, 376, 24);
        m_pEntry->SetMaximumCharCount(255);
        m_pEntry->SetText(g_szPointMessageText);
        Button* apply = new Button(this, "Apply", "Apply", this, "apply");
        apply->SetBounds(218, 96, 80, 26);
        Button* cancel = new Button(this, "Cancel", "Cancel", this, "cancel");
        cancel->SetBounds(308, 96, 80, 26);
        m_bWaitingForRelease = input()->IsKeyDown(KEY_Q);
        m_pEntry->SetEnabled(!m_bWaitingForRelease);
        g_bPointMessagePopupOpen = true;
        MoveToCenterOfScreen();
        Activate();
        if (!m_bWaitingForRelease) m_pEntry->RequestFocus();
    }
    virtual ~CGabePointMessageDialog() { g_bPointMessagePopupOpen = false; }
    virtual void OnThink()
    {
        BaseClass::OnThink();
        if (!engine->IsInGame()) { Close(); return; }
        if (m_bWaitingForRelease && !input()->IsKeyDown(KEY_Q))
        {
            m_bWaitingForRelease = false;
            m_pEntry->SetEnabled(true);
            m_pEntry->RequestFocus();
        }
    }
    virtual void OnCommand(const char* command)
    {
        if (!Q_stricmp(command, "cancel")) { Close(); return; }
        if (!Q_stricmp(command, "apply"))
        {
            if (m_bWaitingForRelease) return;
            char value[256]; m_pEntry->GetText(value, sizeof(value));
            for (char* p = value; *p; ++p)
            {
                if (*p == '"') *p = '\'';
                else if (*p == ';' || *p == '\r' || *p == '\n' || *p == '\\') *p = ' ';
            }
            if (!value[0] || !engine->IsInGame()) return;
            char cmd[320];
            Q_snprintf(cmd, sizeof(cmd), "gabe_mtool_setting pointmessage_text \"%s\"", value);
            engine->ServerCmd(cmd, true);
            Q_strncpy(g_szPointMessageText, value, sizeof(g_szPointMessageText));
            Close(); return;
        }
        BaseClass::OnCommand(command);
    }
};

CON_COMMAND(gabe_device_key, "Forward a keypad device toggle to the game server")
{
    if (args.ArgC() != 2 || !engine->IsInGame()) return;
    char* end = NULL; long key = strtol(args[1], &end, 10);
    if (end == args[1] || *end || key < 1 || key>10) return;
    char cmd[64]; Q_snprintf(cmd, sizeof(cmd), "gabe_device_toggle %d", (int)key);
    engine->ServerCmd(cmd, true);
}
CON_COMMAND(gabe_camera_exit, "Return to your normal player view")
{
    if (engine->IsInGame()) engine->ServerCmd("gabe_camera_leave", true);
}
CON_COMMAND(gabe_bind_device_keys, "Bind keypad 0-9 to GabeMod device groups (replaces existing keypad binds)")
{
    for (int key = 1; key <= 10; ++key) GabeBindDeviceKey(key);
}
static bool g_bSpawnMenuOpen = false;
static ConVar gabe_spawnicon_tooltips("gabe_spawnicon_tooltips", "1", FCVAR_ARCHIVE, "Show model paths and entity information when hovering over spawn entries.");
static ConVar gabe_spawnicon_zoom("gabe_spawnicon_zoom", "1.35", FCVAR_ARCHIVE, "Model icon magnification.", true, 0.5f, true, 2.5f);
static ConVar gabe_tool_dragselect("gabe_tool_dragselect", "1", FCVAR_ARCHIVE, "Hold left mouse and drag across tool rows to select them.");
static ConVar gabe_spawnmenu_debug("gabe_spawnmenu_debug", "0", FCVAR_NONE, "Print spawn menu button and tab events.");

// Client-side spawnicon animation controls.
static ConVar gabe_spawnicon_spin("gabe_spawnicon_spin", "1", FCVAR_ARCHIVE, "Enable spawnicon hover rotation.");
static ConVar gabe_spawnicon_spin_speed("gabe_spawnicon_spin_speed", "90", FCVAR_ARCHIVE, "Rotation speed in degrees per second.", true, 0.0f, true, 720.0f);
static ConVar gabe_spawnicon_animation("gabe_spawnicon_animation", "1", FCVAR_ARCHIVE, "Enable button click animations.");
static ConVar gabe_spawnicon_animation_time("gabe_spawnicon_animation_time", "0.22", FCVAR_ARCHIVE, "Click animation duration in seconds.", true, 0.05f, true, 1.0f);

#define SPAWNMENU_W 1024
#define SPAWNMENU_H 768
#define SPAWNMENU_MAX_TABS 32

// Client-owned effects, consumed by the small renderer hooks in the README.
ConVar gabe_pp_bloom("gabe_pp_bloom", "0", FCVAR_ARCHIVE, "Override map bloom locally.", true, 0, true, 1);
ConVar gabe_pp_bloom_amount("gabe_pp_bloom_amount", "1", FCVAR_ARCHIVE, "Local bloom amount.", true, 0, true, 4);
ConVar gabe_pp_grayscale("gabe_pp_grayscale", "0", FCVAR_ARCHIVE, "Grayscale LUT weight.", true, 0, true, 1);
ConVar gabe_pp_stereo("gabe_pp_stereo", "0", FCVAR_ARCHIVE, "Stereoscopy strength (0 = off).", true, 0, true, 1);
ConVar gabe_pp_superdof("gabe_pp_superdof", "0", FCVAR_ARCHIVE, "Super DoF strength (0 = off).", true, 0, true, 1);
ConVar gabe_pp_accumulation("gabe_pp_accumulation", "0", FCVAR_ARCHIVE, "Accumulation Motion Blur strength (0 = off).", true, 0, true, 1);
ConVar gabe_pp_dof("gabe_pp_dof", "0", FCVAR_ARCHIVE, "Depth of Field strength (0 = off).", true, 0, true, 1);
ConVar gabe_pp_frameblend("gabe_pp_frameblend", "0", FCVAR_ARCHIVE, "Frame Blend strength (0 = off).", true, 0, true, 1);
static ConVar* const g_GabeExtraEffects[] = { &gabe_pp_stereo, &gabe_pp_superdof, &gabe_pp_accumulation, &gabe_pp_dof, &gabe_pp_frameblend };
static void ApplyExtraPP(int index, float value)
{
    if (index < 0 || index >= ARRAYSIZE(g_GabeExtraEffects)) return;
    g_GabeExtraEffects[index]->SetValue(clamp(value, 0.0f, 1.0f));
    Msg("[Post Processing] %s = %.2f\n", g_GabeExtraEffects[index]->GetName(), g_GabeExtraEffects[index]->GetFloat());
}
static const char* const g_PostProcessVars[] = {
    "mat_postprocess_enable", "mat_disable_bloom", "mat_bloomscale",
    "mat_motion_blur_enabled", "mat_motion_blur_strength", "mat_colorcorrection",
    "mat_motion_blur_forward_enabled"
};
static bool SetNativePP(int index, float value, bool reset = false)
{
    ConVar* setting = cvar->FindVar(g_PostProcessVars[index]);
    if (!setting) { Warning("[Post Processing] Missing: %s\n", g_PostProcessVars[index]); return false; }
    ConVarRef cheats("sv_cheats", true);
    if (setting->IsFlagSet(FCVAR_REPLICATED) ||
        (setting->IsFlagSet(FCVAR_CHEAT) && (!cheats.IsValid() || !cheats.GetBool())))
    {
        Warning("[Post Processing] Restricted: %s\n", setting->GetName()); return false;
    }
    if (reset) setting->Revert(); else setting->SetValue(value);
    Msg("[Post Processing] %s requested %.2f; current %s\n", setting->GetName(), reset ? (float)atof(setting->GetDefault()) : value, setting->GetString());
    return true;
}
static void ApplySpawnMenuPP(int index, float value)
{
    if (index < 0 || index >= ARRAYSIZE(g_PostProcessVars)) return;
    value = clamp(value, 0.0f, 4.0f);
    SetNativePP(index, value);
    switch (index)
    {
    case 0:
        if (value == 0) { for (int i = 0; i < ARRAYSIZE(g_GabeExtraEffects); ++i) g_GabeExtraEffects[i]->SetValue(0); gabe_pp_bloom.SetValue(0); gabe_pp_grayscale.SetValue(0); SetNativePP(3, 0); SetNativePP(1, 1); }
        else { SetNativePP(1, 0); }
        break;
    case 1:
        gabe_pp_bloom.SetValue(value == 0 ? 1 : 0);
        if (value == 0) SetNativePP(0, 1);
        break;
    case 2:
        gabe_pp_bloom_amount.SetValue(value);
        gabe_pp_bloom.SetValue(1); SetNativePP(1, 0); SetNativePP(0, 1);
        break;
    case 3:
        if (value > 0) { SetNativePP(0, 1); SetNativePP(6, 1); }
        break;
    case 4:
        SetNativePP(3, 1); SetNativePP(6, 1); SetNativePP(0, 1);
        break;
    case 5:
        gabe_pp_grayscale.SetValue(value > 0 ? 1 : 0);
        if (value > 0) SetNativePP(0, 1);
        break;
    }
    Msg("[Post Processing] Menu effect %d = %.2f\n", index, value);
}
static void SpawnMenuPostProcess(const CCommand& args)
{
    if (args.ArgC() == 3) ApplySpawnMenuPP(atoi(args[1]), (float)atof(args[2]));
}
static ConCommand gabe_spawnmenu_pp("gabe_spawnmenu_pp", SpawnMenuPostProcess, "Change a local post-processing setting.", FCVAR_CLIENTDLL);
static void SpawnMenuResetPostProcess()
{
    gabe_pp_bloom.Revert(); gabe_pp_bloom_amount.Revert(); gabe_pp_grayscale.Revert();
    for (int i = 0; i < ARRAYSIZE(g_GabeExtraEffects); ++i) g_GabeExtraEffects[i]->Revert();
    for (int i = 0; i < ARRAYSIZE(g_PostProcessVars); ++i) SetNativePP(i, 0, true);
}
static ConCommand gabe_spawnmenu_pp_reset("gabe_spawnmenu_pp_reset", SpawnMenuResetPostProcess, "Reset local post-processing settings.", FCVAR_CLIENTDLL);

// Utilities: fixed local actions; server actions still use server permissions.
static bool RunSpawnMenuUtility(const char* value)
{
    if (Q_strnicmp(value, "gabe_util ", 10)) return false;
    const char* action = value + 10;
    static const struct { const char* name; const char* var; float value; } settings[] =
    {
        {"hud_on", "cl_drawhud", 1}, {"hud_off", "cl_drawhud", 0},
        {"viewmodel_on", "r_drawviewmodel", 1}, {"viewmodel_off", "r_drawviewmodel", 0},
        {"fps_on", "cl_showfps", 1}, {"fps_off", "cl_showfps", 0},
        {"net_on", "net_graph", 1}, {"net_off", "net_graph", 0},
        {"spin_on", "gabe_spawnicon_spin", 1}, {"spin_off", "gabe_spawnicon_spin", 0},
        {"animation_on", "gabe_spawnicon_animation", 1}, {"animation_off", "gabe_spawnicon_animation", 0},
        {"tooltips_on", "gabe_spawnicon_tooltips", 1}, {"tooltips_off", "gabe_spawnicon_tooltips", 0},
        {"dragselect_on", "gabe_tool_dragselect", 1}, {"dragselect_off", "gabe_tool_dragselect", 0},
        {"position_on", "cl_showpos", 1}, {"position_off", "cl_showpos", 0},
        {"zoom_small", "gabe_spawnicon_zoom", 1.0f},
        {"zoom_normal", "gabe_spawnicon_zoom", 1.35f},
        {"zoom_large", "gabe_spawnicon_zoom", 2.0f}
    };
    for (int i = 0; i < ARRAYSIZE(settings); ++i)
    {
        if (Q_stricmp(action, settings[i].name)) continue;
        ConVar* var = cvar->FindVar(settings[i].var);
        ConVarRef cheats("sv_cheats", true);
        if (!var || var->IsFlagSet(FCVAR_REPLICATED) ||
            (var->IsFlagSet(FCVAR_CHEAT) && (!cheats.IsValid() || !cheats.GetBool())))
        {
            Warning("[Utilities] Unavailable or restricted: %s\n", settings[i].var); return true;
        }
        var->SetValue(settings[i].value);
        Msg("[Utilities] %s = %s\n", var->GetName(), var->GetString());
        return true;
    }
    if (!Q_stricmp(action, "undo"))
    {
        if (engine->IsInGame()) engine->ServerCmd("gabe_undo", true);
        else Warning("[Utilities] Join a game first.\n");
        return true;
    }
    static const struct { const char* name; const char* command; bool closeMenu; } commands[] =
    {
        {"browser", "gabe_showbrowser", true}, {"friends", "gabe_friends", true},
        {"mount", "gabe_mountgames", true}, {"reload", "gabe_reloadspawnmenu", false},
        {"console", "toggleconsole", true}
    };
    for (int i = 0; i < ARRAYSIZE(commands); ++i)
    {
        if (Q_stricmp(action, commands[i].name)) continue;
        if (commands[i].closeMenu) engine->ClientCmd_Unrestricted("gabe_forceclosespmenu\n");
        char cmd[128]; Q_snprintf(cmd, sizeof(cmd), "%s\n", commands[i].command);
        engine->ClientCmd_Unrestricted(cmd);
        return true;
    }
    Warning("[Utilities] Unknown action: %s\n", action);
    return true;
}

// Use scheme-owned fonts rather than process-lifetime, manually allocated
// HFonts. VGUI can reload these when the video mode or scheme changes.
static HFont SpawnMenuFont(IScheme* scheme, const char* name, const char* fallback)
{
    HFont font = scheme->GetFont(name, false);
    if (font == INVALID_FONT) font = scheme->GetFont(fallback, false);
    if (font == INVALID_FONT) font = scheme->GetFont("Default", false);
    return font;
}

// Refresh the existing UI tree, not the spawnlist data. Skip the 3D viewer
// itself: reapplying its scheme could change the preview camera settings.
static void RefreshSpawnMenuScheme(Panel* panel)
{
    if (!panel || !Q_stricmp(panel->GetName(), "ModelIcon")) return;
    panel->InvalidateLayout(false, true);
    for (int i = 0; i < panel->GetChildCount(); ++i)
        RefreshSpawnMenuScheme(panel->GetChild(i));
    panel->Repaint();
}

// Live 3D icon. Suppress model animation ticks while its tab is hidden.
class CSpawnModelIcon : public CMDLPanel
{
public:
    CSpawnModelIcon(Panel* parent, const char* name) : CMDLPanel(parent, name) {}
    virtual void OnTick()
    {
        if (ipanel()->IsFullyVisible(GetVPanel())) CMDLPanel::OnTick();
    }
};

// Flat dark-tab / translucent button style from the reference image.
enum SpawnTabIcon_t
{
    TABICON_NONE = 0,
    TABICON_PROPS,
    TABICON_NPCS,
    TABICON_WEAPONS,
    TABICON_VEHICLES,
    TABICON_ENTITIES,
    TABICON_TOOLS,
    TABICON_POSTPROCESS,
    TABICON_UTILITIES
};

// NPC thumbnails use the same live MDL viewer as props.
static const char* const g_GabeNPCModels[][2] = {
    { "npc_antlion", "models/antlion.mdl" },
    { "npc_antlionguard", "models/antlion_guard.mdl" },
    { "npc_antlion_grub", "models/antlion_grub.mdl" },
    { "npc_combine_s", "models/combine_soldier.mdl" },
    { "npc_metropolice", "models/police.mdl" },
    { "npc_cscanner", "models/combine_scanner.mdl" },
    { "npc_clawscanner", "models/shield_scanner.mdl" },
    { "npc_manhack", "models/manhack.mdl" },
    { "npc_rollermine", "models/roller.mdl" },
    { "npc_turret_floor", "models/combine_turrets/floor_turret.mdl" },
    { "npc_turret_ceiling", "models/combine_turrets/ceiling_turret.mdl" },
    { "npc_turret_ground", "models/combine_turrets/ground_turret.mdl" },
    { "npc_strider", "models/combine_strider.mdl" },
    { "npc_hunter", "models/hunter.mdl" },
    { "npc_combinegunship", "models/gunship.mdl" },
    { "npc_combinedropship", "models/combine_dropship.mdl" },
    { "npc_helicopter", "models/combine_helicopter.mdl" },
    { "npc_stalker", "models/stalker.mdl" },
    { "npc_advisor", "models/advisor.mdl" },
    { "npc_zombie", "models/zombie/classic.mdl" },
    { "npc_zombie_torso", "models/zombie/classic_torso.mdl" },
    { "npc_fastzombie", "models/zombie/fast.mdl" },
    { "npc_fastzombie_torso", "models/gibs/fast_zombie_torso.mdl" },
    { "npc_poisonzombie", "models/zombie/poison.mdl" },
    { "npc_zombine", "models/zombie/zombie_soldier.mdl" },
    { "npc_headcrab", "models/headcrabclassic.mdl" },
    { "npc_headcrab_fast", "models/headcrab.mdl" },
    { "npc_headcrab_black", "models/headcrabblack.mdl" },
    { "npc_headcrab_poison", "models/headcrabblack.mdl" },
    { "npc_citizen", "models/humans/group03/male_07.mdl" },
    { "npc_alyx", "models/alyx.mdl" },
    { "npc_barney", "models/barney.mdl" },
    { "npc_eli", "models/eli.mdl" },
    { "npc_kleiner", "models/kleiner.mdl" },
    { "npc_mossman", "models/mossman.mdl" },
    { "npc_monk", "models/monk.mdl" },
    { "npc_magnusson", "models/magnusson.mdl" },
    { "npc_vortigaunt", "models/vortigaunt.mdl" },
    { "npc_dog", "models/dog.mdl" },
    { "npc_gman", "models/gman.mdl" },
    { "npc_breen", "models/breen.mdl" },
    { "npc_crow", "models/crow.mdl" },
    { "npc_pigeon", "models/pigeon.mdl" },
    { "npc_seagull", "models/seagull.mdl" },
    { "npc_barnacle", "models/barnacle.mdl" },
    { "npc_bullseye", "models/editor/axis_helper.mdl" },
    { "npc_fisherman", "models/fisherman.mdl" },
    { "npc_sniper", "models/combine_soldier.mdl" },
    { "npc_hopper", "models/props_combine/combine_mine01.mdl" },
    { "combine_mine", "models/props_combine/combine_mine01.mdl" },
    { "npc_combine_camera", "models/props_combine/combinecamera001.mdl" },
    { "npc_ichthyosaur", "models/ichthyosaur.mdl" },
};
static const char* GabeNPCModel(const char* name, const char* value)
{
    const char* cls = value;
    if (!Q_strnicmp(cls, "npc_create ", 11) || !Q_strnicmp(cls, "ent_create ", 11)) cls += 11;
    else if (!Q_strnicmp(cls, "give ", 5)) cls += 5;
    char token[128]; int n = 0;
    while (cls[n] && cls[n] != ' ' && cls[n] != '\t' && n < 127) { token[n] = cls[n]; ++n; }
    token[n] = 0;
    if (!Q_stricmp(token, "npc_combine_s")) {
        if (Q_stristr(name, "elite")) return "models/combine_super_soldier.mdl";
        if (Q_stristr(name, "prison")) return "models/combine_soldier_prisonguard.mdl";
    }
    if (!Q_stricmp(token, "npc_citizen")) {
        if (Q_stristr(name, "medic")) return "models/humans/group03m/male_07.mdl";
        if (Q_stristr(name, "refugee")) return "models/humans/group02/male_07.mdl";
        if (Q_stristr(name, "citizen") && !Q_stristr(name, "rebel")) return "models/humans/group01/male_07.mdl";
    }
    for (int i = 0; i < ARRAYSIZE(g_GabeNPCModels); ++i)
        if (!Q_stricmp(token, g_GabeNPCModels[i][0])) return g_GabeNPCModels[i][1];
    return NULL;
}
// Read the existing spawnlist syntax (including legacy aliases).
static const char* GabeNPCWeaponArgument(const char* value)
{
    if (!value) return NULL;
    static const char* const prefixes[] = {
        "npc_create_equipment ", "npc_weapon ", "gabe_npc_weapon "
    };
    for (int i = 0; i < ARRAYSIZE(prefixes); ++i)
    {
        int len = Q_strlen(prefixes[i]);
        if (!Q_strnicmp(value, prefixes[i], len)) return value + len;
    }
    return NULL;
}

static bool GabeNPCWeaponEntry(const char* value)
{
    return GabeNPCWeaponArgument(value) != NULL;
}

static bool GabeParseNPCWeapon(const char* command, char* weapon, int size)
{
    weapon[0] = 0;
    const char* arg = GabeNPCWeaponArgument(command);
    if (!arg) return false;
    while (*arg == ' ' || *arg == '\t') ++arg;
    int len = Q_strlen(arg);
    while (len > 0 && (arg[len - 1] == ' ' || arg[len - 1] == '\t')) --len;
    if (len <= 0 || len >= size) return false;
    Q_strncpy(weapon, arg, len + 1);
    if (!Q_stricmp(weapon, "none") || !Q_stricmp(weapon, "weapon_none") ||
        !Q_stricmp(weapon, "0"))
    {
        Q_strncpy(weapon, "0", size);
        return true;
    }
    if (Q_strnicmp(weapon, "weapon_", 7) || !weapon[7]) return false;
    for (const char* p = weapon; *p; ++p)
        if (!((*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z') ||
              (*p >= '0' && *p <= '9') || *p == '_')) return false;
    return true;
}

static bool GabeNPCWeaponCompatible(const char* classname)
{
    // These NPCs accept additional equipment in their Source spawn keyvalues.
    // Leave creatures, vehicles, story-specific NPCs and built-in weapons alone.
    static const char* const classes[] = {
        "npc_citizen", "npc_combine_s", "npc_metropolice",
        "npc_barney", "npc_monk"
    };
    for (int i = 0; i < ARRAYSIZE(classes); ++i)
        if (!Q_stricmp(classname, classes[i])) return true;
    return false;
}

// Existing GabeMod spawnlists already use ent_create with additionalequipment
// for rebels, medics and Combine variants. Apply the override in that same
// request, retaining every other key/value. Do not mutate global server state.
static bool GabeBuildNPCSpawnCommand(const char* value, const char* weapon,
    char* out, int outSize)
{
    if (!value || !weapon || !weapon[0] || !out || outSize <= 0) return false;
    if (strpbrk(value, "\";\r\n\\") || Q_strlen(value) >= 256) return false;

    char input[256];
    Q_strncpy(input, value, sizeof(input));
    char* tokens[64];
    int count = 0;
    char* p = input;
    while (*p)
    {
        while (*p == ' ' || *p == '\t') ++p;
        if (!*p) break;
        if (count >= ARRAYSIZE(tokens)) return false;
        tokens[count++] = p;
        while (*p && *p != ' ' && *p != '\t') ++p;
        if (*p) *p++ = 0;
    }
    if (!count) return false;

    int cls = 0;
    if (!Q_stricmp(tokens[0], "npc_create") || !Q_stricmp(tokens[0], "ent_create"))
        cls = 1;
    else if (count != 1)
        return false; // Do not rewrite give/other unrelated command syntax.
    if (count <= cls || !GabeNPCWeaponCompatible(tokens[cls])) return false;
    if ((count - cls - 1) % 2) return false;

    // Also validate the selected equipment token at the point of use.
    char check[128], safeWeapon[64];
    if (Q_strlen(weapon) >= sizeof(safeWeapon)) return false;
    Q_snprintf(check, sizeof(check), "npc_create_equipment %s", weapon);
    if (!GabeParseNPCWeapon(check, safeWeapon, sizeof(safeWeapon))) return false;

    char result[384];
    Q_snprintf(result, sizeof(result), "ent_create %s", tokens[cls]);
    for (int i = cls + 1; i + 1 < count; i += 2)
    {
        if (!Q_stricmp(tokens[i], "additionalequipment")) continue;
        if (Q_strlen(result) + Q_strlen(tokens[i]) + Q_strlen(tokens[i + 1]) + 2 >= sizeof(result))
            return false;
        Q_strncat(result, " ", sizeof(result));
        Q_strncat(result, tokens[i], sizeof(result));
        Q_strncat(result, " ", sizeof(result));
        Q_strncat(result, tokens[i + 1], sizeof(result));
    }
    if (Q_strlen(result) + Q_strlen(" additionalequipment ") + Q_strlen(safeWeapon) >= sizeof(result))
        return false;
    Q_strncat(result, " additionalequipment ", sizeof(result));
    Q_strncat(result, safeWeapon, sizeof(result));
    if (Q_strlen(result) >= outSize) return false;
    Q_strncpy(out, result, outSize);
    return true;
}


class CSpawnFlatButton : public Button
{
    DECLARE_CLASS_SIMPLE(CSpawnFlatButton, Button);
public:
    CSpawnFlatButton(Panel* parent, const char* name,
        const char* text, Panel* target, const char* command,
        bool tab = false)
        : BaseClass(parent, name, text), m_bTab(tab), m_bSelected(false), m_pTarget(target), m_bTile(false), m_pModel(NULL), m_bModelTried(false), m_pAuthor(NULL), m_bCategoryRow(false), m_bListRow(false), m_iStripe(0)
    {
        m_szModel[0] = 0;
        m_szNextBotIcon[0] = 0;
        m_iNPCTexture = -1; m_bNPCTile = false; m_szNPCName[0] = 0;
        m_flModelYaw = 35.0f;
        m_flSpinVelocity = 0.0f;
        m_flClickStart = -1.0;
        m_flLastAnimationTime = Plat_FloatTime();
        m_flClickScale = 1.0f;
        m_flClickFlash = 0.0f;
        m_iTabIcon = TABICON_NONE;
        SetPostChildPaintEnabled(true);
        SetPaintBorderEnabled(false);
        SetMouseInputEnabled(true);
        SetEnabled(true);
        Q_strncpy(m_szCommand, command ? command : "", sizeof(m_szCommand));
        // The spawn menu performs actions on mouse press. Source VGUI's
        // default Button requires a complete press/release over the control,
        // which can fail when the game or another panel changes mouse focus.
        SetButtonActivationType(ACTIVATE_ONPRESSED);
        SetUseCaptureMouse(false);
        SetContentAlignment(Label::a_west);
        SetTextInset(m_bTab ? 22 : 5, 0);
        SetDefaultColor(Color(238, 238, 238, 255), Color(238, 238, 238, 255));
        SetArmedColor(Color(255, 255, 255, 255), Color(255, 255, 255, 255));
    }

    virtual void ApplySchemeSettings(IScheme* pScheme)
    {
        BaseClass::ApplySchemeSettings(pScheme);
        SetPaintBorderEnabled(false);

        const Color white(255, 255, 255, 255);
        SetFgColor(white);
        SetDefaultColor(white, white);
        SetArmedColor(white, white);
        SetDepressedColor(white, white);
        SetSelectedColor(white, white);
        SetPaintBackgroundEnabled(true);
        HFont font = SpawnMenuFont(pScheme, "DefaultSmall", "Default");
        if (font != INVALID_FONT) SetFont(font);
        if (!m_bTile) return;
        UpdateTileAlignment();
    }

    void SetWeaponAuthor(const char* author)
    {
        m_pAuthor = new Label(this, "WeaponAuthor", author);
        m_pAuthor->SetMouseInputEnabled(false);
        m_pAuthor->SetKeyBoardInputEnabled(false);
        m_pAuthor->SetContentAlignment(Label::a_west);
        InvalidateLayout();
    }

    void SetListStyle(int stripe, bool category = false)
    {
        m_bListRow = true;
        m_bCategoryRow = category;
        m_iStripe = stripe;
    }
    void SetCategoryCount(int count)
    {
        m_bCategoryRow = true;
        if (!m_pAuthor)
        {
            m_pAuthor = new Label(this, "CategoryCount", "");
            m_pAuthor->SetMouseInputEnabled(false);
            m_pAuthor->SetKeyBoardInputEnabled(false);
            m_pAuthor->SetContentAlignment(Label::a_east);
        }
        char value[32]; Q_snprintf(value, sizeof(value), "%d", count);
        m_pAuthor->SetText(value);
        m_pAuthor->SetFont(GetFont());
    }
    void UpdateTileAlignment()
    {
        // A tile is text-only until its model preview actually loads.
        SetContentAlignment(Label::a_center);
        SetTextInset(3, 0);
        // Retain the label for fallback tiles; model tiles use the path tooltip.
        if (m_pModel || m_iNPCTexture >= 0) SetText("");
        if (m_szNextBotIcon[0]) SetContentAlignment(Label::a_south);
    }

    bool IsCursorOverEntry()
    {
        if (!g_bSpawnMenuOpen || !ipanel()->IsFullyVisible(GetVPanel())) return false;
        int x, y;
        input()->GetCursorPos(x, y);
        ScreenToLocal(x, y);
        return x >= 0 && y >= 0 && x < GetWide() && y < GetTall();
    }

    const char* GetHoveredModelPath()
    {
        return m_bTile && m_szModel[0] && IsCursorOverEntry() ? m_szModel : NULL;
    }

    void SetTile(const char* value)
    {
        m_bTile = true;
        UpdateTileAlignment();
        InvalidateLayout(false, true);
        if (value && !Q_strnicmp(value,"sprites/gabe_nextbots/",22))
        {
            char id[64]; char file[80];
            Q_strncpy(file,value+22,sizeof(file));
            int len=Q_strlen(file);
            if (len>4 && !Q_stricmp(file+len-4,".vmt"))
            {
                file[len-4]=0;
                if (GabeNextBotID(file,id,sizeof(id)))
                    Q_snprintf(m_szNextBotIcon,sizeof(m_szNextBotIcon),"vgui/gabe_nextbots/%s",id);
            }
            UpdateTileAlignment();
            return;
        }
        Q_strncpy(m_szModel, value ? value : "", sizeof(m_szModel));
        for (char* c = m_szModel; *c; ++c)
            if (*c == '\\') *c = '/';
        const int len = Q_strlen(m_szModel);
        if (len < 5 || Q_stricmp(m_szModel + len - 4, ".mdl") ||
            Q_strnicmp(m_szModel, "models/", 7))
            m_szModel[0] = 0;
    }

    void SetNPCIcon(const char* name, const char* value)
    {
        m_bNPCTile = true;
        Q_strncpy(m_szNPCName, name, sizeof(m_szNPCName));
        const char* model = GabeNPCModel(name, value);
        SetTile(model ? model : value);
    }
    virtual ~CSpawnFlatButton()
    {
        if (m_iNPCTexture >= 0) surface()->DestroyTextureID(m_iNPCTexture);
    }
    void UpdateModelBounds()
    {
        if (!m_pModel) return;
        const int w = MAX(1, GetWide() - 6);
        const int h = MAX(1, GetTall() - 6);
        const int mw = clamp((int)(w * m_flClickScale + 0.5f), 1, MAX(1, GetWide() - 2));
        const int mh = clamp((int)(h * m_flClickScale + 0.5f), 1, MAX(1, GetTall() - 2));
        m_pModel->SetBounds((GetWide() - mw) / 2, (GetTall() - mh) / 2, mw, mh);
    }

    void BeginClickAnimation()
    {
        if (!gabe_spawnicon_animation.GetBool()) return;
        m_flClickStart = Plat_FloatTime();
        m_flClickScale = 0.84f;
        m_flClickFlash = 1.0f;
        UpdateModelBounds();
        Repaint();
    }

    void UpdateAnimations()
    {
        const double now = Plat_FloatTime();
        const float dt = clamp((float)(now - m_flLastAnimationTime), 0.0f, 0.05f);
        m_flLastAnimationTime = now;

        if (!g_bSpawnMenuOpen || !ipanel()->IsFullyVisible(GetVPanel()))
        {
            m_flSpinVelocity = 0.0f;
            if (m_flClickStart >= 0.0)
            {
                m_flClickStart = -1.0;
                m_flClickScale = 1.0f;
                m_flClickFlash = 0.0f;
                UpdateModelBounds();
            }
            return;
        }

        if (m_pModel)
        {
            const bool spin = gabe_spawnicon_spin.GetBool() && IsCursorOverEntry();
            const float target = spin ? gabe_spawnicon_spin_speed.GetFloat() : 0.0f;
            m_flSpinVelocity += (target - m_flSpinVelocity) * (1.0f - expf(-10.0f * dt));
            if (fabsf(m_flSpinVelocity) > 0.1f)
            {
                m_flModelYaw = fmodf(m_flModelYaw + m_flSpinVelocity * dt, 360.0f);
                m_pModel->SetModelAnglesAndPosition(QAngle(0.0f, m_flModelYaw, 0.0f), vec3_origin);
                m_pModel->Repaint();
            }
            else m_flSpinVelocity = 0.0f;
        }

        if (m_flClickStart >= 0.0)
        {
            const float t = clamp((float)(now - m_flClickStart) / gabe_spawnicon_animation_time.GetFloat(), 0.0f, 1.0f);
            if (t >= 1.0f || !gabe_spawnicon_animation.GetBool())
            {
                m_flClickStart = -1.0;
                m_flClickScale = 1.0f;
                m_flClickFlash = 0.0f;
            }
            else
            {
                m_flClickScale = 1.0f - 0.16f * cosf(t * 10.0f) * expf(-5.0f * t);
                m_flClickFlash = (1.0f - t) * (1.0f - t);
            }
            UpdateModelBounds();
            Repaint();
        }
    }

    virtual void OnThink()
    {
        BaseClass::OnThink();
        UpdateAnimations();
        if (!m_bTile || !ipanel()->IsFullyVisible(GetVPanel())) return;
        if (m_bModelTried) return;
        // Never construct CMDLPanel before its material interfaces are ready.
        if (!vgui::MaterialSystem() || !vgui::MDLCache() ||
            !vgui::StudioRender() || !vgui::MatSystemSurface() ||
            !vgui::MaterialSystemHardwareConfig()) return;
        m_bModelTried = true;
        if (!m_szModel[0] || !filesystem->FileExists(m_szModel, "GAME")) return;

        // Validate the model before handing it to the viewer.
        MDLHandle_t handle = vgui::MDLCache()->FindMDL(m_szModel);
        if (handle == MDLHANDLE_INVALID) return;
        if (vgui::MDLCache()->IsErrorModel(handle))
        {
            vgui::MDLCache()->Release(handle);
            return;
        }
        m_pModel = new CSpawnModelIcon(this, "ModelIcon");
        m_pModel->SetMouseInputEnabled(false);
        m_pModel->SetKeyBoardInputEnabled(false);
        m_pModel->SetPaintBorderEnabled(false);
        m_pModel->SetGroundGrid(false);
        m_pModel->SetLookAtCamera(false);
        m_pModel->SetMDL(handle);
        vgui::MDLCache()->Release(handle);
        m_pModel->SetModelAnglesAndPosition(QAngle(0.0f, m_flModelYaw, 0.0f), vec3_origin);
        UpdateModelBounds();
        m_pModel->LookAtMDL();
        const float fov = DEG2RAD((float)m_pModel->GetCameraFOV());
        m_pModel->SetCameraFOV(RAD2DEG(2.0f * atanf(tanf(fov * 0.5f) / gabe_spawnicon_zoom.GetFloat())));
        m_pModel->SetLockView(true);
        m_pModel->SetVisible(true);
        UpdateTileAlignment();
        InvalidateLayout();
        Repaint();
    }
    virtual void PerformLayout()
    {
        BaseClass::PerformLayout();
        if (m_pAuthor)
        {
            int split = m_bCategoryRow ? MAX(1, GetWide() - 52) : GetWide() * 65 / 100;
            m_pAuthor->SetBounds(split + 3, 0, MAX(1, GetWide() - split - 7), GetTall());
            m_pAuthor->SetFont(GetFont());
            m_pAuthor->SetFgColor(Color(255, 255, 255, 255));
        }
        if (m_pModel)
        {
            UpdateModelBounds();
        }
    }
    void SetSelected(bool selected) { m_bSelected = selected; Repaint(); }

    // Dispatch directly instead of depending on queued VGUI action signals.
    virtual void OnMouseWheeled(int delta) { char cmd[64]; Q_snprintf(cmd, sizeof(cmd), "wheel_%d", delta); if (m_pTarget) m_pTarget->OnCommand(cmd); }
    virtual void OnMousePressed(MouseCode code)
    {
        if (code != MOUSE_LEFT || !IsEnabled())
        {
            BaseClass::OnMousePressed(code);
            return;
        }

        BeginClickAnimation();

        if (gabe_spawnmenu_debug.GetBool())
            Msg("GabeSpawnMenu: pressed %s (%s)\n", GetName(), m_szCommand);

        if (m_pTarget && m_szCommand[0])
            m_pTarget->OnCommand(m_szCommand);
    }

    void SetTabIcon(SpawnTabIcon_t icon)
    {
        m_iTabIcon = icon;
        if (m_bTab)
            SetTextInset(icon != TABICON_NONE ? 22 : 5, 0);
        Repaint();
    }

    static bool DrawIconMaterial(const char* material, int x, int y, int w, int h, int alpha = 255)
    {
        struct Icon { char name[128]; int id; };
        static CUtlVector<Icon> cache;
        int i = 0;
        for (; i < cache.Count(); ++i) if (!Q_stricmp(cache[i].name, material)) break;
        if (i == cache.Count()) {
            Icon icon = {}; Q_strncpy(icon.name, material, sizeof(icon.name)); icon.id = -1;
            char path[192]; Q_snprintf(path, sizeof(path), "materials/%s.vmt", material);
            if (filesystem->FileExists(path, "GAME")) {
                icon.id = surface()->CreateNewTextureID();
                surface()->DrawSetTextureFile(icon.id, material, true, false);
            }
            cache.AddToTail(icon);
        }
        if (cache[i].id < 0) return false;
        surface()->DrawSetColor(255, 255, 255, alpha);
        surface()->DrawSetTexture(cache[i].id);
        surface()->DrawTexturedRect(x, y, x + w, y + h);
        return true;
    }
    void DrawTabIconShape(int x, int y, int w, int h)
    {
        if (!m_bTab || m_iTabIcon == TABICON_NONE)
            return;

        static const char* const icons[] = { "", "props", "npcs", "weapons", "vehicles", "entities", "tools", "postprocess", "utilities" };
        char material[128]; Q_snprintf(material, sizeof(material), "vgui/gabe_spawnmenu/%s", icons[m_iTabIcon]);
        if (DrawIconMaterial(material, x, y, w, h)) return;
        Color base(220, 220, 220, 255);
        Color accent(120, 190, 120, 255);
        switch (m_iTabIcon)
        {
        default:
        case TABICON_PROPS: accent = Color(206, 190, 108, 255); break;
        case TABICON_NPCS: accent = Color(114, 178, 104, 255); break;
        case TABICON_WEAPONS: accent = Color(144, 144, 144, 255); break;
        case TABICON_VEHICLES: accent = Color(106, 160, 205, 255); break;
        case TABICON_ENTITIES: accent = Color(120, 195, 120, 255); break;
        case TABICON_TOOLS: accent = Color(140, 180, 255, 255); break;
        case TABICON_POSTPROCESS: accent = Color(194, 155, 236, 255); break;
        case TABICON_UTILITIES: accent = Color(220, 170, 92, 255); break;
        }

        surface()->DrawSetColor(base);
        const int cx = x + w / 2;
        const int cy = y + h / 2;

        switch (m_iTabIcon)
        {
        case TABICON_PROPS:
            surface()->DrawSetColor(accent);
            for (int row = 0; row < 2; ++row)
                for (int col = 0; col < 2; ++col)
                {
                    int bx = x + col * 6;
                    int by = y + row * 6;
                    surface()->DrawFilledRect(bx, by, bx + 4, by + 4);
                    surface()->DrawSetColor(45, 45, 45, 255);
                    surface()->DrawOutlinedRect(bx, by, bx + 4, by + 4);
                    surface()->DrawSetColor(accent);
                }
            break;

        case TABICON_NPCS:
            surface()->DrawSetColor(accent);
            surface()->DrawFilledRect(cx - 2, y, cx + 2, y + 4);
            surface()->DrawFilledRect(cx - 3, y + 5, cx + 3, y + 10);
            surface()->DrawFilledRect(cx - 5, y + 6, cx - 3, y + 10);
            surface()->DrawFilledRect(cx + 3, y + 6, cx + 5, y + 10);
            surface()->DrawFilledRect(cx - 3, y + 10, cx - 1, y + 14);
            surface()->DrawFilledRect(cx + 1, y + 10, cx + 3, y + 14);
            break;

        case TABICON_WEAPONS:
            surface()->DrawSetColor(accent);
            surface()->DrawFilledRect(x + 1, y + 5, x + 11, y + 8);
            surface()->DrawFilledRect(x + 8, y + 8, x + 11, y + 13);
            surface()->DrawFilledRect(x + 10, y + 6, x + 13, y + 7);
            break;

        case TABICON_VEHICLES:
            surface()->DrawSetColor(accent);
            surface()->DrawFilledRect(x + 1, y + 6, x + 13, y + 10);
            surface()->DrawFilledRect(x + 4, y + 3, x + 10, y + 6);
            surface()->DrawSetColor(35, 35, 35, 255);
            surface()->DrawFilledRect(x + 3, y + 9, x + 5, y + 12);
            surface()->DrawFilledRect(x + 9, y + 9, x + 11, y + 12);
            break;

        case TABICON_ENTITIES:
            surface()->DrawSetColor(accent);
            surface()->DrawFilledRect(cx - 1, y + 1, cx + 1, y + 13);
            surface()->DrawFilledRect(x + 1, cy - 1, x + 13, cy + 1);
            surface()->DrawFilledRect(x + 3, y + 3, x + 5, y + 5);
            surface()->DrawFilledRect(x + 9, y + 3, x + 11, y + 5);
            surface()->DrawFilledRect(x + 3, y + 9, x + 5, y + 11);
            surface()->DrawFilledRect(x + 9, y + 9, x + 11, y + 11);
            break;

        case TABICON_TOOLS:
            surface()->DrawSetColor(accent);
            surface()->DrawFilledRect(x + 6, y + 2, x + 8, y + 11);
            surface()->DrawFilledRect(x + 4, y + 9, x + 10, y + 11);
            surface()->DrawFilledRect(x + 2, y + 11, x + 5, y + 14);
            surface()->DrawFilledRect(x + 9, y + 11, x + 12, y + 14);
            surface()->DrawSetColor(48, 48, 48, 255);
            surface()->DrawFilledRect(x + 6, y + 12, x + 8, y + 14);
            break;

        case TABICON_POSTPROCESS:
            surface()->DrawSetColor(accent);
            surface()->DrawFilledRect(x + 6, y + 1, x + 8, y + 11);
            surface()->DrawFilledRect(x + 4, y + 3, x + 10, y + 5);
            surface()->DrawFilledRect(x + 3, y + 8, x + 11, y + 10);
            surface()->DrawSetColor(base);
            surface()->DrawFilledRect(x + 1, y + 1, x + 3, y + 3);
            surface()->DrawFilledRect(x + 11, y + 1, x + 13, y + 3);
            break;

        case TABICON_UTILITIES:
            surface()->DrawSetColor(accent);
            surface()->DrawFilledRect(x + 2, y + 6, x + 12, y + 8);
            surface()->DrawFilledRect(x + 9, y + 2, x + 11, y + 12);
            surface()->DrawSetColor(base);
            surface()->DrawFilledRect(x + 1, y + 5, x + 3, y + 9);
            surface()->DrawFilledRect(x + 8, y + 1, x + 12, y + 3);
            break;
        }
    }

    virtual void PaintBackground()
    {
        const int w = GetWide(), h = GetTall();
        int shade = m_bTile ? 154 : (m_bTab ? 125 : 65);
        if (m_bListRow) shade = m_bCategoryRow ? 48 : (m_iStripe & 1 ? 86 : 101);
        if (IsArmed()) shade += 18;
        if (IsDepressed()) shade = 75;
        shade = clamp(shade, 0, 255);
        if (m_bSelected && !m_bTab)
            surface()->DrawSetColor(90, 163, 201, 255);
        else if (m_bSelected && m_bTab)
            surface()->DrawSetColor(153, 153, 153, 255);
        else
            surface()->DrawSetColor(shade, shade, shade, 255);
        surface()->DrawFilledRect(0, 0, w, h);
        if (m_bTab) DrawTabIconShape(5, MAX(2, (h - 14) / 2), 14, 14);
        if (m_bTile)
        {
            if (!DrawIconMaterial("vgui/gabe_spawnmenu/tile", 0, 0, w, h))
                for (int y = 1; y < h - 1; ++y)
                {
                    int v = clamp(shade + 18 - 36 * y / MAX(1, h) - (y & 1 ? 4 : 0), 0, 255);
                    surface()->DrawSetColor(v, v, v, 255);
                    surface()->DrawFilledRect(1, y, w - 1, y + 1);
                }
            if (m_szNextBotIcon[0])
            {
                int size=MAX(1,MIN(w-8,h-22));
                DrawIconMaterial(m_szNextBotIcon,(w-size)/2,3,size,size);
            }
            surface()->DrawSetColor(48, 48, 48, 255);
            surface()->DrawOutlinedRect(0, 0, w, h);
            surface()->DrawSetColor(200, 200, 200, 180);
            surface()->DrawFilledRect(1, 1, w - 1, 2);
            surface()->DrawFilledRect(1, 1, 2, h - 1);
        }
        else if (!m_bListRow)
        {
            surface()->DrawSetColor(85, 85, 85, 255);
            surface()->DrawOutlinedRect(0, 0, w, h);
            surface()->DrawSetColor(190, 190, 190, 180);
            surface()->DrawFilledRect(1, 1, w - 1, 2);
        }
        if (GetHoveredModelPath())
        {
            surface()->DrawSetColor(100, 185, 230, 255);
            surface()->DrawOutlinedRect(0, 0, GetWide(), GetTall());
            surface()->DrawSetColor(205, 245, 255, 255);
            surface()->DrawOutlinedRect(1, 1, GetWide() - 1, GetTall() - 1);
            surface()->DrawOutlinedRect(2, 2, GetWide() - 2, GetTall() - 2);
        }
    }
    virtual void PostChildPaint()
    {
        BaseClass::PostChildPaint();
        if (m_bNPCTile && IsCursorOverEntry())
        {
            surface()->DrawSetColor(100, 185, 230, 255);
            surface()->DrawOutlinedRect(0, 0, GetWide(), GetTall());
        }
        if (m_flClickFlash <= 0.0f) return;
        const int w = GetWide(), h = GetTall();
        surface()->DrawSetColor(255, 255, 255, (int)(65.0f * m_flClickFlash));
        surface()->DrawFilledRect(0, 0, w, h);
        surface()->DrawSetColor(255, 255, 255, (int)(255.0f * m_flClickFlash));
        surface()->DrawOutlinedRect(0, 0, w, h);
        surface()->DrawOutlinedRect(1, 1, w - 1, h - 1);
    }
private:
    int m_iNPCTexture;
    bool m_bNPCTile;
    char m_szNPCName[128];
    float m_flModelYaw, m_flSpinVelocity;
    double m_flClickStart, m_flLastAnimationTime;
    float m_flClickScale, m_flClickFlash;
    int m_iTabIcon;
    bool m_bTab, m_bSelected;
    Panel* m_pTarget;
    char m_szCommand[64];
    bool m_bTile;
    CMDLPanel* m_pModel;
    bool m_bModelTried;
    char m_szModel[256];
    char m_szNextBotIcon[128];
    Label* m_pAuthor;
    bool m_bCategoryRow, m_bListRow;
    int m_iStripe;

public:
    void SetSpawnCommand(const char* command)
    {
        Q_strncpy(m_szCommand, command ? command : "", sizeof(m_szCommand));
    }
};



// Native VGUI scrollbar with row-based range and proportional thumb.
static void LayoutSpawnScrollBar(ScrollBar* bar, int total, int page,
    int& offset, int x, int y, int height)
{
    page = MAX(1, page);
    total = MAX(page, total);
    offset = clamp(offset, 0, total - page);
    bar->SetRange(0, total);
    bar->SetRangeWindow(page);
    bar->SetButtonPressedScrollValue(1);
    bar->SetValue(offset);
    bar->SetBounds(x, y, 16, MAX(1, height));
    bar->SetVisible(total > page && height > 0);
}

class CGabeToolControls : public vgui::Panel
{
    DECLARE_CLASS_SIMPLE(CGabeToolControls, vgui::Panel);
    struct Row { char property[32], label[64]; float lo, hi, value; bool integer; };
    CUtlVector<Row> m_Rows;
    struct Choice { char property[32], label[48]; const char* const* names; int count, selected; };
    CUtlVector<Choice> m_Choices;
    int ChoiceHeight() const { return m_Choices.Count() * 38; }
    void AddChoice(const char* property, const char* label, const char* const* names, int count)
    {
        Choice a = {}; Q_strncpy(a.property, property, sizeof(a.property)); Q_strncpy(a.label, label, sizeof(a.label));
        a.names = names; a.count = count; const char* v = SavedValue(property);
        a.selected = v ? clamp(atoi(v), 0, count - 1) : 0; m_Choices.AddToTail(a);
    }
    struct Check { char property[32], label[64]; bool checked; };
    CUtlVector<Check> m_Checks;
    int CheckHeight() const { return m_Checks.Count() * 26; }
    void AddCheck(const char* property, const char* label, bool checked = false)
    {
        Check a = {}; Q_strncpy(a.property, property, sizeof(a.property));
        Q_strncpy(a.label, label, sizeof(a.label));
        const char* v = SavedValue(property);
        a.checked = v ? atoi(v) != 0 : checked;
        m_Checks.AddToTail(a);
    }
    struct Saved { char property[32]; char value[32]; };
    CUtlVector<Saved> m_Saved;
    const char* SavedValue(const char* prop) {
        for (int i = 0; i < m_Saved.Count(); ++i) if (!Q_stricmp(prop, m_Saved[i].property)) return m_Saved[i].value;
        return NULL;
    }
    char m_RGBProperty[32], m_KeyProperty[32];
    float m_Hue, m_Saturation, m_Value;
    int m_Key, m_Drag, m_RopeMaterial;
    bool m_Rope;
    int MaterialHeight() const { return m_Rope ? 76 : 0; }
    void Send(const char* property, const char* value)
    {
        if (!engine->IsInGame()) return;
        int i = 0; for (; i < m_Saved.Count(); ++i) if (!Q_stricmp(property, m_Saved[i].property)) break;
        if (i == m_Saved.Count()) { Saved a = {}; Q_strncpy(a.property, property, sizeof(a.property)); m_Saved.AddToTail(a); }
        Q_strncpy(m_Saved[i].value, value, sizeof(m_Saved[i].value));
        char cmd[128]; Q_snprintf(cmd, sizeof(cmd), "gabe_mtool_setting %s %s", property, value);
        engine->ServerCmd(cmd, true);
    }
    void RGB(float hue, float sat, float val, int& r, int& g, int& b)
    {
        float h = hue * 6.0f; int sector = (int)h; float f = h - sector;
        float p = val * (1 - sat), q = val * (1 - sat * f), t = val * (1 - sat * (1 - f));
        float rr = 0, gg = 0, bb = 0;
        switch (sector % 6) {
        case 0: rr = val; gg = t; bb = p; break; case 1: rr = q; gg = val; bb = p; break;
        case 2: rr = p; gg = val; bb = t; break; case 3: rr = p; gg = q; bb = val; break;
        case 4: rr = t; gg = p; bb = val; break; default: rr = val; gg = p; bb = q; break;
        }
        r = (int)(rr * 255 + 0.5f); g = (int)(gg * 255 + 0.5f); b = (int)(bb * 255 + 0.5f);
    }
    void Text(int x, int y, const char* str)
    {
        if (m_Font == vgui::INVALID_FONT) return;
        wchar_t w[128]; V_UTF8ToUnicode(str, w, sizeof(w));
        vgui::surface()->DrawSetTextFont(m_Font); vgui::surface()->DrawSetTextColor(240, 240, 240, 255);
        vgui::surface()->DrawSetTextPos(x, y); vgui::surface()->DrawPrintText(w, V_wcslen(w));
    }
    vgui::HFont m_Font;
    int WheelHeight() const { return m_RGBProperty[0] ? 148 : 0; }
    int KeyHeight() const { return m_KeyProperty[0] ? 116 : 0; }
    int TrackWidth() { return MAX(1, GetWide() - 74); }
    int ChannelX(int i) { return 102 + i * MAX(15, (GetWide() - 154) / 4); }
    void Rect(int x, int y, int w, int h, int r, int g, int b) { vgui::surface()->DrawSetColor(r, g, b, 255); vgui::surface()->DrawFilledRect(x, y, x + w, y + h); }
    void HSV(int r, int g, int b) {
        float rr = r / 255.0f, gg = g / 255.0f, bb = b / 255.0f;
        float hi = MAX(rr, MAX(gg, bb)), lo = MIN(rr, MIN(gg, bb)), d = hi - lo;
        m_Value = hi; m_Saturation = hi > 0 ? d / hi : 0;
        if (d > 0) { m_Hue = (hi == rr ? (gg - bb) / d : hi == gg ? 2 + (bb - rr) / d : 4 + (rr - gg) / d) / 6; if (m_Hue < 0)m_Hue += 1; }
    }
    void SendColor() { int r, g, b; RGB(m_Hue, m_Saturation, m_Value, r, g, b); char v[32]; Q_snprintf(v, sizeof(v), "%d", (r << 16) | (g << 8) | b); Send(m_RGBProperty, v); }
    void Section(int y, int h) { Rect(0, y, GetWide(), h, 125, 125, 125); Rect(0, y + h - 1, GetWide(), 1, 62, 62, 62); }
    void Knob(int x, int y) { for (int j = -5; j <= 5; ++j) { int w = (int)sqrtf(30.0f - j * j); Rect(x - w, y + j, w * 2 + 1, 1, 48, 119, 170); } Rect(x - 2, y - 3, 3, 3, 150, 213, 255); }
    static int Swatch(int i) { const int colors[] = { 0xff0000,0x00ff00,0x0000ff,0xffff00,0xff00ff,0x00ffff,0xff8000,0x8040ff,0xffffff,0xc0c0c0,0x808080,0x000000 }; return colors[i]; }
    void UpdateDrag(int x, int y)
    {
        if (m_Drag == -2) {
            float dx = (float)x - 53, dy = (float)y - 72;
            m_Hue = atan2f(dy, dx) / 6.2831853f; if (m_Hue < 0)m_Hue += 1;
            m_Saturation = clamp(sqrtf(dx * dx + dy * dy) / 43.0f, 0.0f, 1.0f);
        }
        else if (m_Drag <= -3 && m_Drag >= -6) {
            int v = (int)(255 * clamp((111 - y) / 76.0f, 0.0f, 1.0f) + 0.5f);
            if (m_Drag == -3)m_Value = v / 255.0f;
            else { int r, g, b; RGB(m_Hue, m_Saturation, m_Value, r, g, b); if (m_Drag == -4)r = v; else if (m_Drag == -5)g = v; else b = v; HSV(r, g, b); }
        }
        else if (m_Drag >= 0 && m_Drag < m_Rows.Count()) {
            Row& a = m_Rows[m_Drag]; a.value = a.lo + (a.hi - a.lo) * clamp((x - 8) / (float)TrackWidth(), 0.0f, 1.0f);
            if (a.integer)a.value = floorf(a.value + 0.5f);
        }
        Repaint();
    }
public:
    CGabeToolControls(vgui::Panel* parent) : BaseClass(parent, "AdvancedControls")
    {
        m_Font = vgui::INVALID_FONT; m_Drag = -1; Configure(""); SetMouseInputEnabled(true); SetKeyBoardInputEnabled(false); SetPaintBackgroundEnabled(false);
    }
    virtual void ApplySchemeSettings(vgui::IScheme* scheme) { BaseClass::ApplySchemeSettings(scheme); m_Font = scheme->GetFont("DefaultSmall", false); if (m_Font == vgui::INVALID_FONT)m_Font = scheme->GetFont("Default", false); }
    void AddSlider(const char* prop, const char* label, float lo, float hi, float value, bool integer = false)
    {
        Row a = {}; Q_strncpy(a.property, prop, sizeof(a.property)); Q_strncpy(a.label, label, sizeof(a.label)); a.lo = lo; a.hi = hi; a.value = value; a.integer = integer; m_Rows.AddToTail(a);
    }
    void Configure(const char* cmd)
    {
        if (m_Drag != -1) { m_Drag = -1; vgui::input()->SetMouseCapture(0); }
        m_Rope = false; m_RopeMaterial = 0; m_Rows.RemoveAll(); m_Choices.RemoveAll(); m_Checks.RemoveAll(); m_RGBProperty[0] = m_KeyProperty[0] = 0; m_Hue = 0; m_Saturation = 1; m_Value = 1; m_Key = 0;
        if (Q_strnicmp(cmd, "mtool_mode ", 11)) { SetVisible(false); return; }
        const char* mode = cmd + 11;
        if (!Q_stricmp(mode, "rope")) {
            m_Rope = true; const char* v = SavedValue("rope_material"); if (v)m_RopeMaterial = clamp(atoi(v), 0, 6);
            AddSlider("rope_width", "Rope width", 0.5f, 16, 2);
            AddSlider("rope_extra", "Extra length", 0, 512, 8, true);
            AddSlider("rope_segments", "Segments", 2, 32, 12, true);
        }
        else if (!Q_stricmp(mode, "emitter")) AddSlider("emitter_rate", "Emission rate", 2, 60, 20, true);
        else if (!Q_stricmp(mode, "lamp")) { Q_strncpy(m_RGBProperty, "lamprgb", sizeof(m_RGBProperty)); m_Hue = 0.1667f; m_Saturation = 0.1373f; AddSlider("lamp_length", "Beam length", 64, 1024, 256, true); AddSlider("lamp_width", "Beam width", 8, 128, 48, true); }
        else if (!Q_stricmp(mode, "slider")) AddSlider("slider_travel", "Travel (+/- units)", 1, 1024, 128, true);
        else if (!Q_stricmp(mode, "color")) Q_strncpy(m_RGBProperty, "rgb", sizeof(m_RGBProperty));
        else if (!Q_stricmp(mode, "light_watermelon")) Q_strncpy(m_RGBProperty, "lightrgb", sizeof(m_RGBProperty));
        else if (!Q_stricmp(mode, "thruster")) {
            static const char* const directions[] = { "Into face","Away from face","Surface up","Surface down","Surface right","Surface left" };
            AddChoice("thruster_direction", "Thrust direction", directions, ARRAYSIZE(directions));
            Q_strncpy(m_KeyProperty, "thruster_key", sizeof(m_KeyProperty)); AddSlider("thruster_force", "Force", 100, 40000, 5000, true);
        }
        else if (!Q_stricmp(mode, "remote_camera")) { Q_strncpy(m_KeyProperty, "camera_key", sizeof(m_KeyProperty)); AddSlider("camera_fov", "Camera FOV", 25, 120, 90, true); AddCheck("camera_track_player", "Track player", false); }
        else if (!Q_stricmp(mode, "balloon")) AddSlider("balloon_lift", "Lift", 100, 1000, 300, true);
        else if (!Q_stricmp(mode, "nextbot_speed")) AddSlider("nextbot_speed", "Movement speed", 20, 1000, 280, true);
        else if (!Q_stricmp(mode, "nextbot_health")) AddSlider("nextbot_health", "Maximum health", 1, 10000, 100, true);
        else if (!Q_stricmp(mode, "nextbot_behavior")) { static const char* const names[] = { "Chase","Follow owner","Wander","Idle","Hide","Ambush" }; AddChoice("nextbot_behavior", "Behavior", names, ARRAYSIZE(names)); }
        else if (!Q_stricmp(mode, "nextbot_damage")) AddSlider("nextbot_damage", "Attack damage", 0, 200, 25, true);
        else if (!Q_stricmp(mode, "nextbot_volume")) AddSlider("nextbot_volume", "Audio volume (%)", 0, 100, 65, true);
        else if (!Q_stricmp(mode, "nextbot_size")) AddSlider("nextbot_size", "Sprite scale (%)", 10, 400, 50, true);
        else if (!Q_stricmp(mode, "weight")) AddSlider("weight", "Mass (kg)", 1, 5000, 50, true);
        else if (!Q_stricmp(mode, "scale")) AddSlider("scale", "Model + physics scale (x)", 0.1f, 20.0f, 1.0f);
        else if (!Q_stricmp(mode, "stacker")) { AddSlider("stack_count", "Copies", 1, 12, 4, true); AddSlider("stack_gap", "Spacing", 1, 128, 2, true); }
        else if (!Q_stricmp(mode, "physicalproperties")) AddSlider("damping", "Damping", 0, 20, 0.5f);
        else if (!Q_stricmp(mode, "elastic") || !Q_stricmp(mode, "hydraulic") || !Q_stricmp(mode, "muscle") || !Q_stricmp(mode, "winch") || !Q_stricmp(mode, "motor") || !Q_stricmp(mode, "hoverball") || !Q_stricmp(mode, "buoyancy") || !Q_stricmp(mode, "keepupright") || !Q_stricmp(mode, "magnetise")) {
            Q_strncpy(m_KeyProperty, "device_key", sizeof(m_KeyProperty)); AddSlider("strength", "Strength", 0.1f, 4, 1);
            if (!Q_stricmp(mode, "hoverball")) { AddSlider("hover_offset", "Height offset", -256, 512, 0, true); AddSlider("hover_damping", "Damping", 1, 12, 5); }
            if (!Q_stricmp(mode, "motor")) AddSlider("motor_speed", "Speed (deg/s)", -720, 720, 180, true);
            if (!Q_stricmp(mode, "magnetise")) AddSlider("magnet_radius", "Radius", 32, 512, 256, true);
        }
        if (!Q_stricmp(mode, "launch")) AddSlider("launch_speed", "Speed (units/s)", 0, 1500, 600, true);
        if (!Q_stricmp(mode, "opacity")) AddSlider("opacity", "Opacity", 0, 255, 180, true);
        if (!Q_stricmp(mode, "wheel")) {
            static const char* const models[] = { "Car wheel","Small tire","Medium tire","Large tire","Saw blade","Oil drum","Watermelon","Metal bucket","Propane tank","Wooden crate","Washing machine","Gas canister" };
            static const char* const directions[] = { "Forward (+ axis)","Reverse (- axis)" };
            static const char* const axes[] = { "Automatic (shortest)","Model X","Model Y","Model Z" };
            AddChoice("wheel_model", "Wheel model", models, ARRAYSIZE(models));
            AddChoice("wheel_direction", "Rotation direction", directions, ARRAYSIZE(directions));
            AddChoice("wheel_axle", "Model axle", axes, ARRAYSIZE(axes));
            Q_strncpy(m_KeyProperty, "device_key", sizeof(m_KeyProperty)); AddSlider("wheel_speed", "Speed (deg/s)", 0, 720, 360, true); AddSlider("wheel_torque", "Torque limit", 100, 50000, 10000, true);
        }
        if (!Q_stricmp(mode, "suspension")) { Q_strncpy(m_KeyProperty, "device_key", sizeof(m_KeyProperty)); AddSlider("spring_length", "Rest length", 1, 512, 64, true); AddSlider("strength", "Strength", 0.1f, 4, 1); AddSlider("spring_damping", "Damping", 0, 20, 5); }
        if (!Q_stricmp(mode, "precision")) AddSlider("placement_gap", "Surface clearance", 1, 64, 2, true);
        if (!Q_stricmp(mode, "proximity")) { Q_strncpy(m_KeyProperty, "logic_key", sizeof(m_KeyProperty)); m_Key = 1; AddSlider("sensor_radius", "Radius", 32, 512, 128, true); }
        if (!Q_stricmp(mode, "timer")) { Q_strncpy(m_KeyProperty, "logic_key", sizeof(m_KeyProperty)); m_Key = 1; AddSlider("timer_interval", "Interval (seconds)", 0.5f, 60, 2); }
        if (!Q_stricmp(mode, "spin")) AddSlider("spin_speed", "Speed (deg/s)", -720, 720, 180, true);
        for (int i = 0; i < m_Rows.Count(); ++i) { const char* v = SavedValue(m_Rows[i].property); if (v) m_Rows[i].value = clamp((float)atof(v), m_Rows[i].lo, m_Rows[i].hi); }
        if (m_RGBProperty[0]) { const char* v = SavedValue(m_RGBProperty); if (v) { int c = atoi(v); HSV((c >> 16) & 255, (c >> 8) & 255, c & 255); } }
        if (m_KeyProperty[0]) { const char* v = SavedValue(m_KeyProperty); if (v)m_Key = atoi(v); }
        SetVisible(DesiredHeight() > 0); Repaint();
    }
    int DesiredHeight() const { return WheelHeight() + KeyHeight() + MaterialHeight() + ChoiceHeight() + CheckHeight() + m_Rows.Count() * 38; }
    virtual void Paint()
    {
        using namespace vgui;
        if (m_RGBProperty[0]) {
            Section(0, 148); Text(6, 5, "Colour");
            for (int y = 29; y < 115; y += 2) for (int x = 10; x < 96; x += 2) {
                float dx = x + 1 - 53.0f, dy = y + 1 - 72.0f, sat = sqrtf(dx * dx + dy * dy) / 43;
                if (sat > 1)continue; float h = atan2f(dy, dx) / 6.2831853f; if (h < 0)h += 1;
                int r, g, b; RGB(h, sat, 1, r, g, b); Rect(x, y, 2, 2, r, g, b);
            }
            int r, g, b; RGB(m_Hue, m_Saturation, m_Value, r, g, b);
            int sx = 53 + (int)(cosf(m_Hue * 6.2831853f) * m_Saturation * 43), sy = 72 + (int)(sinf(m_Hue * 6.2831853f) * m_Saturation * 43);
            surface()->DrawSetColor(20, 20, 20, 255); surface()->DrawOutlinedRect(sx - 4, sy - 4, sx + 5, sy + 5);
            surface()->DrawSetColor(255, 255, 255, 255); surface()->DrawOutlinedRect(sx - 3, sy - 3, sx + 4, sy + 4);
            int values[] = { (int)(m_Value * 255),r,g,b }; const char* names[] = { "V","R","G","B" };
            for (int i = 0; i < 4; ++i) {
                int x = ChannelX(i); Text(x, 18, names[i]); Rect(x - 1, 34, 13, 79, 45, 45, 45);
                for (int j = 0; j < 76; ++j) {
                    int v = 255 - j * 255 / 75, rr = 0, gg = 0, bb = 0;
                    if (!i)RGB(m_Hue, m_Saturation, v / 255.0f, rr, gg, bb); else if (i == 1)rr = v; else if (i == 2)gg = v; else bb = v;
                    Rect(x, 35 + j, 11, 1, rr, gg, bb);
                }
                int yy = 111 - values[i] * 76 / 255; Rect(x - 2, yy, 15, 2, 255, 255, 255); char t[8]; Q_snprintf(t, sizeof(t), "%d", values[i]); Text(x - 2, 116, t);
            }
            if (GetWide() >= 220) { int x = GetWide() - 46; Rect(x, 34, 40, 32, r, g, b); for (int i = 0; i < 12; ++i) { int c = Swatch(i); Rect(x + (i % 4) * 10, 70 + (i / 4) * 12, 9, 11, (c >> 16) & 255, (c >> 8) & 255, c & 255); } }
            char label[32]; Q_snprintf(label, sizeof(label), "#%02X%02X%02X", r, g, b); Text(12, 125, label);
        }
        int top = WheelHeight();
        if (m_KeyProperty[0]) {
            Section(top, 116); Text(8, top, !Q_stricmp(m_KeyProperty, "logic_key") ? "Output group (toggle)" : "Activation: select to bind key");
            const int keys[] = { 7,8,9,4,5,6,1,2,3,10,0 };
            for (int i = 0; i < 11; ++i) {
                int w = MAX(1, (GetWide() - 16) / 3), x = 8 + (i % 3) * w, y = top + 18 + (i / 3) * 24;
                if (m_Key == keys[i])surface()->DrawSetColor(90, 163, 201, 255); else surface()->DrawSetColor(90, 90, 90, 255);
                surface()->DrawFilledRect(x, y, x + w - 2, y + 22); char txt[16]; if (!keys[i])Q_strncpy(txt, (!Q_stricmp(m_KeyProperty, "logic_key") || !Q_stricmp(m_KeyProperty, "camera_key")) ? "None" : "Always", sizeof(txt)); else Q_snprintf(txt, sizeof(txt), "%d", keys[i] % 10); Text(x + 4, y + 3, txt);
            }
        }
        top += KeyHeight();
        if (m_Rope) {
            Section(top, 76); Text(6, top + 3, "Material");
            int w = MAX(1, (GetWide() - 12) / 7);
            const int colors[] = { 0x888888,0xb49757,0x777777,0xff4444,0x64bfff,0x99ffff,0xffffff };
            const char* names[] = { "Cable","Rope","Chain","Red laser","Blue electric","Physbeam","Xbeam" };
            for (int i = 0; i < 7; ++i) {
                int x = 6 + i * w, col = colors[i]; Rect(x, top + 20, w - 2, 32, 42, 42, 42);
                for (int j = 0; j < 24; ++j) { int d = (i == 2 && j % 6 < 2) ? 4 : 0; Rect(x + w / 2 - 2 + d, top + 24 + j, 4, 1, (col >> 16) & 255, (col >> 8) & 255, col & 255); }
                if (i == m_RopeMaterial) { surface()->DrawSetColor(80, 185, 255, 255); surface()->DrawOutlinedRect(x, top + 20, x + w - 2, top + 52); }
            }
            Text(6, top + 56, names[m_RopeMaterial]);
            top += 76;
        }
        for (int i = 0; i < m_Choices.Count(); ++i) {
            Choice& a = m_Choices[i]; int y = top + i * 38; Section(y, 38); Text(6, y + 2, a.label);
            Rect(6, y + 18, GetWide() - 12, 18, 48, 48, 48);
            Rect(6, y + 18, 22, 18, 48, 119, 170); Rect(GetWide() - 28, y + 18, 22, 18, 48, 119, 170);
            Text(13, y + 19, "<"); Text(GetWide() - 21, y + 19, ">"); Text(34, y + 19, a.names[a.selected]);
        }
        top += ChoiceHeight();
        for (int i = 0; i < m_Checks.Count(); ++i) {
            const Check& a = m_Checks[i]; int y = top + i * 26;
            Section(y, 26); Rect(8, y + 5, 16, 16, 45, 45, 45);
            surface()->DrawSetColor(190, 190, 190, 255);
            surface()->DrawOutlinedRect(8, y + 5, 24, y + 21);
            if (a.checked) {
                Rect(10, y + 7, 12, 12, 48, 119, 170);
                surface()->DrawSetColor(255, 255, 255, 255);
                surface()->DrawLine(12, y + 13, 15, y + 16);
                surface()->DrawLine(15, y + 16, 21, y + 9);
            }
            Text(30, y + 5, a.label);
        }
        top += CheckHeight();
        for (int i = 0; i < m_Rows.Count(); ++i) {
            Row& a = m_Rows[i]; int y = top + i * 38; char txt[96]; Section(y, 38); Text(6, y + 2, a.label);
            Rect(8, y + 21, TrackWidth(), 11, 48, 48, 48); Rect(8, y + 21, TrackWidth(), 1, 32, 32, 32);
            int x = 8 + (int)((a.value - a.lo) / (a.hi - a.lo) * TrackWidth()); Knob(x, y + 26);
            Rect(GetWide() - 60, y + 18, 54, 17, 49, 49, 49); Q_snprintf(txt, sizeof(txt), a.integer ? "%.0f" : "%.2f", a.value); Text(GetWide() - 56, y + 19, txt);
        }

    }
    virtual void OnMousePressed(vgui::MouseCode code)
    {
        if (code != ButtonCode_t::MOUSE_LEFT)return; int x, y; vgui::input()->GetCursorPos(x, y); ScreenToLocal(x, y);
        if (m_RGBProperty[0] && y < WheelHeight()) {
            if (GetWide() >= 220 && x >= GetWide() - 46 && x < GetWide() - 6 && y >= 70 && y < 106) { int c = Swatch((y - 70) / 12 * 4 + (x - (GetWide() - 46)) / 10); HSV((c >> 16) & 255, (c >> 8) & 255, c & 255); SendColor(); Repaint(); return; }
            if (x >= 10 && x < 96 && y >= 29 && y < 115)m_Drag = -2;
            else if (y >= 34 && y <= 112) { for (int i = 0; i < 4; ++i)if (x >= ChannelX(i) - 2 && x < ChannelX(i) + 13) { m_Drag = -3 - i; break; } }
            if (m_Drag == -1)return;
        }
        else if (m_KeyProperty[0] && y >= WheelHeight() && y < WheelHeight() + KeyHeight()) {
            int yy = y - WheelHeight() - 18, w = MAX(1, (GetWide() - 16) / 3); if (yy < 0 || x < 8 || x >= 8 + 3 * w)return;
            int i = (yy / 24) * 3 + (x - 8) / w; const int keys[] = { 7,8,9,4,5,6,1,2,3,10,0 }; if (i < 0 || i >= 11)return;
            m_Key = keys[i]; if (m_Key > 0 && Q_stricmp(m_KeyProperty, "logic_key")) GabeBindDeviceKey(m_Key); char value[16]; Q_snprintf(value, sizeof(value), "%d", m_Key); Send(m_KeyProperty, value); Repaint(); return;
        }
        else {
            int yy = y - WheelHeight() - KeyHeight();
            if (m_Rope && yy >= 0 && yy < 76) { int w = MAX(1, (GetWide() - 12) / 7); if (yy >= 20 && yy < 52 && x >= 6 && x < 6 + w * 7) { m_RopeMaterial = (x - 6) / w; char v[8]; Q_snprintf(v, sizeof(v), "%d", m_RopeMaterial); Send("rope_material", v); Repaint(); } return; }
            yy -= MaterialHeight();
            if (yy >= 0 && yy < ChoiceHeight()) {
                Choice& a = m_Choices[yy / 38];
                if (yy % 38 >= 18 && x >= 6 && x < GetWide() - 6) {
                    int step = x < 28 ? -1 : 1; a.selected = (a.selected + step + a.count) % a.count;
                    char v[16]; Q_snprintf(v, sizeof(v), "%d", a.selected); Send(a.property, v); Repaint();
                }
                return;
            }
            yy -= ChoiceHeight();
            if (yy >= 0 && yy < CheckHeight()) {
                if (x >= 6 && x < GetWide()-6) {
                    Check& a = m_Checks[yy/26]; a.checked = !a.checked;
                    Send(a.property, a.checked ? "1" : "0"); Repaint();
                }
                return;
            }
            yy -= CheckHeight(); if (yy < 0 || yy / 38 >= m_Rows.Count())return; m_Drag = yy / 38;
        }
        vgui::input()->SetMouseCapture(GetVPanel()); UpdateDrag(x, y);
    }
    virtual void OnCursorMoved(int x, int y) { if (m_Drag != -1)UpdateDrag(x, y); }
    virtual void OnMouseReleased(vgui::MouseCode code)
    {
        if (code != ButtonCode_t::MOUSE_LEFT || m_Drag == -1)return;
        int x, y; vgui::input()->GetCursorPos(x, y); ScreenToLocal(x, y); UpdateDrag(x, y);
        char value[32]; if (m_Drag <= -2 && m_Drag >= -6) { int r, g, b; RGB(m_Hue, m_Saturation, m_Value, r, g, b); Q_snprintf(value, sizeof(value), "%d", (r << 16) | (g << 8) | b); Send(m_RGBProperty, value); }
        else if (m_Drag >= 0 && m_Drag < m_Rows.Count()) { Row& a = m_Rows[m_Drag]; Q_snprintf(value, sizeof(value), a.integer ? "%.0f" : "%.3f", a.value); Send(a.property, value); }
        m_Drag = -1; vgui::input()->SetMouseCapture(0);
    }
    virtual void OnMouseCaptureLost() { m_Drag = -1; BaseClass::OnMouseCaptureLost(); }
};

class CToolSettingsPanel : public Panel
{
    DECLARE_CLASS_SIMPLE(CToolSettingsPanel, Panel);
public:
    struct SettingEntry_t
    {
        CSpawnFlatButton* button;
        char command[128];
    };

    CToolSettingsPanel(Panel* parent) : BaseClass(parent, "ToolSettings")
    {
        SetPaintBackgroundEnabled(true);
        m_iSettingsScroll = 0;
        m_pAdvancedControls = new CGabeToolControls(this);
        m_pAdvancedControls->SetVisible(false);
        m_pSettingsScroll = new ScrollBar(this, "SettingsScroll", true);
        m_pSettingsScroll->SetVisible(false);
        m_pTitle = new Label(this, "ToolSettingsTitle", "Tool Settings");
        m_pDesc = new Label(this, "ToolSettingsDesc", "Click a tool on the left to configure it here.");
        m_pSection = new Label(this, "ToolSettingsSection", "Settings");
        m_pTitle->SetContentAlignment(Label::a_west);
        m_pDesc->SetContentAlignment(Label::a_northwest);
        m_pSection->SetContentAlignment(Label::a_west);
        m_pDesc->SetWrap(true);
        m_szToolName[0] = 0;
        m_szToolCommand[0] = 0;
    }

    virtual void ApplySchemeSettings(IScheme* pScheme)
    {
        BaseClass::ApplySchemeSettings(pScheme);
        HFont titleFont = SpawnMenuFont(pScheme, "DefaultLarge", "DefaultBold");
        HFont sectionFont = SpawnMenuFont(pScheme, "DefaultBold", "Default");
        HFont textFont = SpawnMenuFont(pScheme, "DefaultSmall", "Default");
        if (titleFont != INVALID_FONT) m_pTitle->SetFont(titleFont);
        if (textFont != INVALID_FONT) m_pDesc->SetFont(textFont);
        if (sectionFont != INVALID_FONT) m_pSection->SetFont(sectionFont);
        m_pTitle->SetFgColor(Color(255, 255, 255, 255));
        m_pDesc->SetFgColor(Color(230, 230, 230, 255));
        m_pSection->SetFgColor(Color(255, 255, 255, 255));
    }

    virtual void PaintBackground()
    {
        surface()->DrawSetColor(48, 48, 48, 245);
        surface()->DrawFilledRect(0, 0, GetWide(), GetTall());
        surface()->DrawSetColor(145, 145, 145, 255);
        surface()->DrawOutlinedRect(0, 0, GetWide(), GetTall());
        surface()->DrawSetColor(72, 72, 72, 255);
        surface()->DrawFilledRect(0, 34, GetWide(), 35);
    }

    void ClearSettings()
    {
        for (int i = 0; i < m_Settings.Count(); ++i)
        {
            if (m_Settings[i].button)
            {
                m_Settings[i].button->SetVisible(false);
                m_Settings[i].button->MarkForDeletion();
            }
        }
        m_Settings.RemoveAll();
        m_iSettingsScroll = 0;
        m_pSettingsScroll->SetValue(0);
    }

    void AddSetting(const char* text, const char* command)
    {
        SettingEntry_t entry = {};
        char id[64], cmd[32];
        Q_snprintf(id, sizeof(id), "ToolSetting_%d", m_Settings.Count());
        Q_snprintf(cmd, sizeof(cmd), "setting_%d", m_Settings.Count());
        entry.button = new CSpawnFlatButton(this, id, text, this, cmd);
        Q_strncpy(entry.command, command ? command : "", sizeof(entry.command));
        m_Settings.AddToTail(entry);
    }

    void AddCommonToolButtons(const char* toolCommand)
    {
        if (toolCommand && toolCommand[0])
        {
            char cmd[192];
            if (!Q_strnicmp(toolCommand, "mtool_mode ", 11))
                Q_snprintf(cmd, sizeof(cmd), "gabe_mtool_mode %s", toolCommand + 11);
            else Q_snprintf(cmd, sizeof(cmd), "gabe_spawn command \"%s\"", toolCommand);
            AddSetting("Select Tool", cmd);
        }
        AddSetting("Undo Last", "gabe_undo");
    }

    void ShowTool(const char* toolName, const char* toolCommand)
    {
        ClearSettings();
        Q_strncpy(m_szToolName, toolName ? toolName : "Tool Settings", sizeof(m_szToolName));
        Q_strncpy(m_szToolCommand, toolCommand ? toolCommand : "", sizeof(m_szToolCommand));
        m_pTitle->SetText(m_szToolName[0] ? m_szToolName : "Tool Settings");
        m_pSection->SetText("Settings");

        const char* desc = "Choose a tool on the left. Any settings for that tool appear here.";
        if (!Q_strnicmp(m_szToolCommand, "mtool_mode ", 11))
        {
            const char* mode = m_szToolCommand + 11;
            const MultitoolMode_t registered = GabeMToolFindMode(mode);
            if (registered != MODE_MAX) desc = g_GabeMToolInfo[registered].help;
            AddCommonToolButtons(m_szToolCommand);
            AddSetting("Cancel Selection", "gabe_mtool_setting action cancel");
            if (!Q_stricmp(mode, "duplicate")) AddSetting("Clear Clipboard", "gabe_mtool_setting action clearclipboard");
            if (!Q_stricmp(mode, "wheel") || !Q_stricmp(mode, "thruster")) AddSetting("Bind all numpad keys", "gabe_bind_device_keys");
            if (!Q_stricmp(mode, "remove"))
            {
                desc = "Remove deletes the entity you click. It does not use extra settings.";
            }
            else if (!Q_stricmp(mode, "distance"))
            {
                desc = "Distance measures how far away the target is. It does not use extra settings.";
            }
            else if (!Q_stricmp(mode, "color"))
            {
                desc = "Set the color preset used by the Color tool.";
                AddSetting("Red", "gabe_mtool_setting color red");
                AddSetting("Orange", "gabe_mtool_setting color orange");
                AddSetting("Yellow", "gabe_mtool_setting color yellow");
                AddSetting("Green", "gabe_mtool_setting color green");
                AddSetting("Blue", "gabe_mtool_setting color blue");
                AddSetting("Purple", "gabe_mtool_setting color purple");
                AddSetting("Pink", "gabe_mtool_setting color pink");
                AddSetting("White", "gabe_mtool_setting color white");
                AddSetting("Black", "gabe_mtool_setting color black");
                AddSetting("Rainbow", "gabe_mtool_setting color rainbow");
            }
            else if (!Q_stricmp(mode, "rope") || !Q_stricmp(mode, "slider") || !Q_stricmp(mode, "ballsocket") || !Q_stricmp(mode, "weld") || !Q_stricmp(mode, "hinge"))
            {
                desc = "Left click two objects to connect. Right click cancels or clears owned constraints.";
            }
            else if (!Q_stricmp(mode, "constraint"))
            {
                desc = "Choose which constraint type the Multitool will create.";
                AddSetting("Ball Socket", "gabe_mtool_setting constraint ballsocket");
                AddSetting("Weld", "gabe_mtool_setting constraint weld");
                AddSetting("Rope", "gabe_mtool_setting constraint rope");
                AddSetting("Slider", "gabe_mtool_setting constraint slider");
                AddSetting("Axis", "gabe_mtool_setting constraint hinge");
                AddSetting("Clear Constraints", "gabe_mtool_setting action clearconstraints");
            }
            else if (!Q_stricmp(mode, "ignite"))
            {
                desc = "Ignite sets the clicked entity on fire. No extra settings are needed.";
            }
            else if (!Q_stricmp(mode, "duplicate"))
            {
                desc = "Duplicate copies the targeted entity. No extra settings are needed here.";
            }
            else if (!Q_stricmp(mode, "explode"))
            {
                desc = "Explode detonates the selected entity. No extra settings are needed.";
            }
            else if (!Q_stricmp(mode, "pointmessage"))
            {
                desc = "Open the message editor, apply your text, then place a message in the world.";
                AddSetting("Edit Message...", "pointmessage_edit");
                AddSetting("Clear Point Messages", "gabe_mtool_setting action clearpointmessages");
            }
            else if (!Q_stricmp(mode, "light_watermelon"))
            {
                desc = "Choose the light color used when spawning the light watermelon.";
                AddSetting("Red", "gabe_mtool_setting lightcolor red");
                AddSetting("Green", "gabe_mtool_setting lightcolor green");
                AddSetting("Blue", "gabe_mtool_setting lightcolor blue");
                AddSetting("Yellow", "gabe_mtool_setting lightcolor yellow");
                AddSetting("Purple", "gabe_mtool_setting lightcolor purple");
                AddSetting("White", "gabe_mtool_setting lightcolor white");
                AddSetting("Rainbow", "gabe_mtool_setting lightcolor rainbow");
            }
            else if (!Q_stricmp(mode, "decal"))
            {
                desc = "Choose which decal the Decal tool places.";
                AddSetting("Blood", "gabe_mtool_setting decal blood");
                AddSetting("Scorch", "gabe_mtool_setting decal scorch");
                AddSetting("Concrete", "gabe_mtool_setting decal impact_concrete");
                AddSetting("Metal", "gabe_mtool_setting decal impact_metal");
                AddSetting("Glass", "gabe_mtool_setting decal impact_glass");
                AddSetting("Sand", "gabe_mtool_setting decal impact_sand");
                AddSetting("Yellow Blood", "gabe_mtool_setting decal yellowblood");
            }
            else if (!Q_stricmp(mode, "material"))
            {
                desc = "Choose the render effect used by the Render Effects tool.";
                AddSetting("None", "gabe_mtool_setting material none");
                AddSetting("Pulse Slow", "gabe_mtool_setting material pulse_slow");
                AddSetting("Pulse Fast", "gabe_mtool_setting material pulse_fast");
                AddSetting("Fade Slow", "gabe_mtool_setting material fade_slow");
                AddSetting("Fade Fast", "gabe_mtool_setting material fade_fast");
                AddSetting("Flicker Slow", "gabe_mtool_setting material flicker_slow");
                AddSetting("Flicker Fast", "gabe_mtool_setting material flicker_fast");
                AddSetting("Hologram", "gabe_mtool_setting material hologram");
                AddSetting("Glow Shell", "gabe_mtool_setting material glowshell");
            }
            else if (!Q_stricmp(mode, "faceposer"))
            {
                desc = "Choose the face preset applied by the Faceposer tool.";
                AddSetting("Smile", "gabe_mtool_setting face smile");
                AddSetting("Sad", "gabe_mtool_setting face sad");
                AddSetting("Angry", "gabe_mtool_setting face angry");
                AddSetting("Scared", "gabe_mtool_setting face scared");
                AddSetting("Surprised", "gabe_mtool_setting face surprised");
                AddSetting("Neutral", "gabe_mtool_setting face neutral");
            }
            else if (!Q_stricmp(mode, "balloon"))
            {
                desc = "Choose the lift force used by the Balloon tool.";
                AddSetting("100", "gabe_mtool_setting balloon 100");
                AddSetting("300", "gabe_mtool_setting balloon 300");
                AddSetting("500", "gabe_mtool_setting balloon 500");
                AddSetting("700", "gabe_mtool_setting balloon 700");
                AddSetting("1000", "gabe_mtool_setting balloon 1000");
            }
            else if (!Q_stricmp(mode, "thruster"))
            {
                desc = "Left click mounts a thruster with the selected direction. Right click near its base toggles it.";
                AddSetting("Low", "gabe_mtool_setting thruster low");
                AddSetting("Medium", "gabe_mtool_setting thruster medium");
                AddSetting("High", "gabe_mtool_setting thruster high");
            }
            else if (!Q_stricmp(mode, "elastic"))
            {
                desc = "Spring strength.";
                AddSetting("Strength: 0.5", "gabe_mtool_setting strength 0.5");
                AddSetting("Strength: 1", "gabe_mtool_setting strength 1");
                AddSetting("Strength: 2", "gabe_mtool_setting strength 2");
                AddSetting("Strength: 4", "gabe_mtool_setting strength 4");
            }
            else if (!Q_stricmp(mode, "hydraulic"))
            {
                desc = "Hydraulic strength.";
                AddSetting("Strength: 0.5", "gabe_mtool_setting strength 0.5");
                AddSetting("Strength: 1", "gabe_mtool_setting strength 1");
                AddSetting("Strength: 2", "gabe_mtool_setting strength 2");
                AddSetting("Strength: 4", "gabe_mtool_setting strength 4");
            }
            else if (!Q_stricmp(mode, "muscle"))
            {
                desc = "Muscle strength.";
                AddSetting("Strength: 0.5", "gabe_mtool_setting strength 0.5");
                AddSetting("Strength: 1", "gabe_mtool_setting strength 1");
                AddSetting("Strength: 2", "gabe_mtool_setting strength 2");
                AddSetting("Strength: 4", "gabe_mtool_setting strength 4");
            }
            else if (!Q_stricmp(mode, "winch"))
            {
                desc = "Winch strength.";
                AddSetting("Strength: 0.5", "gabe_mtool_setting strength 0.5");
                AddSetting("Strength: 1", "gabe_mtool_setting strength 1");
                AddSetting("Strength: 2", "gabe_mtool_setting strength 2");
                AddSetting("Strength: 4", "gabe_mtool_setting strength 4");
            }
            else if (!Q_stricmp(mode, "motor"))
            {
                desc = "Motor speed in degrees per second.";
                AddSetting("Motor speed: -360", "gabe_mtool_setting motor_speed -360");
                AddSetting("Motor speed: -180", "gabe_mtool_setting motor_speed -180");
                AddSetting("Motor speed: 90", "gabe_mtool_setting motor_speed 90");
                AddSetting("Motor speed: 180", "gabe_mtool_setting motor_speed 180");
                AddSetting("Motor speed: 360", "gabe_mtool_setting motor_speed 360");
                AddSetting("Motor speed: 720", "gabe_mtool_setting motor_speed 720");
            }
            else if (!Q_stricmp(mode, "buoyancy"))
            {
                desc = "Buoyancy strength.";
                AddSetting("Strength: 0.5", "gabe_mtool_setting strength 0.5");
                AddSetting("Strength: 1", "gabe_mtool_setting strength 1");
                AddSetting("Strength: 2", "gabe_mtool_setting strength 2");
                AddSetting("Strength: 4", "gabe_mtool_setting strength 4");
            }
            else if (!Q_stricmp(mode, "hoverball"))
            {
                desc = "Left click places or updates a hoverball. Right click removes it. Height offset is relative to the prop at placement.";
                AddSetting("Strength: 0.5", "gabe_mtool_setting strength 0.5");
                AddSetting("Strength: 1", "gabe_mtool_setting strength 1");
                AddSetting("Strength: 2", "gabe_mtool_setting strength 2");
                AddSetting("Strength: 4", "gabe_mtool_setting strength 4");
            }
            else if (!Q_stricmp(mode, "keepupright"))
            {
                desc = "Orientation stabilization strength.";
                AddSetting("Strength: 0.5", "gabe_mtool_setting strength 0.5");
                AddSetting("Strength: 1", "gabe_mtool_setting strength 1");
                AddSetting("Strength: 2", "gabe_mtool_setting strength 2");
                AddSetting("Strength: 4", "gabe_mtool_setting strength 4");
            }
            else if (!Q_stricmp(mode, "magnetise"))
            {
                desc = "Magnet radius in units.";
                AddSetting("Magnet radius: 64", "gabe_mtool_setting magnet_radius 64");
                AddSetting("Magnet radius: 128", "gabe_mtool_setting magnet_radius 128");
                AddSetting("Magnet radius: 256", "gabe_mtool_setting magnet_radius 256");
                AddSetting("Magnet radius: 512", "gabe_mtool_setting magnet_radius 512");
            }
            else if (!Q_stricmp(mode, "weight"))
            {
                desc = "Target mass in kilograms.";
                AddSetting("Weight: 1", "gabe_mtool_setting weight 1");
                AddSetting("Weight: 10", "gabe_mtool_setting weight 10");
                AddSetting("Weight: 50", "gabe_mtool_setting weight 50");
                AddSetting("Weight: 100", "gabe_mtool_setting weight 100");
                AddSetting("Weight: 500", "gabe_mtool_setting weight 500");
                AddSetting("Weight: 1000", "gabe_mtool_setting weight 1000");
                AddSetting("Weight: 5000", "gabe_mtool_setting weight 5000");
            }
            else if (!Q_stricmp(mode, "scale"))
            {
                desc = "Left click scales a prop or ragdoll model; right click resets to 1x. VPhysics collision shapes are NOT resized.";
                AddSetting("Scale: 0.25x", "gabe_mtool_setting scale 0.25");
                AddSetting("Scale: 0.5x", "gabe_mtool_setting scale 0.5");
                AddSetting("Scale: 1x", "gabe_mtool_setting scale 1");
                AddSetting("Scale: 2x", "gabe_mtool_setting scale 2");
                AddSetting("Scale: 3x", "gabe_mtool_setting scale 3");
                AddSetting("Scale: 5x", "gabe_mtool_setting scale 5");
            }
            else if (!Q_stricmp(mode, "physicalproperties"))
            {
                desc = "Gravity and damping.";
                AddSetting("Damping: 0", "gabe_mtool_setting damping 0");
                AddSetting("Damping: 0.5", "gabe_mtool_setting damping 0.5");
                AddSetting("Damping: 1", "gabe_mtool_setting damping 1");
                AddSetting("Damping: 5", "gabe_mtool_setting damping 5");
                AddSetting("Damping: 10", "gabe_mtool_setting damping 10");
                AddSetting("Damping: 20", "gabe_mtool_setting damping 20");
                AddSetting("Gravity on", "gabe_mtool_setting gravity 1");
                AddSetting("Gravity off", "gabe_mtool_setting gravity 0");
            }
            else if (!Q_stricmp(mode, "freeze")) desc = "Freeze or unfreeze physics props.";
            else if (!Q_stricmp(mode, "gravity")) desc = "Left disables gravity; right enables it.";
            else if (!Q_stricmp(mode, "brake")) desc = "Left stops linear and angular motion; right wakes the prop.";
            else if (!Q_stricmp(mode, "launch")) desc = "Left launches along your aim; right stops the prop.";
            else if (!Q_stricmp(mode, "align")) desc = "Left levels the prop and snaps yaw to 90 degrees; right resets angles.";
            else if (!Q_stricmp(mode, "opacity")) desc = "Left applies opacity; right restores opaque rendering.";
            else if (!Q_stricmp(mode, "drag")) desc = "Left enables air drag; right disables it.";
            else if (!Q_stricmp(mode, "wheel")) desc = "Left click a prop face to mount the selected model. Choose rotation direction and model axle. Right click an existing wheel to reverse its rotation. Use Undo or Remove to delete it.";
            else if (!Q_stricmp(mode, "nocollide")) desc = "Select two props to disable their mutual collision. Right click restores owned pairs.";
            else if (!Q_stricmp(mode, "suspension")) desc = "Select two anchors for a damped suspension spring. Right click removes it.";
            else if (!Q_stricmp(mode, "precision")) desc = "Select a prop, then a destination surface. Right click cancels.";
            else if (!Q_stricmp(mode, "copyproperties")) desc = "Right click samples mass, colour, gravity and damping. Left click applies them.";
            else if (!Q_stricmp(mode, "proximity")) desc = "Attach a switch to a prop. A player entering its radius toggles the selected group. Right click removes it.";
            else if (!Q_stricmp(mode, "timer")) desc = "Attach a repeating timer to a prop. It toggles the selected group at each interval. Right click removes it.";
            else if (!Q_stricmp(mode, "spin")) desc = "Left sets angular velocity; right stops rotation.";
            else if (!Q_stricmp(mode, "emitter"))
            {
                desc = "Left click places an emitter. Right click removes one you own.";
                AddSetting("Sparks", "gabe_mtool_setting emitter_type 0");
                AddSetting("Steam", "gabe_mtool_setting emitter_type 1");
                AddSetting("Heat distortion", "gabe_mtool_setting emitter_type 2");
                AddSetting("Smoke", "gabe_mtool_setting emitter_type 3");
                AddSetting("Dark smoke", "gabe_mtool_setting emitter_type 4");
                AddSetting("Mist", "gabe_mtool_setting emitter_type 5");
            }
            else if (!Q_stricmp(mode, "lamp"))
            {
                desc = "Left click places a spotlight. Right click at its base to remove it.";
            }
            else if (!Q_stricmp(mode, "stacker"))
            {
                desc = "Number of copies and spacing.";
                AddSetting("Stack count: 1", "gabe_mtool_setting stack_count 1");
                AddSetting("Stack count: 2", "gabe_mtool_setting stack_count 2");
                AddSetting("Stack count: 4", "gabe_mtool_setting stack_count 4");
                AddSetting("Stack count: 8", "gabe_mtool_setting stack_count 8");
                AddSetting("Stack count: 12", "gabe_mtool_setting stack_count 12");
                AddSetting("Gap: 2", "gabe_mtool_setting stack_gap 2");
                AddSetting("Gap: 8", "gabe_mtool_setting stack_gap 8");
                AddSetting("Gap: 16", "gabe_mtool_setting stack_gap 16");
                AddSetting("Gap: 32", "gabe_mtool_setting stack_gap 32");
            }
            else
            {
                if (registered == MODE_MAX) desc = "This tool currently has no extra panel settings.";
            }
        }
        else if (!Q_strnicmp(m_szToolCommand, "gabe_glow_color ", 16))
        {
            desc = "This glow color command is ready to use. Click Select Tool to apply that color, then use Add Glow or Remove Glow.";
            AddCommonToolButtons(m_szToolCommand);
            AddSetting("Add Glow", "gabe_spawn command \"gabe_glowadd\"");
            AddSetting("Remove Glow", "gabe_spawn command \"gabe_glowremove\"");
        }
        else if (!Q_stricmp(m_szToolCommand, "gabe_glowadd") || !Q_stricmp(m_szToolCommand, "gabe_glowremove"))
        {
            desc = "Glow functions operate on the entity you are aiming at.";
            AddCommonToolButtons(m_szToolCommand);
        }
        else
        {
            AddCommonToolButtons(m_szToolCommand);
            desc = "This command does not expose extra settings in the panel.";
        }

        // Graphical controls replace duplicate preset rows; retain action buttons.
        m_pAdvancedControls->Configure(m_szToolCommand);
        if (m_pAdvancedControls->DesiredHeight() > 0)
        {
            // Keep existing non-slider options such as gravity and undo.
            for (int i = m_Settings.Count() - 1; i >= 0; --i)
            {
                const char* c = m_Settings[i].command;
                static const char* prefixes[] = { "color ", "lightcolor ", "balloon ", "thruster ", "weight ", "damping ", "stack_count ", "stack_gap ", "strength ", "motor_speed ", "magnet_radius " };
                if (Q_strnicmp(c, "gabe_mtool_setting ", 19)) continue;
                for (int j = 0; j < ARRAYSIZE(prefixes); ++j)
                {
                    if (Q_strnicmp(c + 19, prefixes[j], Q_strlen(prefixes[j]))) continue;
                    m_Settings[i].button->SetVisible(false);
                    m_Settings[i].button->MarkForDeletion();
                    m_Settings.Remove(i);
                    break;
                }
            }
            for (int i = 0; i < m_Settings.Count(); ++i) {
                char cmd[32]; Q_snprintf(cmd, sizeof(cmd), "setting_%d", i);
                m_Settings[i].button->SetSpawnCommand(cmd);
            }
        }
        m_pDesc->SetText(desc);
        InvalidateLayout(true);
    }

    virtual void OnCommand(const char* command)
    {
        if (!Q_stricmp(command, "pointmessage_edit"))
        {
            if (!g_bPointMessagePopupOpen && engine->IsInGame())
            {
                VPANEL root = enginevgui->GetPanel(PANEL_INGAMESCREENS);
                if (root)
                {
                    engine->ClientCmd_Unrestricted("gabe_forceclosespmenu\n");
                    new CGabePointMessageDialog(root);
                }
            }
            return;
        }
        if (!Q_strnicmp(command, "wheel_", 6))
        {
            OnMouseWheeled(atoi(command + 6));
            return;
        }
        if (!Q_strnicmp(command, "setting_", 8))
        {
            int index = atoi(command + 8);
            if (index >= 0 && index < m_Settings.Count())
            {
                const char* exec = m_Settings[index].command;
                if (!Q_stricmp(exec, "pointmessage_edit"))
                {
                    OnCommand("pointmessage_edit");
                    return;
                }
                if (exec && exec[0])
                {
                    char full[160];
                    Q_snprintf(full, sizeof(full), "%s\n", exec);
                    if (!Q_strnicmp(exec, "gabe_mtool_setting ", Q_strlen("gabe_mtool_setting ")) ||
                        !Q_strnicmp(exec, "gabe_mtool_mode ", Q_strlen("gabe_mtool_mode ")) || !Q_stricmp(exec, "gabe_undo"))
                    {
                        if (engine->IsInGame()) engine->ServerCmd(exec, true);
                    }
                    else engine->ClientCmd_Unrestricted(full);
                    if (!Q_strnicmp(exec, "gabe_mtool_setting emitter_type ", Q_strlen("gabe_mtool_setting emitter_type ")))
                    {
                        for (int j = 0; j < m_Settings.Count(); ++j)
                            if (!Q_strnicmp(m_Settings[j].command, "gabe_mtool_setting emitter_type ", Q_strlen("gabe_mtool_setting emitter_type ")))
                                m_Settings[j].button->SetSelected(j == index);
                    }
                    surface()->PlaySound("ui/buttonclickrelease.wav");
                }
            }
            return;
        }
        BaseClass::OnCommand(command);
    }

    virtual void OnThink()
    {
        BaseClass::OnThink();
        if (m_pSettingsScroll->IsVisible() &&
            m_pSettingsScroll->GetValue() != m_iSettingsScroll)
        {
            m_iSettingsScroll = m_pSettingsScroll->GetValue();
            InvalidateLayout(true);
        }
    }
    virtual void OnMouseWheeled(int delta)
    {
        m_iSettingsScroll = MAX(0, m_iSettingsScroll - delta);
        InvalidateLayout(true);
    }
    virtual void PerformLayout()
    {
        BaseClass::PerformLayout();
        const int pad = 8;
        const int w = GetWide();
        m_pTitle->SetBounds(pad, 8, w - pad * 2, 20);
        m_pDesc->SetBounds(pad, 40, w - pad * 2, 60);
        m_pSection->SetBounds(pad, 108, w - pad * 2, 18);
        int y = 100;
        m_pDesc->SetBounds(pad, 36, w - pad * 2, 40);
        m_pSection->SetBounds(pad, 78, w - pad * 2, 18);
        int advancedHeight = m_pAdvancedControls->DesiredHeight();
        m_pAdvancedControls->SetBounds(pad, y, MAX(1, w - pad * 2), advancedHeight);
        m_pAdvancedControls->SetVisible(advancedHeight > 0);
        if (advancedHeight > 0) y += advancedHeight + 6;
        int cols = (w >= 300) ? 2 : 1;
        int gap = 4;
        int bh = 24;
        int rows = MAX(1, (GetTall() - y - pad + gap) / (bh + gap));
        int totalRows = (m_Settings.Count() + cols - 1) / cols;
        LayoutSpawnScrollBar(m_pSettingsScroll, totalRows, rows,
            m_iSettingsScroll, w - 19, y, GetTall() - y - pad);
        int contentW = w - (totalRows > rows ? 19 : 0);
        int bw = MAX(1, (contentW - pad * 2 - gap * (cols - 1)) / cols);
        for (int i = 0; i < m_Settings.Count(); ++i)
        {
            int row = i / cols - m_iSettingsScroll;
            int col = i % cols;
            bool visible = row >= 0 && row < rows && y + row * (bh + gap) + bh <= GetTall() - pad;
            m_Settings[i].button->SetVisible(visible);
            if (!visible) continue;
            int bx = pad + col * (bw + gap);
            int by = y + row * (bh + gap);
            m_Settings[i].button->SetBounds(bx, by, bw, bh);
        }
    }

private:
    CGabeToolControls* m_pAdvancedControls;
    ScrollBar* m_pSettingsScroll;
    int m_iSettingsScroll;
    Label* m_pTitle;
    Label* m_pDesc;
    Label* m_pSection;
    CUtlVector<SettingEntry_t> m_Settings;
    char m_szToolName[128];
    char m_szToolCommand[256];
};

// Tool headings are labels, not buttons; they never execute commands.
class CSpawnToolHeading : public Label
{
    DECLARE_CLASS_SIMPLE(CSpawnToolHeading, Label);
public:
    CSpawnToolHeading(Panel* parent, const char* name, const char* text)
        : BaseClass(parent, name, text), m_pOwner(parent)
    {
        SetContentAlignment(Label::a_west);
        SetTextInset(6, 0);
        SetPaintBackgroundEnabled(true);
        SetPaintBorderEnabled(false);
        SetKeyBoardInputEnabled(false);
        SetMouseInputEnabled(true);
    }
    virtual void ApplySchemeSettings(IScheme* scheme)
    {
        BaseClass::ApplySchemeSettings(scheme);
        HFont font = SpawnMenuFont(scheme, "DefaultBold", "Default");
        if (font != INVALID_FONT) SetFont(font);
        SetFgColor(Color(255, 255, 255, 255));
        SetPaintBackgroundEnabled(true);
        SetPaintBorderEnabled(false);
    }
    virtual void PaintBackground()
    {
        surface()->DrawSetColor(62, 62, 62, 255);
        surface()->DrawFilledRect(0, 0, GetWide(), GetTall());
        surface()->DrawSetColor(150, 150, 150, 255);
        surface()->DrawFilledRect(0, GetTall() - 1, GetWide(), GetTall());
    }
    virtual void OnMouseWheeled(int delta)
    {
        if (m_pOwner) m_pOwner->OnMouseWheeled(delta);
    }
private:
    Panel* m_pOwner;
};

enum EntryType_t { ENTRY_BUTTON, ENTRY_LABEL };
struct SpawnEntry_t
{
    EntryType_t type;
    CSpawnFlatButton* button;
    Label* label;
    char name[256];
    char value[256];
    int group;
    char spawnType[32];
};

// Per-tab content. ~Label entries begin a fresh column.
// Standalone search dialog; the spawn menu retains normal hold-to-open behavior.
static bool g_bPropSearchPopupOpen = false;
static void GabeApplyTabSearch(const char* tab, const char* text);
class CGabePropSearchDialog : public Frame
{
    DECLARE_CLASS_SIMPLE(CGabePropSearchDialog, Frame);
    class CEntry : public TextEntry
    {
        DECLARE_CLASS_SIMPLE(CEntry, TextEntry);
    public:
        CEntry(Panel* parent) : BaseClass(parent, "SearchText") {}
        virtual void OnKeyCodeTyped(KeyCode code)
        {
            if (code == KEY_ENTER || code == KEY_PAD_ENTER || code == KEY_ESCAPE)
            {
                GetParent()->OnCommand(code == KEY_ESCAPE ? "cancel" : "apply");
                return;
            }
            BaseClass::OnKeyCodeTyped(code);
        }
    };
    CEntry* m_pEntry;
    bool m_bWaitingForRelease;
public:
    char m_szTab[64];
    CGabePropSearchDialog(VPANEL parent, const char* tab, const char* current) : BaseClass(NULL, "PropSearchDialog")
    {
        SetParent(parent);
        Q_strncpy(m_szTab, tab, sizeof(m_szTab));
        char title[96]; Q_snprintf(title, sizeof(title), "Search %s", tab);
        SetTitle(title, true);
        SetSize(420, 140);
        SetSizeable(false);
        SetDeleteSelfOnClose(true);
        Label* prompt = new Label(this, "Prompt", "Search all categories by name or spawn command:");
        prompt->SetBounds(12, 32, 396, 20);
        m_pEntry = new CEntry(this);
        m_pEntry->SetBounds(12, 55, 396, 24);
        m_pEntry->SetMaximumCharCount(255);
        m_pEntry->SetText(current);
        Button* clear = new Button(this, "Clear", "Clear", this, "clear");
        clear->SetBounds(12, 96, 80, 26);
        Button* apply = new Button(this, "Apply", "Search", this, "apply");
        apply->SetBounds(238, 96, 80, 26);
        Button* cancel = new Button(this, "Cancel", "Cancel", this, "cancel");
        cancel->SetBounds(328, 96, 80, 26);
        m_bWaitingForRelease = input()->IsKeyDown(KEY_Q);
        m_pEntry->SetEnabled(!m_bWaitingForRelease);
        g_bPropSearchPopupOpen = true;
        MoveToCenterOfScreen();
        Activate();
        if (!m_bWaitingForRelease) m_pEntry->RequestFocus();
    }
    virtual ~CGabePropSearchDialog() { g_bPropSearchPopupOpen = false; }
    virtual void OnThink()
    {
        BaseClass::OnThink();
        if (!engine->IsInGame()) { Close(); return; }
        if (m_bWaitingForRelease && !input()->IsKeyDown(KEY_Q))
        {
            m_bWaitingForRelease = false;
            m_pEntry->SetEnabled(true);
            m_pEntry->RequestFocus();
        }
    }
    virtual void OnCommand(const char* cmd)
    {
        if (!Q_stricmp(cmd, "cancel")) { Close(); return; }
        if (!Q_stricmp(cmd, "clear")) { m_pEntry->SetText(""); if (!m_bWaitingForRelease) m_pEntry->RequestFocus(); return; }
        if (!Q_stricmp(cmd, "apply"))
        {
            if (m_bWaitingForRelease) return;
            char text[256]; m_pEntry->GetText(text, sizeof(text));
            GabeApplyTabSearch(m_szTab, text);
            Close(); return;
        }
        BaseClass::OnCommand(cmd);
    }
};
// The NPC list scrolls under its fixed equipment/search controls, not over them.
class CSpawnNPCViewport : public Panel
{
    DECLARE_CLASS_SIMPLE(CSpawnNPCViewport, Panel);
public:
    CSpawnNPCViewport(Panel* parent) : BaseClass(parent, "NPCViewport"), m_pOwner(parent)
    {
        SetPaintBackgroundEnabled(false);
        SetPaintBorderEnabled(false);
        SetMouseInputEnabled(true);
        SetKeyBoardInputEnabled(false);
    }
    virtual void OnMouseWheeled(int delta)
    {
        if (m_pOwner) m_pOwner->OnMouseWheeled(delta);
    }
private:
    Panel* m_pOwner;
};

class CSpawnButtonColumns : public Panel
{
    DECLARE_CLASS_SIMPLE(CSpawnButtonColumns, Panel);
public:
    CSpawnButtonColumns(Panel* parent, const char* type, bool tools) : BaseClass(parent, "SpawnColumns")
    {
        Q_strncpy(m_szSpawnType, type, sizeof(m_szSpawnType)); m_szSearch[0] = 0;
        m_iGroup = -1; m_iScroll = 0; m_iCategoryScroll = 0; m_iButtonWide = 64; m_iButtonTall = 64; m_iColumnSpacing = 2;
        m_bTools = tools;
        m_bNPCGrid = false;
        m_pNPCViewport = new CSpawnNPCViewport(this); m_pNPCViewport->SetVisible(false);
        m_bPropSearch = false; m_szSearchTab[0] = 0;
        m_pSearch = new CSpawnFlatButton(this, "PropSearch", "Search Models...", this, "search_edit"); m_pSearch->SetVisible(false);
        m_pSearchClear = new CSpawnFlatButton(this, "SearchClear", "X", this, "search_clear"); m_pSearchClear->SetVisible(false);
        m_pSearchLabel = new Label(this, "SearchLabel", "Search models:"); m_pSearchLabel->SetVisible(false);
        m_pNPCWeapons = new ComboBox(this, "NPCWeapons", 8, false); m_pNPCWeapons->SetVisible(false);
        m_pNPCWeaponLabel = new Label(this, "NPCWeaponLabel", "NPC weapon:"); m_pNPCWeaponLabel->SetVisible(false);
        m_pNPCWeapons->AddItem("Default / preset weapon", NULL);
        m_pNPCWeapons->SilentActivateItemByRow(0);
        m_bToolDragging = false;
        m_iDragLast = -1;
        m_iLastSelectedIndex = -1;
        m_bWeaponList = !Q_stricmp(type, "weapon");
        m_pWeaponName = new Label(this, "WeaponNameHeader", "Name");
        m_pWeaponAuthor = new Label(this, "WeaponAuthorHeader", "Author");
        m_pWeaponName->SetVisible(m_bWeaponList);
        m_pWeaponAuthor->SetVisible(m_bWeaponList);
        m_pCategoryScrollBar = new ScrollBar(this, "CategoryScrollBar", true);
        m_pItemScrollBar = new ScrollBar(this, "ItemScrollBar", true);
        m_pCategoryScrollBar->SetVisible(false);
        m_pItemScrollBar->SetVisible(false);
        m_pPrev = new CSpawnFlatButton(this, "Prev", "<", this, "prev");
        m_pNext = new CSpawnFlatButton(this, "Next", ">", this, "next");
        m_pPage = new Label(this, "Page", "");
        m_pCategoryName = new Label(this, "CategoryName", "Name");
        m_pCategoryCount = new Label(this, "CategoryCountHeader", "Count");
        m_pCategoryName->SetContentAlignment(Label::a_center);
        m_pCategoryCount->SetContentAlignment(Label::a_center);
        m_pCategoryName->SetMouseInputEnabled(false);
        m_pCategoryCount->SetMouseInputEnabled(false);
        m_pCategoryName->SetVisible(false);
        m_pCategoryCount->SetVisible(false);
        SetPaintBackgroundEnabled(true);
    }
    const SpawnEntry_t* GetHoveredEntry()
    {
        if (m_bTools || !ipanel()->IsFullyVisible(GetVPanel())) return NULL;
        if (m_bNPCGrid)
        {
            if (m_pNPCWeapons->IsDropdownVisible()) return NULL;
            int x, y; input()->GetCursorPos(x, y); m_pNPCViewport->ScreenToLocal(x, y);
            if (x < 0 || y < 0 || x >= m_pNPCViewport->GetWide() || y >= m_pNPCViewport->GetTall())
                return NULL;
        }
        for (int i = 0; i < m_Entries.Count(); ++i)
        {
            const SpawnEntry_t& e = m_Entries[i];
            if (e.type == ENTRY_BUTTON && e.button && e.button->IsCursorOverEntry()) return &e;
        }
        return NULL;
    }
    void SetNPCGrid(bool enabled) { m_bNPCGrid = enabled; m_pNPCViewport->SetVisible(enabled); m_pNPCWeapons->SetVisible(enabled); m_pNPCWeaponLabel->SetVisible(enabled); InvalidateLayout(); }
    void SetPropSearch(const char* tab) {
        m_bPropSearch = tab && *tab;
        Q_strncpy(m_szSearchTab, m_bPropSearch ? tab : "", sizeof(m_szSearchTab));
        m_pSearch->SetText("Search...");
        m_pSearchLabel->SetText("Search:");
        m_pSearch->SetVisible(m_bPropSearch);
        m_pSearchClear->SetVisible(m_bPropSearch);
        m_pSearchLabel->SetVisible(m_bPropSearch);
        InvalidateLayout();
    }
    void HideWeaponDropdown() { if (m_bNPCGrid && m_pNPCWeapons->IsDropdownVisible()) m_pNPCWeapons->HideMenu(); }
    const char* GetNPCWeaponChoice() {
        KeyValues* data = m_pNPCWeapons->GetActiveItemUserData();
        return data ? data->GetString("weapon", "") : "";
    }
    void SelectNPCWeaponChoice(const char* weapon) {
        for (int row = 0; row < m_pNPCWeapons->GetItemCount(); ++row) {
            int id = m_pNPCWeapons->GetItemIDFromRow(row);
            KeyValues* data = m_pNPCWeapons->GetItemUserData(id);
            if (!Q_stricmp(data ? data->GetString("weapon", "") : "", weapon ? weapon : "")) {
                m_pNPCWeapons->SilentActivateItem(id); return;
            }
        }
        m_pNPCWeapons->SilentActivateItemByRow(0);
    }
    void EnsureNPCWeapons() {
        static const char* const options[][2] = {
            { "None (unarmed)", "npc_create_equipment weapon_none" }, { "Pistol", "npc_create_equipment weapon_pistol" },
            { "SMG1", "npc_create_equipment weapon_smg1" }, { "AR2", "npc_create_equipment weapon_ar2" },
            { "Shotgun", "npc_create_equipment weapon_shotgun" }, { "Stunstick", "npc_create_equipment weapon_stunstick" },
            { "Crowbar", "npc_create_equipment weapon_crowbar" }, { "RPG", "npc_create_equipment weapon_rpg" },
            { "Suitcase", "npc_create_equipment weapon_citizensuitcase" },
            { "Package", "npc_create_equipment weapon_citizenpackage" }
        };
        for (int i = 0; i < ARRAYSIZE(options); ++i) AddNPCWeapon(options[i][0], options[i][1], "command");
    }
    void AddNPCWeapon(const char* name, const char* command, const char* /*type*/) {
        char weapon[64];
        if (!GabeParseNPCWeapon(command, weapon, sizeof(weapon))) return;
        for (int row = 0; row < m_pNPCWeapons->GetItemCount(); ++row) {
            KeyValues* data = m_pNPCWeapons->GetItemUserData(m_pNPCWeapons->GetItemIDFromRow(row));
            if (data && !Q_stricmp(data->GetString("weapon", ""), weapon)) return;
        }
        KeyValues* data = new KeyValues("NPCWeapon", "weapon", weapon);
        m_pNPCWeapons->AddItem(!Q_stricmp(weapon, "0") ? "None (unarmed)" : name, data);
        data->deleteThis();
    }
    bool HasSpawnValue(const char* value) const {
        for (int i = 0; i < m_Entries.Count(); ++i)
            if (m_Entries[i].type == ENTRY_BUTTON && m_Entries[i].button &&
                !Q_stricmp(m_Entries[i].value, value)) return true;
        return false;
    }
    bool IsTools() const { return m_bTools; }
    bool IsLocalMenu() const { return !Q_stricmp(m_szSpawnType, "localmenu"); }

    bool CanDragTool(const SpawnEntry_t& e) const
    {
        // Only mode selection, not commands that immediately modify entities.
        return m_bTools && !IsLocalMenu() && e.type == ENTRY_BUTTON &&
            e.button && (!Q_strnicmp(e.value, "mtool_mode ", 11) ||
                !Q_strnicmp(e.value, "gabe_glow_color ", 16));
    }

    void CancelToolDrag()
    {
        if (!m_bToolDragging) return;
        m_bToolDragging = false;
        m_iDragLast = -1;
        input()->SetMouseCapture(0);
    }

    virtual void OnMouseReleased(MouseCode code)
    {
        if (code == MOUSE_LEFT && m_bToolDragging)
        {
            CancelToolDrag();
            return;
        }
        BaseClass::OnMouseReleased(code);
    }

    virtual void OnMouseCaptureLost()
    {
        m_bToolDragging = false;
        m_iDragLast = -1;
        BaseClass::OnMouseCaptureLost();
    }

    void UpdateToolDrag()
    {
        if (!m_bToolDragging) return;
        if (!gabe_tool_dragselect.GetBool() || !g_bSpawnMenuOpen ||
            !ipanel()->IsFullyVisible(GetVPanel()) ||
            !input()->IsMouseDown(MOUSE_LEFT))
        {
            CancelToolDrag();
            return;
        }
        for (int i = 0; i < m_Entries.Count(); ++i)
        {
            SpawnEntry_t& e = m_Entries[i];
            if (!CanDragTool(e) || !e.button->IsEnabled() ||
                !e.button->IsCursorOverEntry()) continue;
            if (i == m_iDragLast) return;
            m_iDragLast = i;
            e.button->BeginClickAnimation();
            char cmd[64];
            Q_snprintf(cmd, sizeof(cmd), "spawn_%d", i);
            OnCommand(cmd);
            return;
        }
    }

    virtual void PaintBackground()
    {
        surface()->DrawSetColor(48, 48, 48, 245); surface()->DrawFilledRect(0, 0, GetWide(), GetTall());
        if (!m_bTools && !m_bWeaponList && !m_bNPCGrid)
        {
            bool groups = false;
            for (int i = 0; i < m_Entries.Count(); ++i) if (m_Entries[i].type == ENTRY_LABEL && m_Entries[i].button) { groups = true; break; }
            if (groups)
            {
                int y = MIN(240, GetTall() * 30 / 100);
                surface()->DrawSetColor(112, 112, 112, 255);
                surface()->DrawFilledRect(2, 2, GetWide() - 2, 19);
                surface()->DrawFilledRect(0, y, GetWide(), y + 5);
                surface()->DrawSetColor(28, 28, 28, 255);
                surface()->DrawOutlinedRect(2, 19, GetWide() - 2, y);
            }
        }
        surface()->DrawSetColor(145, 145, 145, 255); surface()->DrawOutlinedRect(0, 0, GetWide(), GetTall());
    }
    void AddItem(const char* name, const char* value, const char* spawnType = NULL, const char* previewModel = NULL, const char* author = NULL)
    {
        if (!name || !*name || !value) return;
        if (m_bNPCGrid && GabeNPCWeaponEntry(value)) { AddNPCWeapon(name, value, spawnType ? spawnType : m_szSpawnType); return; }
        if (m_bTools && !IsLocalMenu() && !Q_stricmp(value, "mtool_mode constraint"))
        {
            const char* labels[] = { "Ball Socket","Weld","Rope","Slider","Axis" };
            const char* commands[] = { "mtool_mode ballsocket","mtool_mode weld","mtool_mode rope","mtool_mode slider","mtool_mode hinge" };
            for (int i = 0; i < 5; ++i) AddItem(labels[i], commands[i], spawnType);
            return;
        }

        SpawnEntry_t e = {}; Q_strncpy(e.name, name, sizeof(e.name)); Q_strncpy(e.value, value, sizeof(e.value));
        Q_strncpy(e.spawnType, spawnType ? spawnType : m_szSpawnType, sizeof(e.spawnType));
        int i = m_Entries.Count(); char id[64], cmd[64]; Q_snprintf(id, sizeof(id), "item_%d", i);
        e.group = -1;
        for (int j = i - 1; j >= 0; --j) if (m_Entries[j].type == ENTRY_LABEL && (m_Entries[j].button || m_Entries[j].label)) { e.group = j; break; }
        if (name[0] == '~')
        {
            e.type = ENTRY_LABEL; Q_snprintf(cmd, sizeof(cmd), "group_%d", i);
            if (m_bTools || m_bNPCGrid)
                e.label = new CSpawnToolHeading(m_bNPCGrid ? (Panel*)m_pNPCViewport : this, id, name + 1);
            else
            {
                e.button = new CSpawnFlatButton(this, id, name + 1, this, cmd);
                if (m_iGroup < 0) m_iGroup = i;
            }
        }
        else
        {
            e.type = ENTRY_BUTTON; Q_snprintf(cmd, sizeof(cmd), "spawn_%d", i);
            e.button = new CSpawnFlatButton(m_bNPCGrid ? (Panel*)m_pNPCViewport : this, id, name, this, cmd);
            if (CanDragTool(e))
            {
                Q_snprintf(cmd, sizeof(cmd), "dragtool_%d", i);
                e.button->SetSpawnCommand(cmd);
            }
            if (m_bWeaponList)
            {
                const bool custom = !Q_stricmp(value, "weapon_eattach") ||
                    !Q_stricmp(value, "weapon_stickylauncher") ||
                    !Q_stricmp(value, "weapon_lasergun");
                e.button->SetWeaponAuthor(author ? author : (custom ? "PmbrugGaming" : "Valve"));
            }
            else if (m_bNPCGrid) e.button->SetNPCIcon(name, value);
            else if (!m_bTools) e.button->SetTile(previewModel ? previewModel : value);
        }
        m_Entries.AddToTail(e); InvalidateLayout();
    }
    virtual void OnCommand(const char* cmd)
    {
        if (!Q_stricmp(cmd, "search_clear")) { SetSearchText(""); return; }
        if (!Q_stricmp(cmd, "search_edit"))
        {
            if (m_bPropSearch && !g_bPropSearchPopupOpen && engine->IsInGame())
            {
                VPANEL root = enginevgui->GetPanel(PANEL_INGAMESCREENS);
                if (root)
                {
                    engine->ClientCmd_Unrestricted("gabe_forceclosespmenu\n");
                    new CGabePropSearchDialog(root, m_szSearchTab, m_szSearch);
                }
            }
            return;
        }
        if (!Q_strnicmp(cmd, "dragtool_", 9))
        {
            const int i = atoi(cmd + 9);
            if (i < 0 || i >= m_Entries.Count() || !CanDragTool(m_Entries[i])) return;
            CancelToolDrag();
            if (gabe_tool_dragselect.GetBool() && input()->IsMouseDown(MOUSE_LEFT))
            {
                m_bToolDragging = true;
                m_iDragLast = i;
                input()->SetMouseCapture(GetVPanel());
            }
            char select[64];
            Q_snprintf(select, sizeof(select), "spawn_%d", i);
            OnCommand(select);
            return;
        }
        if (!Q_strnicmp(cmd, "wheel_", 6)) { OnMouseWheeled(atoi(cmd + 6)); return; }
        if (!Q_strnicmp(cmd, "group_", 6))
        {
            if (m_bTools) return;
            int group = atoi(cmd + 6);
            if (group < 0 || group >= m_Entries.Count() || m_Entries[group].type != ENTRY_LABEL) return;
            m_iGroup = (m_iGroup == group && !m_szSearch[0]) ? -1 : group;
            SetSearchText(""); return;
        }
        if (!Q_stricmp(cmd, "catprev")) { m_iCategoryScroll = MAX(0, m_iCategoryScroll - 1); InvalidateLayout(true); return; }
        if (!Q_stricmp(cmd, "catnext")) { ++m_iCategoryScroll; InvalidateLayout(true); return; }
        if (!Q_stricmp(cmd, "prev")) { m_iScroll = MAX(0, m_iScroll - 1); InvalidateLayout(true); return; }
        if (!Q_stricmp(cmd, "next")) { ++m_iScroll; InvalidateLayout(true); return; }
        if (!Q_strnicmp(cmd, "spawn_", 6))
        {
            int index = atoi(cmd + 6);
            if (index >= 0 && index < m_Entries.Count() &&
                m_Entries[index].type == ENTRY_BUTTON && m_Entries[index].button)
            {
                char normalized[256];
                Q_strncpy(normalized, m_Entries[index].value, sizeof(normalized));
                for (char* c = normalized; *c; ++c) if (*c == '\\') *c = '/';
                const char* value = normalized;
                const char* spawnType = m_Entries[index].spawnType;
                // Only a safe, single quoted argument is accepted.
                // Server MUST independently validate type/value/permissions.
                if (strchr(value, '"') || strchr(value, '\\') ||
                    strchr(value, '\n') || strchr(value, '\r') ||
                    strchr(value, ';') || strchr(spawnType, '"') ||
                    strchr(spawnType, ';')) return;
                if (IsLocalMenu())
                {
                    char localCommand[300];
                    Q_snprintf(localCommand, sizeof(localCommand), "%s\n", value);
                    if (RunSpawnMenuUtility(value)) {}
                    else if (!Q_stricmp(value, "gabe_spawnmenu_pp_reset"))
                        SpawnMenuResetPostProcess();
                    else if (!Q_strnicmp(value, "gabe_pp_extra ", 14))
                    {
                        const char* arg = value + 14;
                        const char* amount = strchr(arg, ' ');
                        if (amount) ApplyExtraPP(atoi(arg), (float)atof(amount + 1));
                    }
                    else if (!Q_strnicmp(value, "gabe_spawnmenu_pp ", 18))
                    {
                        const char* arg = value + 18;
                        const char* amount = strchr(arg, ' ');
                        if (amount) ApplySpawnMenuPP(atoi(arg), (float)atof(amount + 1));
                    }
                    else engine->ClientCmd_Unrestricted(localCommand);
                    surface()->PlaySound("ui/buttonclickrelease.wav");
                    return;
                }
                if (!Q_stricmp(spawnType, "sent") || !Q_stricmp(spawnType, "swep") || !Q_stricmp(spawnType, "nextbot"))
                {
                    char sentCommand[300];
                    Q_snprintf(sentCommand, sizeof(sentCommand), "%s \"%s\"", !Q_stricmp(spawnType, "nextbot") ? "gabe_nextbot_spawn" : !Q_stricmp(spawnType, "swep") ? "gabe_swep_spawn" : "gabe_sent_spawn", value);
                    if (engine->IsInGame()) engine->ServerCmd(sentCommand, true);
                    surface()->PlaySound("ui/buttonclickrelease.wav");
                    return;
                }
                if (m_bTools && !IsLocalMenu() && !Q_strnicmp(value, "mtool_mode ", 11))
                {
                    const char* key = value + 11;
                    // Registry keys and constraint aliases contain no whitespace.
                    if (!*key || strpbrk(key, " \t\r\n\";\\")) return;
                    char select[128]; Q_snprintf(select, sizeof(select), "gabe_mtool_mode %s", key);
                    if (engine->IsInGame()) engine->ServerCmd(select, true);
                    surface()->PlaySound("ui/buttonclickrelease.wav");
                    m_iLastSelectedIndex = index; InvalidateLayout(true);
                    if (GetParent()) GetParent()->OnCommand("toolpick");
                    return;
                }
                char npcCommand[384];
                if (m_bNPCGrid && GabeBuildNPCSpawnCommand(value, GetNPCWeaponChoice(), npcCommand, sizeof(npcCommand)))
                {
                    value = npcCommand;
                    spawnType = "command";
                }
                char command[512];
                Q_snprintf(command, sizeof(command), "gabe_spawn %s \"%s\"\n", spawnType, value);
                if (gabe_spawnmenu_debug.GetBool())
                    Msg("GabeSpawnMenu: sending %s", command);
                engine->ClientCmd_Unrestricted(command);
                surface()->PlaySound("ui/buttonclickrelease.wav");
                if (m_bTools)
                {
                    m_iLastSelectedIndex = index;
                    InvalidateLayout(true);
                    if (GetParent())
                        GetParent()->OnCommand("toolpick");
                }
            }
            return;
        }
        BaseClass::OnCommand(cmd);
    }

    virtual void OnThink()
    {
        BaseClass::OnThink();
        bool changed = false;
        if (m_pCategoryScrollBar->IsVisible() && m_pCategoryScrollBar->GetValue() != m_iCategoryScroll)
        {
            m_iCategoryScroll = m_pCategoryScrollBar->GetValue();
            changed = true;
        }
        if (m_pItemScrollBar->IsVisible() && m_pItemScrollBar->GetValue() != m_iScroll)
        {
            m_iScroll = m_pItemScrollBar->GetValue();
            changed = true;
        }
        if (changed) InvalidateLayout(true);
        UpdateToolDrag();
    }
    virtual void OnMouseWheeled(int delta)
    {
        if (m_bNPCGrid) { m_iScroll = MAX(0, m_iScroll - delta * 48); InvalidateLayout(true); return; }
        int x, y; input()->GetCursorPos(x, y); ScreenToLocal(x, y);
        bool hasGroups = false;
        for (int i = 0; i < m_Entries.Count(); ++i) if (m_Entries[i].type == ENTRY_LABEL && m_Entries[i].button) { hasGroups = true; break; }
        if (!m_bTools && !m_bWeaponList && hasGroups && y < MIN(240, GetTall() * 30 / 100)) m_iCategoryScroll = MAX(0, m_iCategoryScroll - delta);
        else m_iScroll = MAX(0, m_iScroll - delta);
        InvalidateLayout(true);
    }
    int LayoutSearchRow(int w, int top)
    {
        if (!m_bPropSearch) return top;
        const bool compact = w < 240;
        m_pSearchLabel->SetVisible(!compact);
        m_pSearchLabel->SetBounds(5, top, 55, 22);
        const int x = compact ? 4 : 61;
        m_pSearch->SetBounds(x, top, MAX(1, w - x - 33), 22);
        m_pSearchClear->SetBounds(w - 29, top, 24, 22);
        return top + 27;
    }
    virtual void PerformLayout()
    {
        BaseClass::PerformLayout();
        int w = GetWide(), h = GetTall(); if (w < 20 || h < 40)return;
        if (m_bNPCGrid) { LayoutNPCGrid(w, h); return; }
        int categoryH = (m_bTools || m_bWeaponList) ? 0 : MIN(240, h * 30 / 100);
        int toolW = w;
        int groups = 0, actualGroups = 0;
        for (int k = 0; k < m_Entries.Count(); ++k) if (m_Entries[k].type == ENTRY_LABEL && m_Entries[k].button)++actualGroups;
        const bool categoryTable = !m_bTools && !m_bWeaponList && actualGroups > 0;
        const int categoryRows = MAX(1, (categoryH - 22) / 15);
        const int categoryWidth = MAX(1, w - (actualGroups > categoryRows ? 22 : 6));
        m_pCategoryName->SetVisible(categoryTable);
        m_pCategoryCount->SetVisible(categoryTable);
        m_pCategoryName->SetFgColor(Color(255, 255, 255, 255));
        m_pCategoryCount->SetFgColor(Color(255, 255, 255, 255));
        m_pCategoryName->SetBounds(3, 2, MAX(1, categoryWidth - 52), 17);
        m_pCategoryCount->SetBounds(MAX(3, categoryWidth - 49), 2, 49, 17);
        m_iCategoryScroll = clamp(m_iCategoryScroll, 0, MAX(0, actualGroups - categoryRows));
        LayoutSpawnScrollBar(m_pCategoryScrollBar,
            categoryTable ? actualGroups : 0, categoryRows,
            m_iCategoryScroll, w - 18, 19, categoryH - 20);
        for (int i = 0; i < m_Entries.Count(); ++i)
        {
            SpawnEntry_t& e = m_Entries[i];
            if (e.label) e.label->SetVisible(false);
            if (!e.button) continue;
            e.button->SetVisible(false);
            if (e.type == ENTRY_LABEL && !m_bTools && !m_bWeaponList)
            {
                int count = 0; for (int j = 0; j < m_Entries.Count(); ++j) if (m_Entries[j].type == ENTRY_BUTTON && m_Entries[j].button && m_Entries[j].group == i)++count;
                e.button->SetText(e.name + 1);
                e.button->SetListStyle(groups, true);
                e.button->SetCategoryCount(count);
                int row = groups++ - m_iCategoryScroll;
                e.button->SetSelected(!m_szSearch[0] && m_iGroup == i);
                if (row >= 0 && row < categoryRows)
                {
                    e.button->SetBounds(3, 19 + row * 15, categoryWidth, 15);
                    e.button->SetVisible(true);
                }
            }
        }
        int top = (!m_bTools && groups) ? categoryH + 7 : 3;
        top = LayoutSearchRow(w, top);
        if (m_bWeaponList)
        {
            int split = (w - 8) * 65 / 100;
            m_pWeaponName->SetBounds(9, top, MAX(1, split - 5), 22);
            m_pWeaponAuthor->SetBounds(10 + split, top, MAX(1, w - split - 14), 22);
            m_pWeaponName->SetFgColor(Color(255, 255, 255, 255));
            m_pWeaponAuthor->SetFgColor(Color(255, 255, 255, 255));
            top += 25;
        }
        int cellW = (m_bTools || m_bWeaponList) ? toolW - 6 : MAX(40, m_iButtonWide);
        int cellH = m_bTools ? 16 : m_bWeaponList ? 20 : MAX(40, m_iButtonTall);
        int gap = m_bTools ? 0 : m_bWeaponList ? 1 : MAX(1, m_iColumnSpacing), cols = MAX(1, (toolW - 6 + gap) / (cellW + gap));
        if (m_bTools || m_bWeaponList) cols = 1;
        int rows = MAX(1, (h - top - 28) / (cellH + gap)); int count = 0;
        for (int i = 0; i < m_Entries.Count(); ++i) if (Matches(m_Entries[i])) ++count;
        // Reserve a gutter only when the content overflows.
        if ((count + cols - 1) / cols > rows)
        {
            toolW = MAX(1, w - 19);
            cellW = (m_bTools || m_bWeaponList) ? MAX(1, toolW - 6) : MIN(cellW, MAX(1, toolW - 6));
            cols = (m_bTools || m_bWeaponList) ? 1 : MAX(1, (toolW - 6 + gap) / (cellW + gap));
        }
        LayoutSpawnScrollBar(m_pItemScrollBar, (count + cols - 1) / cols,
            rows, m_iScroll, w - 18, top, h - top - 27);
        m_pPrev->SetVisible(m_pItemScrollBar->IsVisible());
        m_pNext->SetVisible(m_pItemScrollBar->IsVisible());
        int n = 0;
        for (int i = 0; i < m_Entries.Count(); ++i)
        {
            SpawnEntry_t& e = m_Entries[i]; if (!Matches(e))continue;
            int pos = n++ - m_iScroll * cols; if (pos < 0 || pos >= rows * cols)continue;
            int y = top + (pos / cols) * (cellH + gap);
            if (e.label)
            {
                e.label->SetBounds(3, y, cellW, cellH);
                e.label->SetVisible(true);
            }
            else if (e.button)
            {
                if (m_bTools) e.button->SetSelected(i == m_iLastSelectedIndex);
                if (m_bTools || m_bWeaponList) e.button->SetListStyle(n);
                int inset = 0;
                e.button->SetBounds(3 + (pos % cols) * (cellW + gap) + inset,
                    y, MAX(1, cellW - inset), cellH);
                e.button->SetVisible(true);
            }
        }
        m_pPrev->SetBounds(4, h - 23, 24, 19); m_pNext->SetBounds(toolW - 28, h - 23, 24, 19);
        m_pPage->SetBounds(32, h - 23, MAX(1, toolW - 64), 19);
        int itemCount = count;
        if (m_bTools)
            for (int i = 0; i < m_Entries.Count(); ++i)
                if (m_Entries[i].type == ENTRY_LABEL && Matches(m_Entries[i])) --itemCount;
        char text[80];
        Q_snprintf(text, sizeof(text), m_szSearch[0] ? "%d matches" : "%d items", itemCount);
        m_pPage->SetVisible(true); m_pPage->SetText(text);
    }
    void LayoutNPCGrid(int w, int h)
    {
        m_pCategoryName->SetVisible(false); m_pCategoryCount->SetVisible(false);
        m_pCategoryScrollBar->SetVisible(false);
        m_pPrev->SetVisible(false); m_pNext->SetVisible(false); m_pPage->SetVisible(true);
        const int cell = MIN(MAX(80, m_iButtonWide), MAX(1, w - 24)), tall = MAX(80, m_iButtonTall), gap = 3;
        const int cols = MAX(1, (w - 24 + gap) / (cell + gap));
        CUtlVector<int> positions;
        const int header = LayoutSearchRow(w, 32);
        const int bottom = MAX(header + 1, h - 25);
        const int viewportHeight = MAX(1, bottom - header);
        m_pNPCViewport->SetBounds(0, header, MAX(1, w - 20), viewportHeight);
        m_pNPCWeaponLabel->SetBounds(4, 4, 95, 22);
        m_pNPCWeapons->SetBounds(100, 4, MAX(1, w - 105), 22);
        int itemCount = 0;
        int y = 3, col = 0;
        for (int i = 0; i < m_Entries.Count(); ++i)
        {
            SpawnEntry_t& e = m_Entries[i];
            if (e.button) e.button->SetVisible(false);
            if (e.label) e.label->SetVisible(false);
            positions.AddToTail(-1);
            if (e.type == ENTRY_LABEL)
            {
                bool any = false;
                for (int j = i + 1; j < m_Entries.Count() && m_Entries[j].type != ENTRY_LABEL; ++j)
                    if (Matches(m_Entries[j])) { any = true; break; }
                if (!any) continue;
                if (col) { y += tall + gap; col = 0; }
                positions[i] = y; y += 22;
            }
            else if (Matches(e))
            {
                ++itemCount;
                positions[i] = y;
                e.button->SetBounds(3 + col * (cell + gap), y, cell, tall);
                if (++col == cols) { col = 0; y += tall + gap; }
            }
        }
        if (col) y += tall + gap;
        LayoutSpawnScrollBar(m_pItemScrollBar, y + 3, viewportHeight, m_iScroll,
            w - 18, header, viewportHeight);
        m_pPage->SetBounds(5, h - 23, MAX(1, w - 10), 19);
        char countText[80]; Q_snprintf(countText, sizeof(countText), m_szSearch[0] ? "%d NPC matches" : "%d NPCs", itemCount);
        m_pPage->SetText(countText);
        m_pItemScrollBar->SetButtonPressedScrollValue(24);
        for (int i = 0; i < m_Entries.Count(); ++i)
        {
            if (positions[i] < 0) continue;
            SpawnEntry_t& e = m_Entries[i]; int py = positions[i] - m_iScroll;
            if (e.label) { e.label->SetBounds(3, py, MAX(1, w - 24), 20); e.label->SetVisible(py + 20 > 0 && py < viewportHeight); }
            else if (e.button) { int bx, by; e.button->GetPos(bx, by); e.button->SetPos(bx, py); e.button->SetVisible(py + tall > 0 && py < viewportHeight); }
        }
    }
    bool Matches(const SpawnEntry_t& e) const
    {
        if (e.type == ENTRY_LABEL) return m_bTools && e.label && !m_szSearch[0];
        if (!e.button) return false;
        if (m_szSearch[0])return Q_stristr(e.name, m_szSearch) || Q_stristr(e.value, m_szSearch);
        return m_bNPCGrid || m_bTools || m_bWeaponList || m_iGroup < 0 || e.group == m_iGroup;
    }
    bool GetLastSelected(char* outName, int outNameSize, char* outValue, int outValueSize) const
    {
        if (m_iLastSelectedIndex < 0 || m_iLastSelectedIndex >= m_Entries.Count())
            return false;
        const SpawnEntry_t& e = m_Entries[m_iLastSelectedIndex];
        if (e.type != ENTRY_BUTTON)
            return false;
        if (outName && outNameSize > 0) Q_strncpy(outName, e.name, outNameSize);
        if (outValue && outValueSize > 0) Q_strncpy(outValue, e.value, outValueSize);
        return true;
    }
    void ApplyFilter() { InvalidateLayout(true); }
    void SetSearchText(const char* s) {
        Q_strncpy(m_szSearch, s ? s : "", sizeof(m_szSearch));
        if (m_bPropSearch) {
            char label[300];
            Q_snprintf(label, sizeof(label), "%s", m_szSearch[0] ? m_szSearch : "Search all categories...");
            m_pSearch->SetText(label);
            m_pSearchClear->SetEnabled(m_szSearch[0] != 0);
        }
        m_iScroll = 0; m_pItemScrollBar->SetValue(0); ApplyFilter();
    }
    void SetButtonSize(int w, int h) { m_iButtonWide = MAX(40, w); m_iButtonTall = MAX(40, h); InvalidateLayout(); }
    void SetColumnSpacing(int n) { m_iColumnSpacing = MAX(1, n); InvalidateLayout(); }
    bool RemoveItem(const char* name) { for (int i = 0; i < m_Entries.Count(); ++i)if (m_Entries[i].type == ENTRY_BUTTON && m_Entries[i].button && !Q_stricmp(m_Entries[i].name, name)) { m_Entries[i].button->SetVisible(false); m_Entries[i].button->MarkForDeletion(); m_Entries[i].button = NULL; InvalidateLayout(); return true; }return false; }
    void ClearItems()
    {
        CancelToolDrag();
        for (int i = 0; i < m_Entries.Count(); ++i)
        {
            if (m_Entries[i].button) { m_Entries[i].button->SetVisible(false); m_Entries[i].button->MarkForDeletion(); }
            if (m_Entries[i].label) { m_Entries[i].label->SetVisible(false); m_Entries[i].label->MarkForDeletion(); }
        }
        m_Entries.RemoveAll(); m_iLastSelectedIndex = -1; m_iGroup = -1; m_iScroll = 0; m_iCategoryScroll = 0; InvalidateLayout(true);
    }
    const char* GetSpawnType() const { return m_szSpawnType; }
private:
    CUtlVector<SpawnEntry_t> m_Entries;
    char m_szSpawnType[32], m_szSearch[256], m_szSearchTab[64];
    int m_iButtonWide, m_iButtonTall, m_iColumnSpacing, m_iGroup, m_iScroll, m_iCategoryScroll;
    bool m_bTools, m_bNPCGrid, m_bPropSearch;
    CSpawnFlatButton* m_pSearch;
    CSpawnFlatButton* m_pSearchClear;
    Label* m_pSearchLabel;
    CSpawnNPCViewport* m_pNPCViewport;
    ComboBox* m_pNPCWeapons;
    Label* m_pNPCWeaponLabel;
    bool m_bToolDragging;
    int m_iDragLast;
    bool m_bWeaponList;
    int m_iLastSelectedIndex;
    Label* m_pWeaponName;
    Label* m_pWeaponAuthor;
    CSpawnFlatButton* m_pPrev, * m_pNext;
    ScrollBar* m_pCategoryScrollBar;
    ScrollBar* m_pItemScrollBar;
    Label* m_pPage;
    Label* m_pCategoryName;
    Label* m_pCategoryCount;
};

// Shared model/classname tooltip. Metadata is read once per hover, not per frame.
// The file key is a classname (or a safe display name as a fallback).
static bool SpawnTooltipSafeName(const char* name)
{
    if (!name || !*name || Q_strlen(name) >= 128) return false;
    for (const char* p = name; *p; ++p)
    {
        const char c = *p;
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
            (c >= '0' && c <= '9') || c == '_' || c == '-' || c == ' ')) return false;
    }
    return true;
}

static bool SpawnTooltipClassname(const SpawnEntry_t& e, char* out, int size)
{
    const char* value = e.value;
    if (!Q_stricmp(e.spawnType, "sent") || !Q_stricmp(e.spawnType, "swep"))
    {
        int len = Q_strlen(value);
        if (len <= 4 || len - 4 >= size || Q_stricmp(value + len - 4, ".txt")) return false;
        Q_memcpy(out, value, len - 4); out[len - 4] = 0;
        return SpawnTooltipSafeName(out);
    }
    if (!Q_strnicmp(value, "npc_create ", 11)) value += 11;
    else if (!Q_strnicmp(value, "ent_create ", 11)) value += 11;
    while (*value == ' ' || *value == '\t') ++value;
    int len = 0;
    while (value[len] && value[len] != ' ' && value[len] != '\t') ++len;
    if (len <= 0 || len >= size) return false;
    Q_memcpy(out, value, len); out[len] = 0;
    return SpawnTooltipSafeName(out);
}

class CSpawnModelTooltip : public Panel
{
    DECLARE_CLASS_SIMPLE(CSpawnModelTooltip, Panel);
public:
    CSpawnModelTooltip(Panel* parent) : BaseClass(parent, "SpawnModelTooltip")
    {
        m_szKey[0] = m_szEntryName[0] = 0;
        m_hFont = m_hTitleFont = INVALID_FONT;
        SetMouseInputEnabled(false);
        SetKeyBoardInputEnabled(false);
        SetPaintBackgroundEnabled(true);
        SetPaintBorderEnabled(false);
        SetZPos(1000);
        SetVisible(false);
    }
    virtual void ApplySchemeSettings(IScheme* scheme)
    {
        BaseClass::ApplySchemeSettings(scheme);
        m_hFont = SpawnMenuFont(scheme, "Default", "DefaultSmall");
        m_hTitleFont = SpawnMenuFont(scheme, "DefaultBold", "Default");
        SetPaintBackgroundEnabled(true);
        SetPaintBorderEnabled(false);
    }
    virtual void PaintBackground()
    {
        surface()->DrawSetColor(0, 0, 0, 100);
        surface()->DrawFilledRect(2, 2, GetWide(), GetTall());
        surface()->DrawSetColor(255, 245, 166, 255);
        surface()->DrawFilledRect(0, 0, GetWide() - 2, GetTall() - 2);
        surface()->DrawSetColor(125, 112, 62, 255);
        surface()->DrawOutlinedRect(0, 0, GetWide() - 2, GetTall() - 2);
    }
    virtual void Paint()
    {
        int y = 6;
        for (int i = 0; i < m_Lines.Count(); ++i)
        {
            const Line& line = m_Lines[i];
            HFont font = line.title ? m_hTitleFont : m_hFont;
            if (font == INVALID_FONT) continue;
            surface()->DrawSetTextFont(font);
            surface()->DrawSetTextColor(35, 32, 18, 255);
            surface()->DrawSetTextPos(8, y);
            surface()->DrawPrintText(line.text, wcslen(line.text));
            y += surface()->GetFontTall(font) + 3;
        }
    }
    void UpdateEntry(const SpawnEntry_t* entry, bool metadata)
    {
        if (!entry || !GetParent() || m_hFont == INVALID_FONT || m_hTitleFont == INVALID_FONT)
        {
            HideTooltip(); return;
        }
        const bool sent = !Q_stricmp(entry->spawnType, "sent");
        const bool swep = !Q_stricmp(entry->spawnType, "swep");
        const char* model = sent ? NULL : entry->button->GetHoveredModelPath();
        char key[256];
        if (model) Q_strncpy(key, model, sizeof(key));
        else if (!metadata || !SpawnTooltipClassname(*entry, key, sizeof(key)))
        {
            HideTooltip(); return;
        }
        if (Q_stricmp(m_szKey, key) || Q_stricmp(m_szEntryName, entry->name))
        {
            Q_strncpy(m_szKey, key, sizeof(m_szKey));
            Q_strncpy(m_szEntryName, entry->name, sizeof(m_szEntryName));
            m_Fields.RemoveAll();
            if (model) AddField(model, true);
            else
            {
                KeyValues* kv = new KeyValues("Tooltip");
                char file[256];
                Q_snprintf(file, sizeof(file), "settings/tooltips/%s.txt", key);
                bool loaded = kv->LoadFromFile(filesystem, file, "MOD");
                if ((sent || swep) && !loaded)
                {
                    Q_snprintf(file, sizeof(file), swep ? "settings/sweps/%s.txt" : "settings/sents/%s.txt", key);
                    kv->deleteThis(); kv = new KeyValues(swep ? "ScriptedWeapon" : "ScriptedEntity");
                    loaded = kv->LoadFromFile(filesystem, file, "MOD");
                }
                // Display-name files can override shared class metadata for NPC variants.
                if (SpawnTooltipSafeName(entry->name) && Q_stricmp(entry->name, key))
                {
                    KeyValues* variant = new KeyValues("Tooltip");
                    Q_snprintf(file, sizeof(file), "settings/tooltips/%s.txt", entry->name);
                    if (variant->LoadFromFile(filesystem, file, "MOD"))
                    {
                        kv->deleteThis(); kv = variant; loaded = true;
                    }
                    else variant->deleteThis();
                }
                AddField(loaded ? kv->GetString("name", entry->name) : entry->name, true);
                char author[512];
                Q_snprintf(author, sizeof(author), "Author: %s", loaded ? kv->GetString("author", "Unknown") : "Unknown");
                AddField(author, false);
                AddField(loaded ? kv->GetString("description", "No description available.") : "No description available.", false);
                kv->deleteThis();
            }
        }
        int maxW = MIN(460, GetParent()->GetWide() - 12);
        int maxH = GetParent()->GetTall() - 12;
        if (maxW < 40 || maxH < 30) { HideTooltip(); return; }
        m_Lines.RemoveAll();
        int contentW = 0, contentH = 0;
        for (int i = 0; i < m_Fields.Count(); ++i)
        {
            const Field& field = m_Fields[i];
            HFont font = field.title ? m_hTitleFont : m_hFont;
            int rowH = surface()->GetFontTall(font) + 3;
            const wchar_t* p = field.text;
            while (*p && contentH + rowH + 14 <= maxH)
            {
                Line line = {}; line.title = field.title;
                int count = 0, width = 0, lastSpace = -1;
                while (p[count] && p[count] != L'\n' && count < ARRAYSIZE(line.text) - 1)
                {
                    int a, b, c; surface()->GetCharABCwide(font, p[count], a, b, c);
                    int next = MAX(1, a + b + c);
                    if (count && width + next > maxW - 20) break;
                    if (p[count] == L' ') lastSpace = count;
                    width += next; ++count;
                }
                if (p[count] && p[count] != L'\n' && lastSpace > 0) count = lastSpace;
                for (int j = 0; j < count; ++j) line.text[j] = p[j];
                line.text[count] = 0;
                p += count;
                if (*p == L'\n') ++p;
                else while (*p == L' ') ++p;
                int tw, th; surface()->GetTextSize(font, line.text, tw, th);
                contentW = MAX(contentW, tw); contentH += rowH;
                m_Lines.AddToTail(line);
            }
        }
        int w = MIN(maxW, MAX(40, contentW + 20));
        int h = MIN(maxH, MAX(24, contentH + 12));
        int x, y; input()->GetCursorPos(x, y); GetParent()->ScreenToLocal(x, y);
        int tx = clamp(x - w / 2, 4, MAX(4, GetParent()->GetWide() - w - 4));
        int ty = y - h - 12; if (ty < 4) ty = y + 18;
        ty = clamp(ty, 4, MAX(4, GetParent()->GetTall() - h - 4));
        SetBounds(tx, ty, w, h); SetVisible(true); MoveToFront(); Repaint();
    }
private:
    struct Field { wchar_t text[1024]; bool title; };
    struct Line { wchar_t text[256]; bool title; };
    void AddField(const char* text, bool title)
    {
        Field field = {}; field.title = title;
        V_UTF8ToUnicode(text ? text : "", field.text, sizeof(field.text));
        field.text[ARRAYSIZE(field.text) - 1] = 0;
        m_Fields.AddToTail(field);
    }
    void HideTooltip()
    {
        SetVisible(false); m_szKey[0] = m_szEntryName[0] = 0;
        m_Fields.RemoveAll(); m_Lines.RemoveAll();
    }
    char m_szKey[256], m_szEntryName[256];
    HFont m_hFont, m_hTitleFont;
    CUtlVector<Field> m_Fields;
    CUtlVector<Line> m_Lines;
};

static SpawnTabIcon_t SpawnMenuTabIconForName(const char* name)
{
    if (!name) return TABICON_NONE;
    if (!Q_stricmp(name, "Props")) return TABICON_PROPS;
    if (!Q_stricmp(name, "Browse")) return TABICON_PROPS;
    if (!Q_stricmp(name, "NPCs") || !Q_stricmp(name, "NextBots")) return TABICON_NPCS;
    if (!Q_stricmp(name, "Weapons")) return TABICON_WEAPONS;
    if (!Q_stricmp(name, "Vehicles")) return TABICON_VEHICLES;
    if (!Q_stricmp(name, "Entities")) return TABICON_ENTITIES;
    if (!Q_stricmp(name, "Tools")) return TABICON_TOOLS;
    if (!Q_stricmp(name, "Post Processing")) return TABICON_POSTPROCESS;
    if (!Q_stricmp(name, "Utilities")) return TABICON_UTILITIES;
    return TABICON_NONE;
}


static const char* const g_FaceChannels[] = {
    "right_puckerer",
    "left_puckerer",
    "right_corner_puller",
    "left_corner_puller",
    "left_upper_raiser",
    "right_upper_raiser",
    "right_cheek_raiser",
    "left_cheek_raiser",
    "right_funneler",
    "left_funneler",
    "left_corner_depressor",
    "right_corner_depressor",
    "right_mouth_drop",
    "left_mouth_drop",
    "jaw_drop",
    "chin_raiser",
    "jaw_clencher",
    "tightener",
    "smile",
    "lower_lip",
    "left_stretcher",
    "right_stretcher",
    "right_part",
    "left_part",
    "bite",
    "presser",
    "right_inner_raiser",
    "left_inner_raiser",
    "left_outer_raiser",
    "right_outer_raiser",
    "right_lowerer",
    "left_lowerer",
    "right_lid_raiser",
    "right_lid_droop",
    "right_lid_closer",
    "left_lid_raiser",
    "left_lid_droop",
    "left_lid_closer",
    "right_lid_tightener",
    "left_lid_tightener",
    "half_closed",
    "blink",
    "wrinkler",
    "dilator",
};
static const int GABE_FACE_COUNT = ARRAYSIZE(g_FaceChannels);
struct GabeExpression { const char* name; float values[GABE_FACE_COUNT]; };
static const GabeExpression g_GabeExpressions[] = {
    {"Mouth: Normal", {0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f}},
    {"Mouth: Sad", {0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0.0f, 1.0f, 0.0f, 1.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.5f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f}},
    {"Mouth: Grin", {0.0f, 0.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0.0f, 0.0f, 1.0f, 1.0f, 1.0f, 0.0f, 1.0f, 0.0f, 2.0f, 0.0f, 1.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f}},
    {"Mouth: Kiss", {1.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f}},
    {"Mouth: Open", {0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 1.0f, 0.0f, 0.0f, 0.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0.0f, 0.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f}},
    {"Mouth: Smirk", {0.0f, 0.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f}},
    {"Mouth: Suave", {0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 1.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.5f, 0.0f, 0.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f}},
    {"EyeBrows: Angry", {-99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, 0.0f, 0.0f, 1.0f, 1.0f, 1.0f, 1.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f}},
    {"EyeBrows: Sorry", {-99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, 1.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f}},
    {"EyeBrows: One up", {-99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, 0.0f, 1.0f, 1.0f, 0.0f, 0.0f, 0.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f}},
    {"EyeBrows: Normal", {-99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f}},
    {"Eyes: Open", {-99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, 0.0f, 0.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, -99.0f, -99.0f, -99.0f, -99.0f}},
    {"Eyes: Close", {-99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, 1.0f, 1.0f, 0.7f, 1.0f, 1.0f, 0.7f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f}},
    {"Eyes: Wink", {-99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, 0.5f, 0.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, 1.0f, 1.0f, 1.0f, 0.0f, 0.0f, 0.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f}},
};
class CGabeFaceEditor : public Panel
{
    DECLARE_CLASS_SIMPLE(CGabeFaceEditor, Panel);
    Slider* m_Sliders[GABE_FACE_COUNT];
    Label* m_Labels[GABE_FACE_COUNT];
    int m_Last[GABE_FACE_COUNT];
    ScrollBar* m_Scroll;
    Button* m_PresetButtons[ARRAYSIZE(g_GabeExpressions)];
    Button* m_Back, * m_Reset, * m_Random;
    Label* m_Help;
    int m_Offset;
    double m_NextSend;
    void SendWeights() {
        if (!engine->IsInGame() || Plat_FloatTime() < m_NextSend) return;
        char cmd[256] = "gabe_mtool_setting facebatch ";
        int offset = Q_strlen(cmd);
        for (int i = 0; i < GABE_FACE_COUNT; ++i) {
            int v = (clamp(m_Sliders[i]->GetValue(), -200, 200) + 200) / 2;
            static const char hex[] = "0123456789ABCDEF";
            cmd[offset++] = hex[v >> 4]; cmd[offset++] = hex[v & 15];
        }
        cmd[offset] = 0;
        engine->ServerCmd(cmd, true);
        for (int i = 0; i < GABE_FACE_COUNT; ++i) m_Last[i] = m_Sliders[i]->GetValue();
        m_NextSend = Plat_FloatTime() + 0.15;
        InvalidateLayout();
    }
public:
    CGabeFaceEditor(Panel* parent) :BaseClass(parent, "FaceEditor") {
        m_Offset = 0; m_NextSend = 0; SetPaintBackgroundEnabled(true);
        m_Help = new Label(this, "Help", "FACE POSER\nRight click a face, then hold Q.\nLeft click applies the current expression.");
        m_Help->SetWrap(true);
        for (int i = 0; i < ARRAYSIZE(g_GabeExpressions); ++i) {
            char command[32], name[32];
            Q_snprintf(command, sizeof(command), "facepreset_%d", i);
            Q_snprintf(name, sizeof(name), "FacePreset%d", i);
            m_PresetButtons[i] = new Button(this, name, g_GabeExpressions[i].name, this, command);
        }
        m_Reset = new Button(this, "Reset", "Reset", this, "reset");
        m_Random = new Button(this, "Random", "Randomize", this, "random");
        m_Back = new Button(this, "Back", "Back to spawnmenu", this, "back");
        m_Scroll = new ScrollBar(this, "FlexScroll", true);
        for (int i = 0; i < GABE_FACE_COUNT; ++i) {
            m_Labels[i] = new Label(this, "FlexLabel", g_FaceChannels[i]);
            m_Sliders[i] = new Slider(this, "FlexSlider"); m_Sliders[i]->SetRange(-200, 200); m_Sliders[i]->SetValue(0); m_Last[i] = 0;
        }
        SetVisible(false);
    }
    void OnCommand(const char* cmd) override {
        if (!Q_stricmp(cmd, "back")) { GetParent()->OnCommand("faceback"); return; }
        if (!Q_strnicmp(cmd, "facepreset_", 11)) {
            int i = atoi(cmd + 11); if (i < 0 || i >= ARRAYSIZE(g_GabeExpressions)) return;
            for (int j = 0; j < GABE_FACE_COUNT; ++j) if (g_GabeExpressions[i].values[j] != -99.0f) { m_Sliders[j]->SetValue(clamp((int)(g_GabeExpressions[i].values[j] * 100), -200, 200)); }
        }
        else if (!Q_stricmp(cmd, "reset")) {
            for (int i = 0; i < GABE_FACE_COUNT; ++i) m_Sliders[i]->SetValue(0);
        }
        else if (!Q_stricmp(cmd, "random")) {
            for (int i = 0; i < GABE_FACE_COUNT; ++i) { m_Sliders[i]->SetValue((!Q_stricmp(g_FaceChannels[i], "blink") || !Q_stricmp(g_FaceChannels[i], "half_closed")) ? 0 : (rand() % 101) * 2); }
        }
        else { BaseClass::OnCommand(cmd); return; }
        SendWeights(); InvalidateLayout();
    }
    void OnThink() override {
        BaseClass::OnThink(); if (!IsVisible()) return;
        if (m_Scroll->GetValue() != m_Offset) { m_Offset = m_Scroll->GetValue(); InvalidateLayout(true); }
        for (int i = 0; i < GABE_FACE_COUNT; ++i) if (m_Last[i] != m_Sliders[i]->GetValue()) { SendWeights(); break; }
    }
    void OnMouseWheeled(int delta) override { m_Offset = MAX(0, m_Offset - delta); InvalidateLayout(true); }
    void PerformLayout() override {
        BaseClass::PerformLayout(); int w = GetWide(), h = GetTall();
        m_Help->SetBounds(8, 5, w - 16, 60);
        const int bw = (w - 24) / 2;
        for (int i = 0; i < ARRAYSIZE(g_GabeExpressions); ++i)
            m_PresetButtons[i]->SetBounds(8 + (i % 2) * (bw + 8), 70 + (i / 2) * 24, bw, 22);
        m_Reset->SetBounds(8, 242, bw, 24); m_Random->SetBounds(16 + bw, 242, bw, 24);
        m_Back->SetBounds(8, h - 32, w - 16, 24);
        int rows = MAX(1, (h - 312) / 36); LayoutSpawnScrollBar(m_Scroll, GABE_FACE_COUNT, rows, m_Offset, w - 18, 272, MAX(1, h - 310));
        for (int i = 0; i < GABE_FACE_COUNT; ++i) { int r = i - m_Offset; bool visible = r >= 0 && r < rows; m_Labels[i]->SetVisible(visible); m_Sliders[i]->SetVisible(visible); if (!visible) continue; int y = 272 + r * 36; char label[96]; Q_snprintf(label, sizeof(label), "%s  %.2f", g_FaceChannels[i], m_Sliders[i]->GetValue() / 100.0f); m_Labels[i]->SetText(label); m_Labels[i]->SetBounds(8, y, w - 32, 16); m_Sliders[i]->SetBounds(8, y + 16, w - 32, 20); }
    }
};


class CGabeBoneEditor : public Panel
{
    DECLARE_CLASS_SIMPLE(CGabeBoneEditor, Panel);
    CHandle<C_BaseAnimating> m_Target;
    int m_Bone, m_Last[9];
    double m_Next;
    Slider* m_Slider[9]; Label* m_Label[9]; Label* m_Status;
    Button* m_Select, * m_Prev, * m_NextBone, * m_Reset, * m_All, * m_Back;
    void LoadBone() {
        C_BaseAnimating* a = m_Target.Get();
        CStudioHdr* hdr = a ? a->GetModelPtr() : NULL;
        if (!hdr || hdr->numbones() <= 0) { m_Status->SetText("No model selected"); return; }
        m_Bone = clamp(m_Bone, 0, hdr->numbones() - 1);
        char name[256]; Q_snprintf(name, sizeof(name), "Bone %d / %d: %s", m_Bone + 1, hdr->numbones(), hdr->pBone(m_Bone)->pszName()); m_Status->SetText(name);
        for (int i = 0; i < 9; ++i) { int v = i >= 6 ? 100 : 0; for (int j = 0; j < 160; j += 10) if (a->m_GabeBonePose[j] == m_Bone + 1) { v = int(a->m_GabeBonePose[j + i + 1] * (i >= 6 ? 100 : 1)); break; } m_Slider[i]->SetValue(v); m_Last[i] = v; }
        InvalidateLayout();
    }
    void Send() {
        if (!m_Target.Get() || Plat_FloatTime() < m_Next) return;
        char cmd[256]; Q_snprintf(cmd, sizeof(cmd), "gabe_bone_edit %d %d %d %d %d %d %d %d %.2f %.2f %.2f", m_Target->entindex(), m_Bone, m_Slider[0]->GetValue(), m_Slider[1]->GetValue(), m_Slider[2]->GetValue(), m_Slider[3]->GetValue(), m_Slider[4]->GetValue(), m_Slider[5]->GetValue(), m_Slider[6]->GetValue() / 100.0f, m_Slider[7]->GetValue() / 100.0f, m_Slider[8]->GetValue() / 100.0f);
        engine->ServerCmd(cmd, true); for (int i = 0; i < 9; ++i)m_Last[i] = m_Slider[i]->GetValue(); m_Next = Plat_FloatTime() + 0.15; InvalidateLayout();
    }
public:
    CGabeBoneEditor(Panel* p) :BaseClass(p, "BoneEditor"), m_Bone(0), m_Next(0) {
        m_Status = new Label(this, "BoneStatus", "Aim at a model, then select"); m_Status->SetWrap(true);
        m_Select = new Button(this, "Select", "Select aimed model", this, "select"); m_Prev = new Button(this, "Prev", "Previous bone", this, "prev"); m_NextBone = new Button(this, "Next", "Next bone", this, "next");
        m_Reset = new Button(this, "Reset", "Reset bone", this, "reset"); m_All = new Button(this, "All", "Reset all", this, "all"); m_Back = new Button(this, "Back", "Back to spawnmenu", this, "back");
        for (int i = 0; i < 9; ++i) { m_Label[i] = new Label(this, "BoneValue", ""); m_Slider[i] = new Slider(this, "BoneSlider"); m_Slider[i]->SetRange(i < 3 ? -180 : i < 6 ? -50 : 5, i < 3 ? 180 : i < 6 ? 50 : 500); m_Last[i] = i >= 6 ? 100 : 0; m_Slider[i]->SetValue(m_Last[i]); } SetVisible(false);
    }
    void OnCommand(const char* cmd) override {
        if (!Q_stricmp(cmd, "back")) { GetParent()->OnCommand("boneback"); return; }
        if (!Q_stricmp(cmd, "select")) { C_BasePlayer* p = C_BasePlayer::GetLocalPlayer(); if (!p)return; Vector f; AngleVectors(p->EyeAngles(), &f); trace_t tr; UTIL_TraceLine(p->EyePosition(), p->EyePosition() + f * 1024, MASK_SOLID, p, COLLISION_GROUP_NONE, &tr); C_BaseEntity* e = tr.m_pEnt; m_Target = e && !e->IsPlayer() ? e->GetBaseAnimating() : NULL; m_Bone = 0; LoadBone(); return; }
        if (!m_Target.Get())return;
        if (!Q_stricmp(cmd, "prev") || !Q_stricmp(cmd, "next")) { for (int i = 0; i < 9; ++i)if (m_Last[i] != m_Slider[i]->GetValue())return; m_Bone += !Q_stricmp(cmd, "prev") ? -1 : 1; LoadBone(); }
        else if (!Q_stricmp(cmd, "reset")) { for (int i = 0; i < 9; ++i)m_Slider[i]->SetValue(i >= 6 ? 100 : 0); Send(); }
        else if (!Q_stricmp(cmd, "all")) { if (Plat_FloatTime() < m_Next)return; char c[64]; Q_snprintf(c, sizeof(c), "gabe_bone_edit %d -1", m_Target->entindex()); engine->ServerCmd(c, true); m_Next = Plat_FloatTime() + 0.15; for (int i = 0; i < 9; ++i) { m_Last[i] = i >= 6 ? 100 : 0; m_Slider[i]->SetValue(m_Last[i]); }InvalidateLayout(); }
    }
    void OnThink() override { BaseClass::OnThink(); if (!IsVisible())return; for (int i = 0; i < 9; ++i)if (m_Last[i] != m_Slider[i]->GetValue()) { Send(); break; } }
    void PerformLayout() override { BaseClass::PerformLayout(); int w = GetWide(), h = GetTall(), bw = (w - 24) / 2; m_Select->SetBounds(8, 8, w - 16, 24); m_Status->SetBounds(8, 36, w - 16, 42); m_Prev->SetBounds(8, 80, bw, 24); m_NextBone->SetBounds(16 + bw, 80, bw, 24); int step = MAX(24, MIN(48, (h - 180) / 9)); static const char* names[] = { "Pitch","Yaw","Roll","Position X","Position Y","Position Z","Scale X","Scale Y","Scale Z" }; for (int i = 0; i < 9; ++i) { char b[80]; Q_snprintf(b, sizeof(b), "%s: %.2f", names[i], m_Slider[i]->GetValue() / (i >= 6 ? 100.0f : 1.0f)); m_Label[i]->SetText(b); m_Label[i]->SetBounds(8, 110 + i * step, w - 16, 15); m_Slider[i]->SetBounds(8, 125 + i * step, w - 16, step - 15); }m_Reset->SetBounds(8, h - 60, bw, 24); m_All->SetBounds(16 + bw, h - 60, bw, 24); m_Back->SetBounds(8, h - 32, w - 16, 24); }
};

class CGabeSpawnMenu : public Frame
{
    DECLARE_CLASS_SIMPLE(CGabeSpawnMenu, Frame);
public:
    struct SpawnTab_t
    {
        char name[128];
        CSpawnButtonColumns* panel;
        CSpawnFlatButton* button;
    };
    struct SpawnFavorite_t
    {
        char type[32], value[256];
    };

    CGabeSpawnMenu(VPANEL parent)
        : BaseClass(NULL, "GabeSpawnMenu")
    {
        m_iVideoWidth = m_iVideoHeight = 0;
        m_iFontRefreshTicks = 2;
        SetParent(parent);
        SetTitle("Spawn Menu", true);
        SetMoveable(true);
        SetSize(SPAWNMENU_W, SPAWNMENU_H);
        SetCloseButtonVisible(true);
        SetMouseInputEnabled(true);
        SetKeyBoardInputEnabled(false);
        SetVisible(false);
        m_iActiveTab = -1;
        m_iSpawnCount = 0;
        m_szSearchText[0] = 0;
        m_iButtonWide = 64; m_iButtonTall = 64; m_iColumnSpacing = 2;
        m_iActiveTool = -1;
        m_bBoneFocus = false; m_pBoneEditor = new CGabeBoneEditor(this); m_pBoneOpen = new Button(this, "BoneOpen", "Bone Editor", this, "boneopen");
        m_bFaceFocus = false;
        m_pFaceEditor = new CGabeFaceEditor(this);
        m_pToolTitle = new Label(this, "ToolTitle", "Tools");
        m_pModelTooltip = new CSpawnModelTooltip(this);
        m_pToolSettings = new CToolSettingsPanel(this);
        m_pToolSettings->SetVisible(false);
        m_pToolSettings->ShowTool("Tool Settings", "");
        SetTitleBarVisible(false);
        SetMoveable(false);
        SetProportional(false);
        m_Background = Color(145, 145, 145, 235);
        ResizeToScreen();
        LoadData();
    }

    void ScanMountedModels(
        CSpawnButtonColumns* panel,
        const char* directory,
        const char* pathID,
        const char* gameName,
        int depth = 0)
    {
        if (!panel || depth > 16)
            return;

        char wildcard[512];

        Q_snprintf(
            wildcard,
            sizeof(wildcard),
            "%s/*",
            directory
        );

        FileFindHandle_t handle;

        const char* file = filesystem->FindFirstEx(
            wildcard,
            pathID,
            &handle
        );

        if (!file)
            return;

        bool bCreatedCategory = false;

        while (file)
        {
            char path[512];

            Q_snprintf(
                path,
                sizeof(path),
                "%s/%s",
                directory,
                file
            );

            if (filesystem->FindIsDirectory(handle))
            {
                if (Q_stricmp(file, ".") &&
                    Q_stricmp(file, ".."))
                {
                    ScanMountedModels(
                        panel,
                        path,
                        pathID,
                        gameName,
                        depth + 1
                    );
                }
            }
            else
            {
                int len = Q_strlen(file);

                if (len > 4 &&
                    !Q_stricmp(file + len - 4, ".mdl"))
                {
                    // Prefer models with physics data.
                    char physicsPath[512];

                    Q_strncpy(
                        physicsPath,
                        path,
                        sizeof(physicsPath)
                    );

                    Q_strncpy(
                        physicsPath + Q_strlen(physicsPath) - 4,
                        ".phy",
                        5
                    );

                    if (filesystem->FileExists(
                        physicsPath, pathID))
                    {
                        if (!bCreatedCategory)
                        {
                            char category[256];

                            Q_snprintf(
                                category,
                                sizeof(category),
                                "~%s - %s",
                                gameName,
                                directory
                            );

                            panel->AddItem(
                                category, "", "prop");

                            bCreatedCategory = true;
                        }

                        char label[256];

                        Q_strncpy(
                            label,
                            file,
                            sizeof(label)
                        );

                        label[Q_strlen(label) - 4] = '\0';

                        panel->AddItem(
                            label,
                            path,
                            "prop"
                        );
                    }
                }
            }

            file = filesystem->FindNext(handle);
        }

        filesystem->FindClose(handle);
    }

    void LoadMountedGames()
    {
        CSpawnButtonColumns* panel = FindTab("Props");

        if (!panel)
            return;

        static const struct
        {
            const char* pathID;
            const char* name;
        } games[] =
        {
            { "HL2",       "Half-Life 2" },
            { "CSS",       "Counter-Strike Source" },
            { "HLS",       "Half-Life Source" },
            { "DODS",      "Day of Defeat Source" },
            { "LOSTCOAST", "Lost Coast" },
            { "HL1MP",     "Half-Life Deathmatch" },
            { "EP1",       "Episode One" },
            { "PORTAL",    "Portal" },
            { "EP2",       "Episode Two" },
            { "TF2",       "Team Fortress 2" },
            { "GARRYSMOD", "Garry's Mod" }
        };

        for (int i = 0; i < ARRAYSIZE(games); ++i)
        {
            char paths[8192] = {};

            filesystem->GetSearchPath(
                games[i].pathID,
                true,
                paths,
                sizeof(paths)
            );

            if (!paths[0])
                continue;

            Msg(
                "[SpawnMenu] Loading mounted content: %s\n",
                games[i].name
            );

            ScanMountedModels(
                panel,
                "models",
                games[i].pathID,
                games[i].name
            );
        }

        panel->InvalidateLayout(true);
    }

    virtual void PaintBackground()
    {
        surface()->DrawSetColor(m_Background);
        surface()->DrawFilledRect(0, 0, GetWide(), GetTall());
        surface()->DrawSetColor(205, 205, 205, 100);
        surface()->DrawOutlinedRect(0, 0, GetWide(), GetTall());
    }
    virtual void PerformLayout()
    {
        BaseClass::PerformLayout();
        int w = GetWide(), h = GetTall(), left = 5, top = 2, tabH = 22;
        if (m_bFaceFocus || m_bBoneFocus) {
            m_pBoneOpen->SetVisible(false);
            for (int i = 0; i < m_Tabs.Count(); ++i) { m_Tabs[i].panel->HideWeaponDropdown(); m_Tabs[i].button->SetVisible(false); m_Tabs[i].panel->SetVisible(false); }
            m_pToolSettings->SetVisible(false); m_pToolTitle->SetVisible(false);
            m_pFaceEditor->SetBounds(4, 4, w - 8, h - 8); m_pFaceEditor->SetVisible(m_bFaceFocus); m_pBoneEditor->SetBounds(4, 4, w - 8, h - 8); m_pBoneEditor->SetVisible(m_bBoneFocus); return;
        }
        m_pFaceEditor->SetVisible(false); m_pBoneEditor->SetVisible(false); m_pBoneOpen->SetVisible(true); m_pBoneOpen->SetBounds(w - 160, h - 32, 150, 24); m_pBoneOpen->MoveToFront();
        for (int i = 0; i < m_Tabs.Count(); ++i) { m_Tabs[i].button->SetVisible(true); m_Tabs[i].panel->SetVisible(i == m_iActiveTab || i == m_iActiveTool); }
        int split = w * 57 / 100, bodyY = top + tabH + 3;
        int leftCount = 0, rightCount = 0;
        for (int i = 0; i < m_Tabs.Count(); ++i) if (m_Tabs[i].panel->IsTools())++rightCount; else ++leftCount;
        int lw = MAX(1, (split - 12) / MAX(1, leftCount));
        int rw = MAX(1, (w - split - 12) / MAX(1, rightCount));
        int toolAreaX = split + 4;
        int toolAreaW = w - split - 12;
        int toolListW = MAX(120, toolAreaW * 35 / 100);
        if (toolListW > toolAreaW - 80) toolListW = MAX(100, toolAreaW / 2);
        int toolSettingsX = toolAreaX + toolListW + 5;
        int toolSettingsW = MAX(1, toolAreaW - toolListW - 5);
        int li = 0, ri = 0;
        for (int i = 0; i < m_Tabs.Count(); ++i)
        {
            bool tool = m_Tabs[i].panel->IsTools();
            bool local = m_Tabs[i].panel->IsLocalMenu();
            m_Tabs[i].button->SetBounds(tool ? split + 4 + ri++ * rw : left + li++ * lw, top, tool ? rw : lw, tabH);
            m_Tabs[i].panel->SetBounds(tool ? toolAreaX : left, bodyY, tool ? (local ? toolAreaW : toolListW) : split - 12, h - bodyY - 8);
        }
        m_pToolSettings->SetBounds(toolSettingsX, bodyY, toolSettingsW, MAX(1, h - bodyY - 40));
        m_pToolSettings->SetVisible(m_iActiveTool >= 0 && m_iActiveTool < m_Tabs.Count() &&
            !m_Tabs[m_iActiveTool].panel->IsLocalMenu() && toolSettingsW > 80);
        m_pToolTitle->SetBounds(split + 4, bodyY, toolAreaW, 22);
        m_pToolTitle->SetVisible(rightCount == 0);
    }
    virtual void OnScreenSizeChanged(int oldWide, int oldTall)
    {
        BaseClass::OnScreenSizeChanged(oldWide, oldTall);
        // Defer until the video-mode transition and VGUI scheme reload settle.
        m_iFontRefreshTicks = 2;
    }
    virtual void OnClose()
    {
        Close();
    }
    virtual void OnKeyCodeTyped(KeyCode code)
    {
        if (code == KEY_ESCAPE) { Close(); return; }
        BaseClass::OnKeyCodeTyped(code);
    }
    virtual void OnCommand(const char* command)
    {
        if (!Q_stricmp(command, "boneopen")) { m_bFaceFocus = false; m_bBoneFocus = true; ResizeToScreen(); return; }
        if (!Q_stricmp(command, "boneback")) { m_bBoneFocus = false; ResizeToScreen(); return; }
        if (!Q_stricmp(command, "faceback")) { m_bFaceFocus = false; ResizeToScreen(); return; }
        if (!Q_strnicmp(command, "tab_", 4))
        {
            if (gabe_spawnmenu_debug.GetBool())
                Msg("GabeSpawnMenu: tab click: %s\n", command);
            SetActiveTab(atoi(command + 4));
            surface()->PlaySound("ui/buttonclickrelease.wav");
            return;
        }
        if (!Q_stricmp(command, "toolpick"))
        {
            UpdateToolSettingsFromActivePanel();
            return;
        }
        BaseClass::OnCommand(command);
    }

    void RefreshFonts()
    {
        RefreshSpawnMenuScheme(this);
        ResizeToScreen();
        InvalidateLayout(true);
        Repaint();
        if (gabe_spawnmenu_debug.GetBool()) Msg("[SpawnMenu] Refreshed VGUI scheme and fonts.\n");
    }
    void CenterMenu()
    {
        int sw, sh; surface()->GetScreenSize(sw, sh);
        SetPos((sw - GetWide()) / 2, (sh - GetTall()) / 2);
    }
    void ResizeToScreen()
    {
        int sw, sh; surface()->GetScreenSize(sw, sh);
        SetSize((m_bFaceFocus || m_bBoneFocus) ? MIN(330, MAX(1, sw - 40)) : MAX(1, sw - 40), MAX(1, sh - 40));
        if (m_bFaceFocus || m_bBoneFocus) SetPos(sw - GetWide() - 20, 20); else CenterMenu(); InvalidateLayout(true);
    }
    void PopulateExtraMenus()
    {
        CSpawnButtonColumns* pp = FindTab("Post Processing");
        if (pp)
        {
            pp->AddItem("~Stereoscopy", "");
            pp->AddItem("Stereoscopy: Off", "gabe_pp_extra 0 0");
            pp->AddItem("Stereoscopy: Low", "gabe_pp_extra 0 0.25");
            pp->AddItem("Stereoscopy: Medium", "gabe_pp_extra 0 0.5");
            pp->AddItem("Stereoscopy: High", "gabe_pp_extra 0 1");
            pp->AddItem("~Super DoF", "");
            pp->AddItem("Super DoF: Off", "gabe_pp_extra 1 0");
            pp->AddItem("Super DoF: Low", "gabe_pp_extra 1 0.25");
            pp->AddItem("Super DoF: Medium", "gabe_pp_extra 1 0.5");
            pp->AddItem("Super DoF: High", "gabe_pp_extra 1 1");
            pp->AddItem("~Accumulation Motion Blur", "");
            pp->AddItem("Accumulation Motion Blur: Off", "gabe_pp_extra 2 0");
            pp->AddItem("Accumulation Motion Blur: Low", "gabe_pp_extra 2 0.25");
            pp->AddItem("Accumulation Motion Blur: Medium", "gabe_pp_extra 2 0.5");
            pp->AddItem("Accumulation Motion Blur: High", "gabe_pp_extra 2 1");
            pp->AddItem("~Depth of Field", "");
            pp->AddItem("Depth of Field: Off", "gabe_pp_extra 3 0");
            pp->AddItem("Depth of Field: Low", "gabe_pp_extra 3 0.25");
            pp->AddItem("Depth of Field: Medium", "gabe_pp_extra 3 0.5");
            pp->AddItem("Depth of Field: High", "gabe_pp_extra 3 1");
            pp->AddItem("~Frame Blend", "");
            pp->AddItem("Frame Blend: Off", "gabe_pp_extra 4 0");
            pp->AddItem("Frame Blend: Low", "gabe_pp_extra 4 0.25");
            pp->AddItem("Frame Blend: Medium", "gabe_pp_extra 4 0.5");
            pp->AddItem("Frame Blend: High", "gabe_pp_extra 4 1");
            pp->AddItem("~General", "");
            pp->AddItem("Post Processing: On", "gabe_spawnmenu_pp 0 1");
            pp->AddItem("Post Processing: Off", "gabe_spawnmenu_pp 0 0");
            pp->AddItem("~Bloom", "");
            pp->AddItem("Enable Bloom", "gabe_spawnmenu_pp 1 0");
            pp->AddItem("Disable Bloom", "gabe_spawnmenu_pp 1 1");
            pp->AddItem("Bloom: Low", "gabe_spawnmenu_pp 2 0.5");
            pp->AddItem("Bloom: Normal", "gabe_spawnmenu_pp 2 1");
            pp->AddItem("Bloom: High", "gabe_spawnmenu_pp 2 2");
            pp->AddItem("~Motion Blur", "");
            pp->AddItem("Enable Motion Blur", "gabe_spawnmenu_pp 3 1");
            pp->AddItem("Disable Motion Blur", "gabe_spawnmenu_pp 3 0");
            pp->AddItem("Blur: Low", "gabe_spawnmenu_pp 4 0.5");
            pp->AddItem("Blur: Normal", "gabe_spawnmenu_pp 4 1");
            pp->AddItem("Blur: High", "gabe_spawnmenu_pp 4 2");
            pp->AddItem("~Color Correction", "");
            pp->AddItem("Grayscale: On", "gabe_spawnmenu_pp 5 1");
            pp->AddItem("Grayscale: Off", "gabe_spawnmenu_pp 5 0");
            pp->AddItem("~Defaults", "");
            pp->AddItem("Reset Post Processing", "gabe_spawnmenu_pp_reset");
        }
        CSpawnButtonColumns* utilities = FindTab("Utilities");
        if (utilities)
        {
            utilities->AddItem("~Construction", "");
            utilities->AddItem("Undo Last Spawn", "gabe_util undo");
            utilities->AddItem("~Display", "");
            utilities->AddItem("Show HUD", "gabe_util hud_on");
            utilities->AddItem("Hide HUD", "gabe_util hud_off");
            utilities->AddItem("Show Viewmodel", "gabe_util viewmodel_on");
            utilities->AddItem("Hide Viewmodel", "gabe_util viewmodel_off");
            utilities->AddItem("~Performance", "");
            utilities->AddItem("Show FPS", "gabe_util fps_on");
            utilities->AddItem("Hide FPS", "gabe_util fps_off");
            utilities->AddItem("Show Network Graph", "gabe_util net_on");
            utilities->AddItem("Hide Network Graph", "gabe_util net_off");
            utilities->AddItem("Show Position and Angles", "gabe_util position_on");
            utilities->AddItem("Hide Position and Angles", "gabe_util position_off");
            utilities->AddItem("~Spawnmenu", "");
            utilities->AddItem("Small Model Preview Zoom", "gabe_util zoom_small");
            utilities->AddItem("Normal Model Preview Zoom", "gabe_util zoom_normal");
            utilities->AddItem("Large Model Preview Zoom", "gabe_util zoom_large");
            utilities->AddItem("Reload Spawnlists", "gabe_util reload");
            utilities->AddItem("Enable Model Icon Rotation", "gabe_util spin_on");
            utilities->AddItem("Disable Model Icon Rotation", "gabe_util spin_off");
            utilities->AddItem("Enable Click Animations", "gabe_util animation_on");
            utilities->AddItem("Disable Click Animations", "gabe_util animation_off");
            utilities->AddItem("Show Spawn Icon Tooltips", "gabe_util tooltips_on");
            utilities->AddItem("Hide Spawn Icon Tooltips", "gabe_util tooltips_off");
            utilities->AddItem("Enable Tool Drag Selection", "gabe_util dragselect_on");
            utilities->AddItem("Disable Tool Drag Selection", "gabe_util dragselect_off");
            utilities->AddItem("~Applications", "");
            utilities->AddItem("CITY17 Web Browser", "gabe_util browser");
            utilities->AddItem("Friends List", "gabe_util friends");
            utilities->AddItem("Mount Game Content", "gabe_util mount");
            utilities->AddItem("Developer Console", "gabe_util console");
        }
    }
    void LoadScriptedEntities()
    {
        CSpawnButtonColumns* panel = FindTab("Entities");
        if (!panel) return;
        FileFindHandle_t handle;
        const char* file = filesystem->FindFirstEx("settings/sents/*.txt", "MOD", &handle);
        if (!file) return;
        bool group = false;
        while (file)
        {
            char basename[128]; Q_strncpy(basename, file, sizeof(basename));
            int len = Q_strlen(basename);
            bool safe = len > 4 && len <= 100 && !Q_stricmp(basename + len - 4, ".txt");
            for (int i = 0; safe && i < len - 4; ++i)
            {
                char c = basename[i];
                safe = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                    (c >= '0' && c <= '9') || c == '_' || c == '-';
            }
            if (safe && !filesystem->FindIsDirectory(handle))
            {
                char path[256]; Q_snprintf(path, sizeof(path), "settings/sents/%s", basename);
                KeyValues* kv = new KeyValues("ScriptedEntity");
                if (kv->LoadFromFile(filesystem, path, "MOD"))
                {
                    if (!group) { panel->AddItem("~Scripted Entities", "", "sent"); group = true; }
                    panel->AddItem(kv->GetString("name", basename), basename, "sent",
                        kv->GetString("model", "models/props_junk/watermelon01.mdl"));
                }
                kv->deleteThis();
            }
            file = filesystem->FindNext(handle);
        }
        filesystem->FindClose(handle);
    }
    void LoadScriptedNextBots()
    {
        CSpawnButtonColumns* panel=FindTab("NextBots");
        if (!panel) return;
        CUtlVector<GabeNextBotDef> defs;
        FileFindHandle_t h;
        const char* file=filesystem->FindFirstEx("settings/nextbots/*.txt","MOD",&h);
        if (!file) return;
        while (file && defs.Count()<128)
        {
            GabeNextBotDef d;
            if (!filesystem->FindIsDirectory(h) && GabeNextBotLoad(file,d,true))
                defs.AddToTail(d);
            file=filesystem->FindNext(h);
        }
        filesystem->FindClose(h);
        for (int group=0;group<2;++group)
        {
            bool heading=false;
            for (int i=0;i<defs.Count();++i)
            {
                const GabeNextBotDef& d=defs[i];
                if (d.is2D != (group==0)) continue;
                if (!heading) { panel->AddItem(group==0 ? "~2D NextBots" : "~3D NextBots","","nextbot"); heading=true; }
                panel->AddItem(d.name,d.id,"nextbot",d.is2D?d.sprite:d.model);
            }
        }
    }
    void LoadScriptedWeapons()
    {
        CSpawnButtonColumns* panel = FindTab("Weapons");
        if (!panel) return;
        FileFindHandle_t handle;
        const char* file = filesystem->FindFirstEx("settings/sweps/*.txt", "MOD", &handle);
        if (!file) return;
        while (file)
        {
            char basename[128]; Q_strncpy(basename, file, sizeof(basename));
            int len = Q_strlen(basename);
            bool safe = len > 4 && len <= 100 && !Q_stricmp(basename + len - 4, ".txt");
            for (int i = 0; safe && i < len - 4; ++i)
            {
                char c = basename[i];
                safe = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                    (c >= '0' && c <= '9') || c == '_' || c == '-';
            }
            if (safe && !filesystem->FindIsDirectory(handle))
            {
                char path[256]; Q_snprintf(path, sizeof(path), "settings/sweps/%s", basename);
                KeyValues* kv = new KeyValues("ScriptedWeapon");
                if (kv->LoadFromFile(filesystem, path, "MOD"))
                {
                    panel->AddItem(kv->GetString("name", basename), basename, "swep", NULL,
                        kv->GetString("author", "Unknown"));
                }
                kv->deleteThis();
            }
            file = filesystem->FindNext(handle);
        }
        filesystem->FindClose(handle);
    }
    static int NPCCategory(const char* value)
    {
        if (Q_stristr(value, "headcrab") || Q_stristr(value, "zombie") || Q_stristr(value, "zombine")) return 4;
        if (Q_stristr(value, "antlion")) return 0;
        if (Q_stristr(value, "combine") || Q_stristr(value, "metropolice") || Q_stristr(value, "scanner") || Q_stristr(value, "turret") || Q_stristr(value, "manhack") || Q_stristr(value, "strider") || Q_stristr(value, "hunter") || Q_stristr(value, "gunship") || Q_stristr(value, "dropship") || Q_stristr(value, "helicopter") || Q_stristr(value, "rollermine") || Q_stristr(value, "stalker") || Q_stristr(value, "advisor") || Q_stristr(value, "hopper") || Q_stristr(value, "tripmine") || Q_stristr(value, "sniper") || Q_stristr(value, "clawscanner") || Q_stristr(value, "camera")) return 1;
        if (Q_stristr(value, "gman") || Q_stristr(value, "breen")) return 2;
        if (Q_stristr(value, "citizen") || Q_stristr(value, "alyx") || Q_stristr(value, "barney") || Q_stristr(value, "eli") || Q_stristr(value, "kleiner") || Q_stristr(value, "mossman") || Q_stristr(value, "monk") || Q_stristr(value, "magnusson") || Q_stristr(value, "vortigaunt") || Q_stristr(value, "dog")) return 3;
        return 5;
    }
    void PopulateExtraNPCs()
    {
        CSpawnButtonColumns* panel = FindTab("NPCs");
        if (!panel) return;
        static const char* const extras[][3] = {
            {"Fast Zombie Torso", "npc_create npc_fastzombie_torso", "models/gibs/fast_zombie_torso.mdl"},
            {"Zombine", "npc_create npc_zombine", "models/zombie/zombie_soldier.mdl"},
            {"Hunter", "npc_create npc_hunter", "models/hunter.mdl"},
            {"Ceiling Turret", "npc_create npc_turret_ceiling", "models/combine_turrets/ceiling_turret.mdl"},
            {"Ground Turret", "npc_create npc_turret_ground", "models/combine_turrets/ground_turret.mdl"},
            {"Magnusson", "npc_create npc_magnusson", "models/magnusson.mdl"},
            {"Antlion Grub", "npc_create npc_antlion_grub", "models/antlion_grub.mdl"}
        };
        bool heading = false;
        for (int i = 0; i < ARRAYSIZE(extras); ++i)
        {
            if (panel->HasSpawnValue(extras[i][1]) || !filesystem->FileExists(extras[i][2], "GAME"))
                continue;
            if (!heading) { panel->AddItem("~Additional NPCs", "", "command"); heading = true; }
            panel->AddItem(extras[i][0], extras[i][1], "command");
        }
        panel->EnsureNPCWeapons();
    }
    void PopulateNewTools()
    {
        CSpawnButtonColumns* panel = FindTab("Tools");
        if (!panel) return;
        // Preserve the user's spawnlist order and custom labels.
        // Add missing modes automatically from the shared registry.
        static const char* const categories[] = { "General tools", "Physics and appearance", "Construction and automation", "Appearance", "Information", "NextBot Tools" };
        for (int category = 0; category < ARRAYSIZE(categories); ++category)
        {
            bool heading = false;
            for (int mode = 0; mode < MODE_MAX; ++mode)
            {
                const GabeMToolInfo& info = g_GabeMToolInfo[mode];
                if (Q_stricmp(info.category, categories[category])) continue;
                if (mode == MODE_CONSTRAINT)
                {
                    static const char* const labels[] = { "Ball Socket", "Weld", "Rope", "Slider", "Axis" };
                    static const char* const keys[] = { "ballsocket", "weld", "rope", "slider", "hinge" };
                    for (int i = 0; i < ARRAYSIZE(keys); ++i)
                    {
                        char value[128]; Q_snprintf(value, sizeof(value), "mtool_mode %s", keys[i]);
                        if (panel->HasSpawnValue(value) || (i == 4 && panel->HasSpawnValue("mtool_mode axis"))) continue;
                        if (!heading) { char label[128]; Q_snprintf(label, sizeof(label), "~%s", info.category); panel->AddItem(label, "", "command"); heading = true; }
                        panel->AddItem(labels[i], value, "command");
                    }
                    continue;
                }
                char command[128]; Q_snprintf(command, sizeof(command), "mtool_mode %s", info.key);
                if (panel->HasSpawnValue(command)) continue;
                if (!heading) { char label[128]; Q_snprintf(label, sizeof(label), "~%s", info.category); panel->AddItem(label, "", "command"); heading = true; }
                panel->AddItem(info.title, command, "command");
            }
        }
        // New developer-defined categories also work without modifying the menu.
        for (int mode = 0; mode < MODE_MAX; ++mode)
        {
            if (mode == MODE_CONSTRAINT) continue;
            const GabeMToolInfo& info = g_GabeMToolInfo[mode];
            char command[128]; Q_snprintf(command, sizeof(command), "mtool_mode %s", info.key);
            if (panel->HasSpawnValue(command)) continue;
            char label[128]; Q_snprintf(label, sizeof(label), "~%s", info.category);
            panel->AddItem(label, "", "command"); panel->AddItem(info.title, command, "command");
        }
    }
    void LoadData()
    {
        // Fixed GMod-style tabs; configuration sections become categories.
        AddTab("Props", "prop");
        AddTab("NPCs", "command");
        AddTab("NextBots", "nextbot");
        AddTab("Weapons", "weapon");
        AddTab("Vehicles", "command");
        AddTab("Entities", "debug");
        AddTab("Tools", "command");
        AddTab("Post Processing", "localmenu");
        AddTab("Utilities", "localmenu");
        PopulateExtraMenus();

        KeyValues* kv = new KeyValues("SpawnMenu");
        if (!kv->LoadFromFile(filesystem, "settings/spawnmenu.txt", "MOD"))
        {
            Warning("GabeSpawnMenu: failed to load settings/spawnmenu.txt\n");
            kv->deleteThis(); PopulateExtraNPCs(); PopulateNewTools(); LoadScriptedEntities(); LoadScriptedWeapons(); LoadScriptedNextBots(); return;
        }
        for (KeyValues* section = kv->GetFirstTrueSubKey(); section;
            section = section->GetNextTrueSubKey())
        {
            const char* name = section->GetName();
            const char* type = section->GetString("_type", "");
            KeyValues* entries = section->FindKey("entries");
            if (!type[0] || !entries) continue;
            const char* tab = "Entities";
            if (!Q_stricmp(name, "Post Processing")) tab = "Post Processing";
            else if (!Q_stricmp(name, "Utilities")) tab = "Utilities";
            else if (!Q_stricmp(type, "prop") || !Q_stricmp(type, "ragdoll") ||
                (!Q_stricmp(type, "effect") && !Q_stricmp(name, "Special Effects"))) tab = "Props";
            else if (!Q_stricmp(name, "NPCs") || !Q_stricmp(type, "npc")) tab = "NPCs";
            else if (!Q_stricmp(type, "weapon")) tab = "Weapons";
            else if (!Q_stricmp(name, "Interactive")) tab = "Vehicles";
            else if (!Q_stricmp(name, "Glow")) tab = "Tools";
            else if (!Q_stricmp(type, "command")) tab = "Tools";
            CSpawnButtonColumns* panel = FindTab(tab);
            if (!panel) continue;
            if (!Q_stricmp(tab, "NPCs"))
            {
                static const char* categories[] = { "~Antlions", "~Combine", "~Humans (Enemies)", "~Humans (Friendly)", "~Zombies/Headcrabs", "~Other NPCs" };
                for (KeyValues* item = entries->GetFirstValue(); item; item = item->GetNextValue())
                    if (item->GetName()[0] != '~' && GabeNPCWeaponEntry(item->GetString())) panel->AddNPCWeapon(item->GetName(), item->GetString(), type);
                for (int category = 0; category < ARRAYSIZE(categories); ++category)
                {
                    bool heading = false;
                    for (KeyValues* item = entries->GetFirstValue(); item; item = item->GetNextValue())
                    {
                        if (item->GetName()[0] == '~' || GabeNPCWeaponEntry(item->GetString()) || NPCCategory(item->GetString()) != category) continue;
                        if (!heading) { panel->AddItem(categories[category], "", type); heading = true; }
                        panel->AddItem(item->GetName(), item->GetString(), type);
                    }
                }
                continue;
            }
            char group[256];
            bool needGroup = true;
            for (KeyValues* item = entries->GetFirstValue(); item; item = item->GetNextValue())
            {
                const char* label = item->GetName();
                if (label[0] == '~')
                {
                    if (panel->IsTools())
                        Q_snprintf(group, sizeof(group), "~%s", label + 1);
                    else
                        Q_snprintf(group, sizeof(group), "~%s - %s", name, label + 1);
                    panel->AddItem(group, "", type);
                    needGroup = false;
                    continue;
                }
                if (needGroup)
                {
                    Q_snprintf(group, sizeof(group), "~%s", name);
                    panel->AddItem(group, "", type);
                    needGroup = false;
                }
                panel->AddItem(label, item->GetString(), type);
            }
        }
        kv->deleteThis();
        PopulateExtraNPCs();
        PopulateNewTools();
        LoadScriptedEntities();
        LoadScriptedWeapons();
        LoadScriptedNextBots();
        LoadMountedGames();
        if (m_iActiveTab < 0) for (int i = 0; i < m_Tabs.Count(); ++i) if (!m_Tabs[i].panel->IsTools()) { SetActiveTab(i); break; }
    }
    void Reload()
    {
        char equipment[64] = "";
        CSpawnButtonColumns* npcs = FindTab("NPCs");
        if (npcs) Q_strncpy(equipment, npcs->GetNPCWeaponChoice(), sizeof(equipment));
        for (int i = 0; i < m_Tabs.Count(); ++i)
        {
            m_Tabs[i].panel->CancelToolDrag();
            m_Tabs[i].panel->HideWeaponDropdown();
            m_Tabs[i].panel->SetVisible(false); m_Tabs[i].panel->MarkForDeletion();
            m_Tabs[i].button->SetVisible(false); m_Tabs[i].button->MarkForDeletion();
        }
        m_Tabs.RemoveAll(); m_iActiveTab = -1; m_iActiveTool = -1; m_bFaceFocus = false; ResizeToScreen();
        if (m_pToolSettings) m_pToolSettings->ShowTool("Tool Settings", "");
        LoadData();
        npcs = FindTab("NPCs");
        if (npcs) npcs->SelectNPCWeaponChoice(equipment);
        InvalidateLayout(true);
    }

    void Open()
    {
        if (!GabeMenuAllowed(sbox_spawnmenu, "Spawn menu")) return;
        if (gabe_spawnmenu_debug.GetBool())
            Msg("GabeSpawnMenu: opening; loaded %d tabs\n", m_Tabs.Count());
        ResizeToScreen(); SetVisible(true); MakePopup(false, false); MoveToFront();
        m_iFontRefreshTicks = 2;
        SetMouseInputEnabled(true); SetKeyBoardInputEnabled(false);
        g_bSpawnMenuOpen = true;
    }
    void Close()
    {
        for (int i = 0; i < m_Tabs.Count(); ++i) { m_Tabs[i].panel->CancelToolDrag(); m_Tabs[i].panel->HideWeaponDropdown(); }
        m_pModelTooltip->UpdateEntry(NULL, false);
        SetVisible(false); SetMouseInputEnabled(false);
        SetKeyBoardInputEnabled(false); g_bSpawnMenuOpen = false;
    }
    void Toggle() { if (IsOpen()) Close(); else Open(); }
    bool IsOpen() { return g_bSpawnMenuOpen && IsVisible(); }

    virtual void OnThink()
    {
        BaseClass::OnThink();
        if (IsOpen() && !GabeMenuAllowed(sbox_spawnmenu, "Spawn menu", false)) { Close(); return; }
        if (IsOpen())
        {
            int sw, sh; surface()->GetScreenSize(sw, sh);
            if (sw > 0 && sh > 0 && (sw != m_iVideoWidth || sh != m_iVideoHeight))
            {
                m_iVideoWidth = sw; m_iVideoHeight = sh;
                m_iFontRefreshTicks = 2;
                ResizeToScreen();
            }
            if (m_iFontRefreshTicks > 0 && --m_iFontRefreshTicks == 0)
                RefreshFonts();
        }
        const SpawnEntry_t* entry = NULL;
        bool metadata = false;
        if (IsOpen() && !m_bFaceFocus && !m_bBoneFocus && gabe_spawnicon_tooltips.GetBool() &&
            m_iActiveTab >= 0 && m_iActiveTab < m_Tabs.Count())
        {
            const SpawnTab_t& tab = m_Tabs[m_iActiveTab];
            entry = tab.panel->GetHoveredEntry();
            metadata = !Q_stricmp(tab.name, "NPCs") || !Q_stricmp(tab.name, "Weapons") ||
                !Q_stricmp(tab.name, "Entities") || !Q_stricmp(tab.name, "Vehicles");
        }
        m_pModelTooltip->UpdateEntry(entry, metadata);
    }
    void SetSearchText(const char* text)
    {
        Q_strncpy(m_szSearchText, text ? text : "", sizeof(m_szSearchText));
        for (int i = 0; i < m_Tabs.Count(); ++i)
            if (!m_Tabs[i].panel->IsTools()) m_Tabs[i].panel->SetSearchText(m_szSearchText);
    }
    void ClearSearch() { SetSearchText(""); }
    const char* GetSearchText() { return m_szSearchText; }
    void SetBackgroundColor(int r, int g, int b, int a)
    {
        m_Background = Color(clamp(r, 0, 255), clamp(g, 0, 255), clamp(b, 0, 255), clamp(a, 0, 255)); Repaint();
    }
    void SetButtonSize(int wide, int tall)
    {
        m_iButtonWide = wide; m_iButtonTall = tall;
        for (int i = 0; i < m_Tabs.Count(); ++i) m_Tabs[i].panel->SetButtonSize(wide, tall);
    }
    void SetColumnSpacing(int spacing)
    {
        m_iColumnSpacing = spacing;
        for (int i = 0; i < m_Tabs.Count(); ++i) m_Tabs[i].panel->SetColumnSpacing(spacing);
    }
    void AddFavorite(const char* type, const char* value)
    {
        if (!type || !*type || !value || !*value) return;
        for (int i = 0; i < m_Favorites.Count(); ++i)
            if (!Q_stricmp(m_Favorites[i].type, type) && !Q_stricmp(m_Favorites[i].value, value)) return;
        SpawnFavorite_t f = {};
        Q_strncpy(f.type, type, sizeof(f.type)); Q_strncpy(f.value, value, sizeof(f.value));
        m_Favorites.AddToTail(f);
    }
    void ClearFavorites() { m_Favorites.RemoveAll(); }
    void RecordSpawn(const char* type, const char* value)
    {
        if (!type || !value) return;
        ++m_iSpawnCount;
        SpawnFavorite_t f = {}; Q_strncpy(f.type, type, sizeof(f.type));
        Q_strncpy(f.value, value, sizeof(f.value)); m_History.AddToTail(f);
    }
    int GetSpawnCount() { return m_iSpawnCount; }
    void ClearHistory() { m_History.RemoveAll(); }
    void SetMenuTitle(const char* title) { if (title) SetTitle(title, true); }
    // The requested fixed size is maintained even through VScript calls.
    void SetMenuSize(int, int) { ResizeToScreen(); }
    void SetMenuPos(int x, int y) { SetPos(x, y); }
    int GetMenuWide() { return GetWide(); }
    int GetMenuTall() { return GetTall(); }
    int GetMenuX() { int x, y; GetPos(x, y); return x; }
    int GetMenuY() { int x, y; GetPos(x, y); return y; }
    void MakeFullscreen() { ResizeToScreen(); }
    void Center() { CenterMenu(); }
    void UpdateToolSettingsFromActivePanel()
    {
        if (!m_pToolSettings)
            return;
        if (m_iActiveTool < 0 || m_iActiveTool >= m_Tabs.Count())
        {
            m_pToolSettings->ShowTool("Tool Settings", "");
            return;
        }
        if (m_Tabs[m_iActiveTool].panel->IsLocalMenu())
            return;
        char name[128] = "";
        char value[256] = "";
        if (!m_Tabs[m_iActiveTool].panel->GetLastSelected(name, sizeof(name), value, sizeof(value)))
        {
            m_pToolSettings->ShowTool("Tool Settings", "");
            return;
        }
        m_pToolSettings->ShowTool(name, value);
        if (!Q_stricmp(value, "mtool_mode faceposer")) { m_bFaceFocus = true; ResizeToScreen(); }
    }
    void BringToFront() { MakePopup(false, false); MoveToFront(); SetMouseInputEnabled(true); SetKeyBoardInputEnabled(false); }
    int GetTabCount() { return m_Tabs.Count(); }
    void SetActiveTab(int index)
    {
        if (index < 0 || index >= m_Tabs.Count()) return;
        if (m_Tabs[index].panel->IsTools()) m_iActiveTool = index; else m_iActiveTab = index;
        for (int i = 0; i < m_Tabs.Count(); ++i)
        {
            bool active = i == m_iActiveTab || i == m_iActiveTool;
            if (!active) { m_Tabs[i].panel->CancelToolDrag(); m_Tabs[i].panel->HideWeaponDropdown(); }
            m_Tabs[i].panel->SetVisible(active); m_Tabs[i].button->SetSelected(active);
        }
        UpdateToolSettingsFromActivePanel();
        InvalidateLayout(true);
    }
    int GetActiveTab() { return m_iActiveTab; }
    CSpawnButtonColumns* FindTab(const char* name)
    {
        if (!name) return NULL;
        for (int i = 0; i < m_Tabs.Count(); ++i)
            if (!Q_stricmp(m_Tabs[i].name, name)) return m_Tabs[i].panel;
        return NULL;
    }
    void AddTab(const char* name, const char* type)
    {
        if (!name || !*name || !type || !*type || FindTab(name) ||
            m_Tabs.Count() >= SPAWNMENU_MAX_TABS) return;
        SpawnTab_t tab = {};
        Q_strncpy(tab.name, name, sizeof(tab.name));
        char id[64], cmd[64];
        Q_snprintf(id, sizeof(id), "spawn_tab_%d", m_Tabs.Count());
        Q_snprintf(cmd, sizeof(cmd), "tab_%d", m_Tabs.Count());
        tab.panel = new CSpawnButtonColumns(this, type, !Q_stricmp(type, "localmenu") || !Q_stricmp(name, "Tools") || (!Q_stricmp(type, "command") && Q_stricmp(name, "NPCs") && Q_stricmp(name, "Vehicles") && Q_stricmp(name, "Entities")));
        tab.panel->SetNPCGrid(!Q_stricmp(name, "NPCs"));
        tab.panel->SetPropSearch(!tab.panel->IsTools() || !Q_stricmp(name, "Tools") ? name : NULL);
        tab.panel->SetButtonSize(m_iButtonWide, m_iButtonTall);
        tab.panel->SetColumnSpacing(m_iColumnSpacing);
        tab.panel->SetSearchText(m_szSearchText);
        tab.button = new CSpawnFlatButton(this, id, name, this, cmd, true);
        tab.button->SetTabIcon(SpawnMenuTabIconForName(name));
        tab.panel->SetVisible(false);
        m_Tabs.AddToTail(tab);
        if (tab.panel->IsTools() ? m_iActiveTool < 0 : m_iActiveTab < 0) SetActiveTab(m_Tabs.Count() - 1);
        InvalidateLayout(true);
    }
    void RemoveTab(const char* name)
    {
        for (int i = 0; i < m_Tabs.Count(); ++i)
            if (!Q_stricmp(m_Tabs[i].name, name))
            {
                m_Tabs[i].button->SetVisible(false); m_Tabs[i].button->MarkForDeletion();
                m_Tabs[i].panel->CancelToolDrag();
                m_Tabs[i].panel->HideWeaponDropdown();
                m_Tabs[i].panel->SetVisible(false); m_Tabs[i].panel->MarkForDeletion();
                m_Tabs.Remove(i);
                // Rebuild tab commands (indices change).
                for (int j = 0; j < m_Tabs.Count(); ++j)
                {
                    char cmd[64]; Q_snprintf(cmd, sizeof(cmd), "tab_%d", j);
                    m_Tabs[j].button->SetSpawnCommand(cmd);
                }
                m_iActiveTab = -1; m_iActiveTool = -1;
                for (int k = 0; k < m_Tabs.Count(); ++k) if (m_Tabs[k].panel->IsTools() ? m_iActiveTool < 0 : m_iActiveTab < 0) SetActiveTab(k);
                InvalidateLayout(true);
                return;
            }
    }
    const char* GetTabName(int index)
    {
        return (index >= 0 && index < m_Tabs.Count()) ? m_Tabs[index].name : "";
    }
    void AddItem(const char* tab, const char* name, const char* value)
    {
        CSpawnButtonColumns* p = FindTab(tab); if (p)p->AddItem(name, value);
    }
    void RemoveItem(const char* tab, const char* name)
    {
        CSpawnButtonColumns* p = FindTab(tab); if (p)p->RemoveItem(name);
    }
    void ClearTab(const char* tab)
    {
        CSpawnButtonColumns* p = FindTab(tab); if (p)p->ClearItems();
    }
private:
    CUtlVector<SpawnTab_t> m_Tabs;
    CUtlVector<SpawnFavorite_t> m_Favorites, m_History;
    int m_iActiveTab, m_iSpawnCount, m_iActiveTool;
    int m_iVideoWidth, m_iVideoHeight, m_iFontRefreshTicks;
    bool m_bBoneFocus; CGabeBoneEditor* m_pBoneEditor; Button* m_pBoneOpen;
    bool m_bFaceFocus;
    CGabeFaceEditor* m_pFaceEditor;
    Label* m_pToolTitle;
    CSpawnModelTooltip* m_pModelTooltip;
    CToolSettingsPanel* m_pToolSettings;
    int m_iButtonWide, m_iButtonTall, m_iColumnSpacing;
    char m_szSearchText[256];
    Color m_Background;
};

static CGabeSpawnMenu* g_pSpawnMenu = NULL;

static void GabeApplyTabSearch(const char* tab, const char* text)
{
    if (!g_pSpawnMenu) return;
    CSpawnButtonColumns* panel = g_pSpawnMenu->FindTab(tab);
    if (panel) panel->SetSearchText(text);
}

CON_COMMAND(gabe_spawnmenu_refreshfonts, "Refresh spawnmenu fonts after a video mode change")
{
    if (g_pSpawnMenu) g_pSpawnMenu->RefreshFonts();
}

// ============================================================
// Spawn menu VScript wrappers
// ============================================================

static CGabeSpawnMenu* Script_GetSpawnMenu()
{
    return g_pSpawnMenu;
}

static void Script_SpawnMenuOpen()
{
    VPANEL root = enginevgui->GetPanel(PANEL_INGAMESCREENS);

    if (!root)
        return;

    if (!g_pSpawnMenu)
        g_pSpawnMenu = new CGabeSpawnMenu(root);

    g_pSpawnMenu->Open();
}

static void Script_SpawnMenuClose()
{
    if (!g_pSpawnMenu)
        return;

    g_pSpawnMenu->Close();
}

static void Script_SpawnMenuToggle()
{
    if (!g_pSpawnMenu)
    {
        Script_SpawnMenuOpen();
        return;
    }

    g_pSpawnMenu->Toggle();
}

static bool Script_SpawnMenuIsOpen()
{
    return g_pSpawnMenu && g_pSpawnMenu->IsOpen();
}

static bool Script_SpawnMenuExists()
{
    return g_pSpawnMenu != NULL;
}

static void Script_SpawnMenuReload()
{
    if (g_pSpawnMenu)
        g_pSpawnMenu->Reload();
}

static void Script_SpawnMenuSetTitle(const char* title)
{
    if (g_pSpawnMenu)
        g_pSpawnMenu->SetMenuTitle(title);
}

static void Script_SpawnMenuSetSize(int wide, int tall)
{
    if (g_pSpawnMenu)
        g_pSpawnMenu->SetMenuSize(wide, tall);
}

static void Script_SpawnMenuSetPos(int x, int y)
{
    if (g_pSpawnMenu)
        g_pSpawnMenu->SetMenuPos(x, y);
}

static int Script_SpawnMenuGetWide()
{
    if (!g_pSpawnMenu)
        return 0;

    return g_pSpawnMenu->GetMenuWide();
}

static int Script_SpawnMenuGetTall()
{
    if (!g_pSpawnMenu)
        return 0;

    return g_pSpawnMenu->GetMenuTall();
}

static int Script_SpawnMenuGetX()
{
    if (!g_pSpawnMenu)
        return 0;

    return g_pSpawnMenu->GetMenuX();
}

static int Script_SpawnMenuGetY()
{
    if (!g_pSpawnMenu)
        return 0;

    return g_pSpawnMenu->GetMenuY();
}

static void Script_SpawnMenuCenter()
{
    if (g_pSpawnMenu)
        g_pSpawnMenu->Center();
}

static void Script_SpawnMenuFullscreen()
{
    if (g_pSpawnMenu)
        g_pSpawnMenu->MakeFullscreen();
}

static void Script_SpawnMenuBringToFront()
{
    if (g_pSpawnMenu)
        g_pSpawnMenu->BringToFront();
}

static int Script_SpawnMenuGetTabCount()
{
    if (!g_pSpawnMenu)
        return 0;

    return g_pSpawnMenu->GetTabCount();
}

static int Script_SpawnMenuGetActiveTab()
{
    if (!g_pSpawnMenu)
        return -1;

    return g_pSpawnMenu->GetActiveTab();
}

static void Script_SpawnMenuSetActiveTab(int index)
{
    if (g_pSpawnMenu)
        g_pSpawnMenu->SetActiveTab(index);
}

static void Script_SpawnMenuSpawn(
    const char* type,
    const char* value)
{
    if (!type || !*type)
        return;

    if (!value || !*value)
        return;

    engine->ClientCmd_Unrestricted(
        VarArgs(
            "gabe_spawn %s \"%s\"\n",
            type,
            value
        )
    );
}

static void Script_SpawnMenuPlayClickSound()
{
    surface()->PlaySound(
        "ui/buttonclickrelease.wav"
    );
}

static void Script_SpawnMenuPlaySound(const char* sound)
{
    if (!sound || !*sound)
        return;

    surface()->PlaySound(sound);
}

static void Script_SpawnMenuEnableMouse(bool enabled)
{
    if (g_pSpawnMenu)
        g_pSpawnMenu->SetMouseInputEnabled(enabled);
}

static void Script_SpawnMenuEnableKeyboard(bool enabled)
{
    if (g_pSpawnMenu)
        g_pSpawnMenu->SetKeyBoardInputEnabled(enabled);
}

static bool Script_SpawnMenuHasFocus()
{
    if (!g_pSpawnMenu)
        return false;

    VPANEL focus = input()->GetFocus();

    return focus == g_pSpawnMenu->GetVPanel();
}

static void Script_SpawnMenuSetSearchText(const char* text)
{
    if (g_pSpawnMenu)
        g_pSpawnMenu->SetSearchText(text);
}

static void Script_SpawnMenuClearSearch()
{
    if (g_pSpawnMenu)
        g_pSpawnMenu->ClearSearch();
}

static const char* Script_SpawnMenuGetSearchText()
{
    return g_pSpawnMenu ? g_pSpawnMenu->GetSearchText() : "";
}

static void Script_SpawnMenuAddTab(
    const char* name,
    const char* type)
{
    if (g_pSpawnMenu)
        g_pSpawnMenu->AddTab(name, type);
}

static void Script_SpawnMenuRemoveTab(const char* name)
{
    if (g_pSpawnMenu)
        g_pSpawnMenu->RemoveTab(name);
}

static const char* Script_SpawnMenuGetTabName(int index)
{
    return g_pSpawnMenu ? g_pSpawnMenu->GetTabName(index) : "";
}

static void Script_SpawnMenuAddItem(
    const char* tab,
    const char* name,
    const char* value)
{
    if (g_pSpawnMenu)
        g_pSpawnMenu->AddItem(tab, name, value);
}

static void Script_SpawnMenuRemoveItem(
    const char* tab,
    const char* name)
{
    if (g_pSpawnMenu)
        g_pSpawnMenu->RemoveItem(tab, name);
}

static void Script_SpawnMenuClearTab(const char* tab)
{
    if (g_pSpawnMenu)
        g_pSpawnMenu->ClearTab(tab);
}

static void Script_SpawnMenuSetBackgroundColor(
    int r, int g, int b, int a)
{
    if (g_pSpawnMenu)
        g_pSpawnMenu->SetBackgroundColor(r, g, b, a);
}

static void Script_SpawnMenuSetButtonSize(int w, int h)
{
    if (g_pSpawnMenu)
        g_pSpawnMenu->SetButtonSize(w, h);
}

static void Script_SpawnMenuSetColumnSpacing(int spacing)
{
    if (g_pSpawnMenu)
        g_pSpawnMenu->SetColumnSpacing(spacing);
}

static void Script_SpawnMenuAddFavorite(
    const char* type,
    const char* value)
{
    if (g_pSpawnMenu)
        g_pSpawnMenu->AddFavorite(type, value);
}

static void Script_SpawnMenuClearFavorites()
{
    if (g_pSpawnMenu)
        g_pSpawnMenu->ClearFavorites();
}

static int Script_SpawnMenuGetSpawnCount()
{
    return g_pSpawnMenu ? g_pSpawnMenu->GetSpawnCount() : 0;
}

static void Script_SpawnMenuClearHistory()
{
    if (g_pSpawnMenu)
        g_pSpawnMenu->ClearHistory();
}

CON_COMMAND(gabe_spawnmenu, "Toggle the spawn menu")
{
    VPANEL root = enginevgui->GetPanel(PANEL_INGAMESCREENS);
    if (!root) return;
    if (!g_pSpawnMenu) g_pSpawnMenu = new CGabeSpawnMenu(root);
    if (g_bPointMessagePopupOpen || g_bPropSearchPopupOpen) return;
    g_pSpawnMenu->Toggle();
}

CON_COMMAND(gabe_closespmenu, "Close the spawn menu")
{
    if (g_pSpawnMenu) g_pSpawnMenu->Close();
}

CON_COMMAND(gabe_forceclosespmenu, "Close the spawn menu immediately")
{
    if (g_pSpawnMenu) g_pSpawnMenu->Close();
}

CON_COMMAND(gabe_reloadspawnmenu, "Reload settings/spawnmenu.txt")
{
    if (g_pSpawnMenu) g_pSpawnMenu->Reload();
}

void RegisterSpawnMenuScriptFuncs()
{
    if (!g_pScriptVM)
        return;

    g_pScriptVM->Run("CL_SpawnMenu <- {};\n");

    ScriptRegisterFunctionNamed(
        g_pScriptVM,
        Script_SpawnMenuOpen,
        "SpawnMenu_Open",
        "Opens the spawn menu."
    );

    ScriptRegisterFunctionNamed(
        g_pScriptVM,
        Script_SpawnMenuClose,
        "SpawnMenu_Close",
        "Closes the spawn menu."
    );

    ScriptRegisterFunctionNamed(
        g_pScriptVM,
        Script_SpawnMenuToggle,
        "SpawnMenu_Toggle",
        "Toggles the spawn menu."
    );

    ScriptRegisterFunctionNamed(
        g_pScriptVM,
        Script_SpawnMenuIsOpen,
        "SpawnMenu_IsOpen",
        "Returns whether the spawn menu is open."
    );

    ScriptRegisterFunctionNamed(
        g_pScriptVM,
        Script_SpawnMenuExists,
        "SpawnMenu_Exists",
        "Returns whether the spawn menu has been created."
    );

    ScriptRegisterFunctionNamed(
        g_pScriptVM,
        Script_SpawnMenuReload,
        "SpawnMenu_Reload",
        "Reloads the spawn menu."
    );

    ScriptRegisterFunctionNamed(
        g_pScriptVM,
        Script_SpawnMenuSetTitle,
        "SpawnMenu_SetTitle",
        "Sets the spawn menu title."
    );

    ScriptRegisterFunctionNamed(
        g_pScriptVM,
        Script_SpawnMenuSetSize,
        "SpawnMenu_SetSize",
        "Sets the spawn menu size."
    );

    ScriptRegisterFunctionNamed(
        g_pScriptVM,
        Script_SpawnMenuSetPos,
        "SpawnMenu_SetPos",
        "Sets the spawn menu position."
    );

    ScriptRegisterFunctionNamed(
        g_pScriptVM,
        Script_SpawnMenuGetWide,
        "SpawnMenu_GetWide",
        "Returns the menu width."
    );

    ScriptRegisterFunctionNamed(
        g_pScriptVM,
        Script_SpawnMenuGetTall,
        "SpawnMenu_GetTall",
        "Returns the menu height."
    );

    ScriptRegisterFunctionNamed(
        g_pScriptVM,
        Script_SpawnMenuGetX,
        "SpawnMenu_GetX",
        "Returns the menu X position."
    );

    ScriptRegisterFunctionNamed(
        g_pScriptVM,
        Script_SpawnMenuGetY,
        "SpawnMenu_GetY",
        "Returns the menu Y position."
    );

    ScriptRegisterFunctionNamed(
        g_pScriptVM,
        Script_SpawnMenuCenter,
        "SpawnMenu_Center",
        "Centers the spawn menu."
    );

    ScriptRegisterFunctionNamed(
        g_pScriptVM,
        Script_SpawnMenuFullscreen,
        "SpawnMenu_Fullscreen",
        "Makes the spawn menu fullscreen."
    );

    ScriptRegisterFunctionNamed(
        g_pScriptVM,
        Script_SpawnMenuBringToFront,
        "SpawnMenu_BringToFront",
        "Brings the spawn menu to the front."
    );

    ScriptRegisterFunctionNamed(
        g_pScriptVM,
        Script_SpawnMenuGetTabCount,
        "SpawnMenu_GetTabCount",
        "Returns the number of tabs."
    );

    ScriptRegisterFunctionNamed(
        g_pScriptVM,
        Script_SpawnMenuGetActiveTab,
        "SpawnMenu_GetActiveTab",
        "Returns the active tab index."
    );

    ScriptRegisterFunctionNamed(
        g_pScriptVM,
        Script_SpawnMenuSetActiveTab,
        "SpawnMenu_SetActiveTab",
        "Sets the active tab index."
    );

    ScriptRegisterFunctionNamed(
        g_pScriptVM,
        Script_SpawnMenuSpawn,
        "SpawnMenu_Spawn",
        "Spawns an item using gabe_spawn."
    );

    ScriptRegisterFunctionNamed(
        g_pScriptVM,
        Script_SpawnMenuPlayClickSound,
        "SpawnMenu_PlayClickSound",
        "Plays the spawn menu click sound."
    );

    ScriptRegisterFunctionNamed(
        g_pScriptVM,
        Script_SpawnMenuPlaySound,
        "SpawnMenu_PlaySound",
        "Plays a VGUI sound."
    );

    ScriptRegisterFunctionNamed(
        g_pScriptVM,
        Script_SpawnMenuEnableMouse,
        "SpawnMenu_EnableMouse",
        "Enables or disables mouse input."
    );

    ScriptRegisterFunctionNamed(
        g_pScriptVM,
        Script_SpawnMenuEnableKeyboard,
        "SpawnMenu_EnableKeyboard",
        "Enables or disables keyboard input."
    );

    ScriptRegisterFunctionNamed(
        g_pScriptVM,
        Script_SpawnMenuHasFocus,
        "SpawnMenu_HasFocus",
        "Returns whether the spawn menu has focus."
    );

    ScriptRegisterFunctionNamed(
        g_pScriptVM,
        Script_SpawnMenuSetSearchText,
        "SpawnMenu_SetSearchText",
        "Sets the spawn menu search text."
    );

    ScriptRegisterFunctionNamed(
        g_pScriptVM,
        Script_SpawnMenuClearSearch,
        "SpawnMenu_ClearSearch",
        "Clears the spawn menu search."
    );

    ScriptRegisterFunctionNamed(
        g_pScriptVM,
        Script_SpawnMenuAddTab,
        "SpawnMenu_AddTab",
        "Adds a spawn menu tab."
    );

    ScriptRegisterFunctionNamed(
        g_pScriptVM,
        Script_SpawnMenuAddItem,
        "SpawnMenu_AddItem",
        "Adds an item to a spawn menu tab."
    );

    // ============================================================
    // CL_SpawnMenu
    // ============================================================

    TABLE_FUNC_NAMED(CL_SpawnMenu, SpawnMenu_Open, Open);
    TABLE_FUNC_NAMED(CL_SpawnMenu, SpawnMenu_Close, Close);
    TABLE_FUNC_NAMED(CL_SpawnMenu, SpawnMenu_Toggle, Toggle);

    TABLE_FUNC_NAMED(CL_SpawnMenu, SpawnMenu_IsOpen, IsOpen);
    TABLE_FUNC_NAMED(CL_SpawnMenu, SpawnMenu_Exists, Exists);

    TABLE_FUNC_NAMED(CL_SpawnMenu, SpawnMenu_Reload, Reload);

    TABLE_FUNC_NAMED(CL_SpawnMenu, SpawnMenu_SetTitle, SetTitle);

    TABLE_FUNC_NAMED(CL_SpawnMenu, SpawnMenu_SetSize, SetSize);
    TABLE_FUNC_NAMED(CL_SpawnMenu, SpawnMenu_SetPos, SetPos);

    TABLE_FUNC_NAMED(CL_SpawnMenu, SpawnMenu_GetWide, GetWide);
    TABLE_FUNC_NAMED(CL_SpawnMenu, SpawnMenu_GetTall, GetTall);

    TABLE_FUNC_NAMED(CL_SpawnMenu, SpawnMenu_GetX, GetX);
    TABLE_FUNC_NAMED(CL_SpawnMenu, SpawnMenu_GetY, GetY);

    TABLE_FUNC_NAMED(CL_SpawnMenu, SpawnMenu_Center, Center);
    TABLE_FUNC_NAMED(CL_SpawnMenu, SpawnMenu_Fullscreen, Fullscreen);
    TABLE_FUNC_NAMED(CL_SpawnMenu, SpawnMenu_BringToFront, BringToFront);

    TABLE_FUNC_NAMED(CL_SpawnMenu, SpawnMenu_GetTabCount, GetTabCount);
    TABLE_FUNC_NAMED(CL_SpawnMenu, SpawnMenu_GetActiveTab, GetActiveTab);
    TABLE_FUNC_NAMED(CL_SpawnMenu, SpawnMenu_SetActiveTab, SetActiveTab);

    TABLE_FUNC_NAMED(CL_SpawnMenu, SpawnMenu_Spawn, Spawn);

    TABLE_FUNC_NAMED(
        CL_SpawnMenu,
        SpawnMenu_PlayClickSound,
        PlayClickSound
    );

    TABLE_FUNC_NAMED(
        CL_SpawnMenu,
        SpawnMenu_PlaySound,
        PlaySound
    );

    TABLE_FUNC_NAMED(
        CL_SpawnMenu,
        SpawnMenu_EnableMouse,
        EnableMouse
    );

    TABLE_FUNC_NAMED(
        CL_SpawnMenu,
        SpawnMenu_EnableKeyboard,
        EnableKeyboard
    );

    TABLE_FUNC_NAMED(
        CL_SpawnMenu,
        SpawnMenu_HasFocus,
        HasFocus
    );

    TABLE_FUNC_NAMED(CL_SpawnMenu, SpawnMenu_SetSearchText, SetSearchText);
    TABLE_FUNC_NAMED(CL_SpawnMenu, SpawnMenu_ClearSearch, ClearSearch);
    TABLE_FUNC_NAMED(CL_SpawnMenu, SpawnMenu_GetSearchText, GetSearchText);

    TABLE_FUNC_NAMED(CL_SpawnMenu, SpawnMenu_AddTab, AddTab);
    TABLE_FUNC_NAMED(CL_SpawnMenu, SpawnMenu_RemoveTab, RemoveTab);
    TABLE_FUNC_NAMED(CL_SpawnMenu, SpawnMenu_GetTabName, GetTabName);

    TABLE_FUNC_NAMED(CL_SpawnMenu, SpawnMenu_AddItem, AddItem);
    TABLE_FUNC_NAMED(CL_SpawnMenu, SpawnMenu_RemoveItem, RemoveItem);
    TABLE_FUNC_NAMED(CL_SpawnMenu, SpawnMenu_ClearTab, ClearTab);

    TABLE_FUNC_NAMED(CL_SpawnMenu, SpawnMenu_SetBackgroundColor, SetBackgroundColor);
    TABLE_FUNC_NAMED(CL_SpawnMenu, SpawnMenu_SetButtonSize, SetButtonSize);
    TABLE_FUNC_NAMED(CL_SpawnMenu, SpawnMenu_SetColumnSpacing, SetColumnSpacing);

    TABLE_FUNC_NAMED(CL_SpawnMenu, SpawnMenu_AddFavorite, AddFavorite);
    TABLE_FUNC_NAMED(CL_SpawnMenu, SpawnMenu_ClearFavorites, ClearFavorites);

    TABLE_FUNC_NAMED(CL_SpawnMenu, SpawnMenu_GetSpawnCount, GetSpawnCount);
    TABLE_FUNC_NAMED(CL_SpawnMenu, SpawnMenu_ClearHistory, ClearHistory);
}