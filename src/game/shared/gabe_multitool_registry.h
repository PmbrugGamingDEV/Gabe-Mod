// GabeMod multitool registry (shared by server, HUD and spawnmenu).
// APPEND modes only: IDs are the row order and are sent in MultitoolHUD.
// To add a tool: append one row, declare/implement its server handlers.
// A handler is void CWeaponMultitool::ToolName(const MToolContext& ctx).
#ifndef GABE_MULTITOOL_REGISTRY_H
#define GABE_MULTITOOL_REGISTRY_H
#ifdef _WIN32
#pragma once
#endif

enum GabeMToolFlags
{
    MT_NONE = 0,
    MT_CONSTRAINTS = 1 << 0,   // requires sbox_constraints
    MT_DUPLICATION = 1 << 1,   // requires sbox_duplication
    MT_WORLD = 1 << 2,         // primary may hit world geometry
    MT_AIR = 1 << 3,           // primary may fire without a target
    MT_REPEAT = 1 << 4,        // primary may repeat while held
    MT_FRAME = 1 << 5,         // special weapon-frame gesture (Scale)
    MT_DEVICE = 1 << 6,        // existing persistent physics device
    MT_CONSTRUCTION = 1 << 7,  // existing construction device
    MT_SIMPLE_PHYS = 1 << 8,   // existing single-prop physics operation
    MT_PAIR = 1 << 9           // two-target device
};

// ID, console key, display title, help, menu category,
// primary handler, secondary handler, flags, trace range.
#define GABE_MULTITOOL_MODES(X) \
    X(MODE_REMOVE, "remove", "Remove", "Left: remove the target. Hold to remove multiple objects.", "General tools", ToolRemove, ToolNone, MT_WORLD | MT_REPEAT, 2048) \
    X(MODE_DISTANCE, "distance", "Distance", "Left: measure to the exact point under the crosshair.", "General tools", ToolDistance, ToolNone, MT_WORLD, 2048) \
    X(MODE_COLOR, "color", "Color", "Change the color of objects.", "Physics and appearance", ToolColor, ToolNone, MT_NONE, 2048) \
    X(MODE_CONSTRAINT, "constraint", "Constraint", "Left: select two attachment points. Right: cancel or clear.", "Construction and automation", ToolConstraint, ToolConstraintSecondary, MT_CONSTRAINTS | MT_WORLD, 2048) \
    X(MODE_IGNITE, "ignite", "Ignite", "Left: ignite or extinguish the target.", "General tools", ToolIgnite, ToolNone, MT_NONE, 2048) \
    X(MODE_DUPLICATE, "duplicate", "Duplicator", "Right: copy prop or ragdoll. Left: place the copy.", "General tools", ToolDuplicate, ToolDuplicateCopy, MT_DUPLICATION | MT_WORLD, 4096) \
    X(MODE_EXPLODE, "explode", "Explode", "Create explosions.", "General tools", ToolExplode, ToolNone, MT_WORLD | MT_REPEAT, 2048) \
    X(MODE_POINTMESSAGE, "pointmessage", "Point Message", "Left: place a message. Right: clear your messages.", "General tools", ToolPointmessage, ToolPointmessageSecondary, MT_WORLD, 4096) \
    X(MODE_LIGHT_WATERMELON, "light_watermelon", "Light Watermelon", "Create a colored watermelon light.", "General tools", ToolLightWatermelon, ToolNone, MT_AIR | MT_WORLD, 2048) \
    X(MODE_DECAL, "decal", "Decal", "Apply decals to surfaces.", "General tools", ToolDecal, ToolNone, MT_WORLD | MT_REPEAT, 2048) \
    X(MODE_MATERIAL, "material", "Render FX", "Change the rendering effect of objects.", "Physics and appearance", ToolMaterial, ToolNone, MT_NONE, 2048) \
    X(MODE_FACEPOSER, "faceposer", "Faceposer", "Change facial expressions.", "Physics and appearance", ToolFaceposer, ToolFaceposerSecondary, MT_NONE, 2048) \
    X(MODE_BALLOON, "balloon", "Balloon", "Create balloons with adjustable lift.", "Physics and appearance", ToolBalloon, ToolNone, MT_NONE, 2048) \
    X(MODE_THRUSTER, "thruster", "Thruster", "Left: mount thruster. Right: toggle thruster.", "Construction and automation", ToolThruster, ToolThrusterToggle, MT_NONE, 2048) \
    X(MODE_ELASTIC, "elastic", "Elastic", "Left: select two props. Right: remove link.", "Construction and automation", ToolExtended, ToolExtended, MT_CONSTRAINTS | MT_DEVICE | MT_PAIR, 2048) \
    X(MODE_HYDRAULIC, "hydraulic", "Hydraulics", "Left: select two props. Right: extend or retract.", "Construction and automation", ToolExtended, ToolExtended, MT_CONSTRAINTS | MT_DEVICE | MT_PAIR, 2048) \
    X(MODE_MUSCLE, "muscle", "Muscle", "Left: select two props. Right: remove link.", "Construction and automation", ToolExtended, ToolExtended, MT_CONSTRAINTS | MT_DEVICE | MT_PAIR, 2048) \
    X(MODE_WINCH, "winch", "Winch", "Left: select two props. Right: reel in or out.", "Construction and automation", ToolExtended, ToolExtended, MT_CONSTRAINTS | MT_DEVICE | MT_PAIR, 2048) \
    X(MODE_MOTOR, "motor", "Motor", "Left: spin prop around its local Z axis. Right: remove.", "Construction and automation", ToolExtended, ToolExtended, MT_CONSTRAINTS | MT_DEVICE, 2048) \
    X(MODE_BUOYANCY, "buoyancy", "Buoyancy", "Left: add lift in water. Right: remove.", "Construction and automation", ToolExtended, ToolExtended, MT_CONSTRAINTS | MT_DEVICE, 2048) \
    X(MODE_HOVERBALL, "hoverball", "Hover-Ball", "Left: create/update hoverball. Right: remove.", "Construction and automation", ToolExtended, ToolExtended, MT_CONSTRAINTS | MT_DEVICE, 2048) \
    X(MODE_UPRIGHT, "keepupright", "Keep Upright", "Left: stabilize orientation. Right: remove.", "Construction and automation", ToolExtended, ToolExtended, MT_CONSTRAINTS | MT_DEVICE, 2048) \
    X(MODE_MAGNET, "magnetise", "Magnetise", "Left: attract nearby physics props. Right: remove.", "Construction and automation", ToolExtended, ToolExtended, MT_CONSTRAINTS | MT_DEVICE, 2048) \
    X(MODE_WEIGHT, "weight", "Weight", "Left: set mass. Right: read mass.", "Physics and appearance", ToolExtended, ToolExtended, MT_NONE, 2048) \
    X(MODE_PHYSICAL, "physicalproperties", "Physical Properties", "Left: set gravity and damping. Right: toggle gravity.", "Physics and appearance", ToolExtended, ToolExtended, MT_NONE, 2048) \
    X(MODE_STACKER, "stacker", "Stacker", "Left: stack copies above a physics prop.", "General tools", ToolExtended, ToolNone, MT_DUPLICATION, 2048) \
    X(MODE_EMITTER, "emitter", "Emitter", "Left: place selected emitter. Right: remove.", "General tools", ToolExtended, ToolExtended, MT_WORLD, 2048) \
    X(MODE_LAMP, "lamp", "Lamp", "Left: place spotlight. Right: remove. Undo supported.", "General tools", ToolExtended, ToolExtended, MT_WORLD, 2048) \
    X(MODE_BUTTON, "button", "Buttons", "Left: press an existing map button.", "General tools", ToolExtended, ToolNone, MT_NONE, 2048) \
    X(MODE_DOOR, "door", "Door", "Left: toggle an existing map door.", "General tools", ToolExtended, ToolNone, MT_NONE, 2048) \
    X(MODE_SCALE, "scale", "Scale", "Tap left: apply size. Tap right: reset. Hold: resize. Reload: cancel.", "Physics and appearance", ToolNone, ToolNone, MT_FRAME, 2048) \
    X(MODE_FREEZE, "freeze", "Freeze", "Left: freeze prop. Right: unfreeze.", "Physics and appearance", ToolExtended, ToolExtended, MT_SIMPLE_PHYS, 2048) \
    X(MODE_GRAVITY, "gravity", "Gravity", "Left: disable gravity. Right: enable gravity.", "Physics and appearance", ToolExtended, ToolExtended, MT_SIMPLE_PHYS, 2048) \
    X(MODE_BRAKE, "brake", "Brake", "Left: stop linear and angular motion.", "Physics and appearance", ToolExtended, ToolExtended, MT_SIMPLE_PHYS, 2048) \
    X(MODE_LAUNCH, "launch", "Launcher", "Left: launch prop. Right: stop motion.", "Physics and appearance", ToolExtended, ToolExtended, MT_SIMPLE_PHYS, 2048) \
    X(MODE_ALIGN, "align", "Align", "Left: level and snap yaw. Right: reset angles.", "Physics and appearance", ToolExtended, ToolExtended, MT_SIMPLE_PHYS, 2048) \
    X(MODE_OPACITY, "opacity", "Opacity", "Left: apply alpha. Right: restore opacity.", "Physics and appearance", ToolExtended, ToolExtended, MT_SIMPLE_PHYS, 2048) \
    X(MODE_DRAG, "drag", "Air Drag", "Left: enable drag. Right: disable drag.", "Physics and appearance", ToolExtended, ToolExtended, MT_SIMPLE_PHYS, 2048) \
    X(MODE_SPIN, "spin", "Spin", "Left: spin prop. Right: stop rotation.", "Physics and appearance", ToolExtended, ToolExtended, MT_SIMPLE_PHYS, 2048) \
    X(MODE_WHEEL, "wheel", "Wheel", "Left: mount wheel. Right: reverse existing wheel.", "Construction and automation", ToolExtended, ToolExtended, MT_CONSTRAINTS | MT_CONSTRUCTION, 2048) \
    X(MODE_NOCOLLIDE, "nocollide", "No Collide", "Left: select two props. Right: restore collisions.", "Construction and automation", ToolExtended, ToolExtended, MT_CONSTRAINTS | MT_CONSTRUCTION | MT_PAIR, 2048) \
    X(MODE_SUSPENSION, "suspension", "Suspension", "Left: select two props. Right: remove suspension.", "Construction and automation", ToolExtended, ToolExtended, MT_CONSTRAINTS | MT_CONSTRUCTION | MT_PAIR, 2048) \
    X(MODE_PRECISION, "precision", "Precision Placement", "Left: select prop, then destination. Right: cancel.", "Construction and automation", ToolExtended, ToolExtended, MT_WORLD | MT_CONSTRUCTION, 2048) \
    X(MODE_COPYPROPERTIES, "copyproperties", "Property Copier", "Right: copy properties. Left: apply properties.", "Construction and automation", ToolExtended, ToolExtended, MT_CONSTRUCTION, 2048) \
    X(MODE_PROXIMITY, "proximity", "Proximity Switch", "Left: attach sensor. Right: remove sensor.", "Construction and automation", ToolExtended, ToolExtended, MT_CONSTRAINTS | MT_CONSTRUCTION, 2048) \
    X(MODE_TIMER, "timer", "Timer", "Left: attach timer. Right: remove timer.", "Construction and automation", ToolExtended, ToolExtended, MT_CONSTRAINTS | MT_CONSTRUCTION, 2048) \
    X(MODE_INSPECT, "inspect", "Inspector", "Left: read entity and physics info. Right: show world bounds.", "Information", ToolInspect, ToolInspect, MT_WORLD, 2048) \
    X(MODE_SKIN, "skin", "Skin", "Left: next model skin. Right: previous skin.", "Appearance", ToolSkin, ToolSkin, MT_NONE, 2048) \
    X(MODE_BODYGROUP, "bodygroup", "Bodygroup", "Left: cycle selected bodygroup. Right: select the next group.", "Appearance", ToolBodygroup, ToolBodygroup, MT_NONE, 2048) \
    X(MODE_MEASURE, "measure", "Point Measurement", "Left: mark first point, then measure. Right or reload: clear.", "Information", ToolMeasure, ToolMeasure, MT_WORLD, 4096) \
    X(MODE_NEXTBOT_SPEED, "nextbot_speed", "NextBot Speed", "Left: apply selected movement speed. Right: restore script default.", "NextBot Tools", ToolNextBot, ToolNextBot, MT_NONE, 2048) \
    X(MODE_NEXTBOT_HEALTH, "nextbot_health", "NextBot Health", "Left: apply selected maximum health. Right: restore script default.", "NextBot Tools", ToolNextBot, ToolNextBot, MT_NONE, 2048) \
    X(MODE_NEXTBOT_BEHAVIOR, "nextbot_behavior", "NextBot Behavior", "Left: apply selected behavior. Right: restore script default.", "NextBot Tools", ToolNextBot, ToolNextBot, MT_NONE, 2048) \
    X(MODE_NEXTBOT_DAMAGE, "nextbot_damage", "NextBot Damage", "Left: apply selected attack damage. Right: restore script default.", "NextBot Tools", ToolNextBot, ToolNextBot, MT_NONE, 2048) \
    X(MODE_NEXTBOT_VOLUME, "nextbot_volume", "NextBot Volume", "Left: apply selected audio volume (%). Right: restore script default.", "NextBot Tools", ToolNextBot, ToolNextBot, MT_NONE, 2048) \
    X(MODE_NEXTBOT_SIZE, "nextbot_size", "NextBot Sprite Size", "Left: apply selected sprite scale (%). Right: restore script default.", "NextBot Tools", ToolNextBot, ToolNextBot, MT_NONE, 2048) \
    X(MODE_REMOTE_CAMERA, "remote_camera", "Remote Camera", "Choose a keypad key. Left: place camera. Right: update an owned camera. Key: toggle view.", "Construction and automation", ToolRemoteCamera, ToolRemoteCamera, MT_NONE | MT_WORLD, 2048) \
    X(MODE_REPAIR, "repair", "Repair", "Left: restore health to living NPCs and damageable props.", "General tools", ToolRepair, ToolNone, MT_NONE, 2048) \
    X(MODE_GHOSTPROP, "ghostprop", "Ghost Prop", "Left: debris collision rules. Right: restore normal prop collisions.", "Physics and appearance", ToolGhostProp, ToolGhostProp, MT_CONSTRAINTS, 2048) \
    X(MODE_SLEEPWAKE, "sleepwake", "Sleep / Wake", "Left: stop and sleep physics. Right: wake physics without unfreezing.", "Physics and appearance", ToolSleepWake, ToolSleepWake, MT_SIMPLE_PHYS, 2048)

#define GABE_MTOOL_ENUM(id,key,title,help,category,primary,secondary,flags,range) id,
enum MultitoolMode_t
{
    GABE_MULTITOOL_MODES(GABE_MTOOL_ENUM)
    MODE_MAX
};
#undef GABE_MTOOL_ENUM
typedef char GabeMToolModeFitsByte[(MODE_MAX <= 256) ? 1 : -1];

struct GabeMToolInfo
{
    const char* key;
    const char* title;
    const char* help;
    const char* category;
    int flags;
    float range;
};

#define GABE_MTOOL_INFO(id,key,title,help,category,primary,secondary,flags,range) {key,title,help,category,flags,(float)range},
static const GabeMToolInfo g_GabeMToolInfo[] =
{
    GABE_MULTITOOL_MODES(GABE_MTOOL_INFO)
};
#undef GABE_MTOOL_INFO

inline bool GabeMToolValid(int mode) { return mode >= 0 && mode < MODE_MAX; }
inline bool GabeMToolHasFlag(int mode, int flag)
{
    return GabeMToolValid(mode) && (g_GabeMToolInfo[mode].flags & flag) != 0;
}
// cbase.h/tier1/strtools.h must precede this header.
inline MultitoolMode_t GabeMToolFindMode(const char* key)
{
    if (!key || !*key) return MODE_MAX;
    for (int i = 0; i < MODE_MAX; ++i)
        if (!Q_stricmp(key, g_GabeMToolInfo[i].key))
            return (MultitoolMode_t)i;
    return MODE_MAX;
}
#endif
