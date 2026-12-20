//===== Copyright (c) 1996-2026 Valve Corporation. All rights reserved. =====//
// 
//
// Purpose: A versatile tool for manipulating entities in various ways.
//
// $NoKeywords: $
//=================================================================//

#include "cbase.h"
#include "gabe_permissions.h"
#include "weapon_hl2mpbasehlmpcombatweapon.h"
#include "explode.h"
#include "hl2_player.h"
#include "game.h"
#include "entityflame.h"
#include "IEffects.h"
#include "beam_shared.h"
#include "GABE_SHARED.H"
#include "in_buttons.h"
#include "imath.h"
#include "baseanimating.h"
#include "vphysics/constraints.h"
#include "rope.h"
#include "props.h"
#include "physics_prop_ragdoll.h"
#include "valve_minmax_off.h"
#include "usermessages.h"
#include "sprite.h"
#include "ai_basenpc.h"
#include "baseflex.h"
#include "vphysics_interface.h"
#include "physics_shared.h"
#include "engine/ivmodelinfo.h"
#include "te_effect_dispatch.h"
#include "gabe_undo.h"
#include "gabe_limits.h"
#include <stdlib.h>
#include <math.h>
#include "filesystem.h"
#include "engine/IEngineSound.h"
#include "recipientfilter.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "memdbgon.h"

using GabeMod::CGabeServerFuncs;

extern IEffects* g_pEffects;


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
class CWeaponMultitool;
static void ResetFaceControllers(CBaseFlex* pFlex);

#define MAX_DUPE_RAGDOLL_BONES 64

ConVar mtool_mode(
	"mtool_mode",
	"remove",          // default
	FCVAR_ARCHIVE,
	"Multitool mode selector"
);

struct ColorPreset
{
	int r, g, b;
	const char* name;
};

BEGIN_STRUCT_LIST(ColorPreset, g_ColorPresets)
STRUCT_ENTRY(255, 0, 0, "Red")
STRUCT_ENTRY(255, 165, 0, "Orange")
STRUCT_ENTRY(255, 255, 0, "Yellow")
STRUCT_ENTRY(0, 255, 0, "Green")
STRUCT_ENTRY(0, 0, 255, "Blue")
STRUCT_ENTRY(75, 0, 130, "Indigo")
STRUCT_ENTRY(128, 0, 128, "Purple")
STRUCT_ENTRY(238, 130, 238, "Violet")
STRUCT_ENTRY(255, 192, 203, "Pink")
STRUCT_ENTRY(0, 0, 0, "Black")
STRUCT_ENTRY(255, 255, 255, "White")
STRUCT_ENTRY(0, 0, 0, "Rainbow")
END_STRUCT_LIST(g_ColorPresets)

const char* g_DecalNames[] =
{
	"YellowBlood",
	"Bigshot",
	"RedGlowFade",
	"BeerSplash",
	"Blood",
	"Scorch",
	"ManhackCut",
	"FadingScorch",
	"Rollermine.Crater",
	"Impact.Concrete",
	"Impact.Metal",
	"Impact.Glass",
	"Impact.Sand"
};
const int DECAL_COUNT = sizeof(g_DecalNames) / sizeof(g_DecalNames[0]);

struct RenderFxEntry
{
	RenderFx_t fx;
	const char* name;
};

RenderFxEntry g_RenderFxModes[] =
{
	{ kRenderFxNone,             "None" },
	{ kRenderFxPulseSlow,        "Pulse Slow" },
	{ kRenderFxPulseFast,        "Pulse Fast" },
	{ kRenderFxPulseSlowWide,    "Pulse Wide" },
	{ kRenderFxFadeSlow,         "Fade Slow" },
	{ kRenderFxFadeFast,         "Fade Fast" },
	{ kRenderFxSolidSlow,        "Solid Slow" },
	{ kRenderFxSolidFast,        "Solid Fast" },
	{ kRenderFxStrobeSlow,       "Strobe Slow" },
	{ kRenderFxStrobeFast,       "Strobe Fast" },
	{ kRenderFxStrobeFaster,     "Strobe Faster" },
	{ kRenderFxFlickerSlow,      "Flicker Slow" },
	{ kRenderFxFlickerFast,      "Flicker Fast" },
	{ kRenderFxNoDissipation,    "No Dissipation" },
	{ kRenderFxDistort,          "Distort" },
	{ kRenderFxHologram,         "Hologram" },
	{ kRenderFxExplode,          "Explode" },
	{ kRenderFxGlowShell,        "Glow Shell" },
	{ kRenderFxClampMinScale,    "Clamp Min Scale" }
};

const int RENDERFX_COUNT = sizeof(g_RenderFxModes) / sizeof(g_RenderFxModes[0]);

class CToolBalloon : public CBaseAnimating
{
public:
	DECLARE_CLASS(CToolBalloon, CBaseAnimating);
	DECLARE_DATADESC();

	void Spawn() override;
	void Precache() override;
	void BalloonThink();

	void SetLift(float flLift)
	{
		m_flLift = flLift;
	}

private:
	float m_flLift;
};

LINK_ENTITY_TO_CLASS(tool_balloon, CToolBalloon);

BEGIN_DATADESC(CToolBalloon)
DEFINE_FIELD(m_flLift, FIELD_FLOAT),
DEFINE_THINKFUNC(BalloonThink),
END_DATADESC()

void CToolBalloon::Precache()
{
	// Replace this with whatever balloon model you actually have.
	PrecacheModel("models/props_junk/watermelon01.mdl");

	BaseClass::Precache();
}

void CToolBalloon::Spawn()
{
	Precache();

	SetModel("models/props_junk/watermelon01.mdl");

	SetSolid(SOLID_VPHYSICS);
	SetMoveType(MOVETYPE_VPHYSICS);

	VPhysicsInitNormal(
		SOLID_VPHYSICS,
		0,
		false
	);

	m_flLift = 300.0f;

	SetThink(&CToolBalloon::BalloonThink);
	SetNextThink(gpGlobals->curtime + 0.02f);
}

void CToolBalloon::BalloonThink()
{
	IPhysicsObject* pPhysics = VPhysicsGetObject();

	if (pPhysics)
	{
		// Apply upward force continuously.
		Vector force(0, 0, m_flLift);

		pPhysics->ApplyForceCenter(force);
		pPhysics->Wake();
	}

	SetNextThink(gpGlobals->curtime + 0.02f);
}

class CRainbowThinker : public CBaseEntity
{
public:
	DECLARE_CLASS(CRainbowThinker, CBaseEntity);
	DECLARE_DATADESC();

	EHANDLE m_hTargetEnt;

	void Spawn()
	{
		SetNextThink(gpGlobals->curtime + 0.05f);
	}

	void Think()
	{
		CBaseEntity* pTarget = m_hTargetEnt;
		if (pTarget)
		{
			float t = gpGlobals->curtime * 2.0f;
			int r = static_cast<int>(sin(t + 0.0f) * 127 + 128);
			int g = static_cast<int>(sin(t + 2.0f) * 127 + 128);
			int b = static_cast<int>(sin(t + 4.0f) * 127 + 128);
			pTarget->SetRenderColor(r, g, b);
			SetNextThink(gpGlobals->curtime + 0.05f);
		}
		else
		{
			UTIL_Remove(this);
		}
	}
};

LINK_ENTITY_TO_CLASS(env_rainbowthink, CRainbowThinker);

BEGIN_DATADESC(CRainbowThinker)
DEFINE_FIELD(m_hTargetEnt, FIELD_EHANDLE),
DEFINE_FUNCTION(Think),
END_DATADESC()

static Vector GetDuplicateSpawnPos(CBasePlayer* pPlayer)
{
	Vector forward;
	pPlayer->EyeVectors(&forward);
	return pPlayer->EyePosition() + forward * 96.0f;
}

class CL_Watermelon : public CBaseAnimating
{
public:
	DECLARE_CLASS(CL_Watermelon, CBaseAnimating);
	DECLARE_DATADESC();

	void Spawn() override;
	void Precache() override;
	void Touch(CBaseEntity* pOther) override;
	void Think() override;
	void UpdateOnRemove()
	{
		if (m_hDynamicLight.Get()) UTIL_Remove(m_hDynamicLight.Get());
		BaseClass::UpdateOnRemove();
	}
	void SetLightColor(int r, int g, int b); // Function to set the light color

private:
	float m_flDamageAmount; // Damage to inflict on NPCs
	CHandle<CBaseEntity> m_hDynamicLight; // Handle to the dynamic light entity
};

LINK_ENTITY_TO_CLASS(l_watermelon, CL_Watermelon);

BEGIN_DATADESC(CL_Watermelon)
DEFINE_FIELD(m_flDamageAmount, FIELD_FLOAT),
DEFINE_FIELD(m_hDynamicLight, FIELD_EHANDLE),
END_DATADESC()

void CL_Watermelon::Precache()
{
	PrecacheModel("models/props_junk/watermelon01.mdl");
	BaseClass::Precache();

	// Precache the burn sound effect
	PrecacheScriptSound("Watermelon.Burn");
}

void CL_Watermelon::Spawn()
{
	Precache();

	SetModel("models/props_junk/watermelon01.mdl");
	SetSolid(SOLID_VPHYSICS);
	SetMoveType(MOVETYPE_VPHYSICS);

	// Initialize physics
	VPhysicsInitNormal(SOLID_VPHYSICS, 0, false);

	// Set the amount of damage the watermelon will inflict
	m_flDamageAmount = 25.0f; // You can adjust the damage amount here

	// Create and configure the dynamic light
	m_hDynamicLight = CreateEntityByName("light_dynamic");
	if (m_hDynamicLight)
	{
		m_hDynamicLight->SetParent(this);
		m_hDynamicLight->SetLocalOrigin(vec3_origin);
		m_hDynamicLight->KeyValue("brightness", "5");  // Adjust brightness as needed
		m_hDynamicLight->KeyValue("distance", "500");  // Adjust light distance as needed
		m_hDynamicLight->Spawn();
	}

	SetThink(&CL_Watermelon::Think);
	SetNextThink(gpGlobals->curtime + 0.1f);
}

void CL_Watermelon::Think()
{
	// Perform any necessary actions
	SetNextThink(gpGlobals->curtime + 0.1f); // Keep thinking
}

void CL_Watermelon::Touch(CBaseEntity* pOther)
{
	if (pOther->IsNPC())
	{
		// Inflict damage on the NPC or player
		CTakeDamageInfo damageInfo(this, this, m_flDamageAmount, DMG_BURN);
		pOther->TakeDamage(damageInfo);
		// Set up the effect data
		CEffectData data;
		data.m_vOrigin = GetAbsOrigin();
		data.m_vNormal = Vector(0, 0, 1);
		data.m_fFlags = 0;
		data.m_nEntIndex = entindex();

		// Dispatch the sparks effect
		DispatchEffect("Sparks", data);
		// Play burn sound effect
		EmitSound("WeaponDissolve.Dissolve");
	}
}

void CL_Watermelon::SetLightColor(int r, int g, int b)
{
	if (m_hDynamicLight)
	{
		m_hDynamicLight->SetRenderColor(r, g, b);
	}
}

static const char* const g_GabeWheelModels[] =
{
	"models/props_vehicles/carparts_wheel01a.mdl", // Car wheel
	"models/props_vehicles/tire001a.mdl", // Small tire
	"models/props_vehicles/tire001b.mdl", // Medium tire
	"models/props_vehicles/tire001c.mdl", // Large tire
	"models/props_junk/sawblade001a.mdl", // Saw blade
	"models/props_c17/oildrum001.mdl", // Oil drum
	"models/props_junk/watermelon01.mdl", // Watermelon
	"models/props_junk/metalbucket01a.mdl", // Metal bucket
	"models/props_junk/propane_tank001a.mdl", // Propane tank
	"models/props_junk/wood_crate001a.mdl", // Wooden crate
	"models/props_c17/FurnitureWashingmachine001a.mdl", // Washing machine
	"models/props_c17/canister01a.mdl", // Gas canister
};
static const char* const GABE_THRUSTER_MODEL = "models/props_c17/canister01a.mdl";

static bool GabeSurfaceModelPose(const char* modelName, const Vector& hit,
	const Vector& normal, bool wheel, Vector& origin, QAngle& angles, int axleOverride = 0)
{
	const int index = modelinfo->GetModelIndex(modelName);
	const model_t* model = index > 0 ? modelinfo->GetModel(index) : NULL;
	if (!model) return false;
	Vector mins, maxs; modelinfo->GetModelBounds(model, mins, maxs);
	Vector size = maxs - mins;
	if (size.x <= 0 || size.y <= 0 || size.z <= 0) return false;
	int axis = 0;
	for (int i = 1; i < 3; ++i)
		if (wheel ? size[i]<size[axis] : size[i]>size[axis]) axis = i;
	if (wheel && axleOverride >= 1 && axleOverride <= 3) axis = axleOverride - 1;
	Vector n = normal; if (VectorNormalize(n) < 0.01f) return false;
	Vector ref = fabsf(n.z) > 0.95f ? Vector(0, 1, 0) : Vector(0, 0, 1);
	Vector tangent = CrossProduct(ref, n); VectorNormalize(tangent);
	if (axis == 0) VectorAngles(n, angles);
	else if (axis == 1) { Vector f = CrossProduct(n, ref); VectorNormalize(f); Vector up = CrossProduct(f, n); VectorNormalize(up); VectorAngles(f, up, angles); }
	else VectorAngles(tangent, n, angles);
	// Center the model on the axle, with its inner face just outside the prop.
	Vector center = (mins + maxs) * 0.5f, offset;
	VectorRotate(center, angles, offset);
	origin = hit + n * (size[axis] * 0.5f + 2.0f) - offset;
	return true;
}

// Direction is evaluated at placement, then stored in prop-local space.
static Vector GabeThrusterDirection(const Vector& normal, int direction)
{
	Vector n = normal; VectorNormalize(n);
	Vector ref = fabsf(n.z) > 0.95f ? Vector(0, 1, 0) : Vector(0, 0, 1);
	Vector up = ref - n * DotProduct(ref, n); VectorNormalize(up);
	Vector right = CrossProduct(up, n); VectorNormalize(right);
	switch (direction)
	{
	case 1: return n;
	case 2: return up;
	case 3: return -up;
	case 4: return right;
	case 5: return -right;
	default: return -n;
	}
}

class CToolThruster : public CBaseAnimating
{
public:
	DECLARE_CLASS(CToolThruster, CBaseAnimating);
	DECLARE_DATADESC();

	void Precache()
	{
		PrecacheModel(GABE_THRUSTER_MODEL);
		PrecacheSound("ambient/gas/cannister_loop.wav");
		BaseClass::Precache();
	}

	void Spawn()
	{
		Precache();

		SetModel(GABE_THRUSTER_MODEL);

		// The canister is visual only.
		// Physics force is applied to the target prop.
		SetSolid(SOLID_NONE);
		SetMoveType(MOVETYPE_NONE);

		m_flForce = 500.0f;
		m_bEnabled = true;
		m_nActivationKey = 0;
		m_nPowerLevel = 0;
		m_hExhaust = NULL;
		m_bExhaustSound = false;
		m_flLastThink = gpGlobals->curtime;

		SetRenderColor(255, 0, 0);

		SetThink(&CToolThruster::ThrusterThink);
		SetNextThink(gpGlobals->curtime + 0.02f);
	}

	void SetupThruster(
		CBaseEntity* pTarget,
		const Vector& vecWorldPos,
		const Vector& vecDirection,
		const Vector& vecVisualOrigin, const QAngle& vecVisualAngles,
		int nPowerLevel)
	{
		if (!pTarget)
			return;

		m_hTarget = pTarget;

		// Store thrust direction relative to the target.
		VectorIRotate(
			vecDirection,
			pTarget->EntityToWorldTransform(),
			m_vecLocalDirection
		);

		VectorNormalize(m_vecLocalDirection);

		VectorITransform(
			vecWorldPos,
			pTarget->EntityToWorldTransform(),
			m_vecLocalOffset
		);

		// Preserve the surface-aligned world pose after parenting.
		SetParent(pTarget);
		SetAbsOrigin(vecVisualOrigin);
		SetAbsAngles(vecVisualAngles);

		SetPowerLevel(nPowerLevel);
	}

	void SetPowerLevel(int nLevel)
	{
		m_nPowerLevel = clamp(nLevel, 0, 2);

		switch (m_nPowerLevel)
		{
		case 0: // LOW - RED
			m_flForce = 5000.0f;
			SetRenderColor(255, 0, 0);
			break;

		case 1: // MEDIUM - GREEN
			m_flForce = 15000.0f;
			SetRenderColor(0, 255, 0);
			break;

		case 2: // HIGH - BLUE
			m_flForce = 40000.0f;
			SetRenderColor(0, 100, 255);
			break;
		}
	}

	// Effects follow the selected thrust vector, not the player's view.
	void SetExhaustActive(bool active)
	{
		static const char* sound = "ambient/gas/cannister_loop.wav";
		if (!active)
		{
			if (m_hExhaust.Get())
			{
				m_hExhaust->AcceptInput("TurnOff", this, this, variant_t(), 0);
				UTIL_Remove(m_hExhaust.Get());
				m_hExhaust = NULL;
			}
			if (m_bExhaustSound)
			{
				enginesound->StopSound(entindex(), CHAN_STATIC, sound);
				m_bExhaustSound = false;
			}
			return;
		}

		if (!m_hExhaust.Get() && m_hTarget.Get())
		{
			Vector dir;
			VectorRotate(m_vecLocalDirection,
				m_hTarget->EntityToWorldTransform(), dir);
			VectorNormalize(dir);
			// Exhaust travels opposite the force applied to the prop.
			Vector exhaustDir = -dir;
			QAngle exhaustAngles;
			VectorAngles(exhaustDir, exhaustAngles);
			Vector nozzle = WorldSpaceCenter() + exhaustDir * 12.0f;
			CBaseEntity* steam = CreateEntityByName("env_steam");
			if (steam)
			{
				steam->SetAbsOrigin(nozzle);
				steam->SetAbsAngles(exhaustAngles);
				steam->KeyValue("Type", "0");
				steam->KeyValue("InitialState", "1");
				steam->KeyValue("Speed", "180");
				steam->KeyValue("StartSize", "6");
				steam->KeyValue("EndSize", "32");
				steam->KeyValue("JetLength", "144");
				steam->KeyValue("SpreadSpeed", "12");
				steam->KeyValue("Rate", "32");
				steam->KeyValue("rendercolor", "210 210 210");
				steam->KeyValue("renderamt", "180");
				if (DispatchSpawn(steam) >= 0)
				{
					steam->SetParent(this);
					steam->SetAbsOrigin(nozzle);
					steam->SetAbsAngles(exhaustAngles);
					steam->Activate();
					m_hExhaust = steam;
				}
			}
		}
		if (!m_bExhaustSound)
		{
			CBroadcastRecipientFilter filter;
			filter.MakeReliable();
			enginesound->EmitSound(filter, entindex(), CHAN_STATIC,
				sound, 0.8f, SNDLVL_75dB, 0, PITCH_NORM);
			m_bExhaustSound = true;
		}
	}

	void UpdateOnRemove() override
	{
		SetExhaustActive(false);
		// Also stop a possibly restored or untracked loop before the edict disappears.
		enginesound->StopSound(entindex(), CHAN_STATIC, "ambient/gas/steam_loop1.wav");
		BaseClass::UpdateOnRemove();
	}

	void OnRestore() override
	{
		BaseClass::OnRestore();
		enginesound->StopSound(entindex(), CHAN_STATIC, "ambient/gas/steam_loop1.wav");
		m_bExhaustSound = false;
	}

	void ThrusterThink()
	{
		CBaseEntity* pTarget = m_hTarget.Get();

		if (!pTarget || !m_hCreator.Get() || !pTarget->VPhysicsGetObject())
		{
			SetExhaustActive(false);
			UTIL_Remove(this);
			return;
		}

		IPhysicsObject* pPhysics =
			pTarget->VPhysicsGetObject();
		const float dt = clamp(gpGlobals->curtime - m_flLastThink, 0.0f, 0.1f);
		m_flLastThink = gpGlobals->curtime;

		const bool firing = pPhysics && m_bEnabled && pPhysics->IsMotionEnabled();
		SetExhaustActive(firing);

		if (firing)
		{
			Vector vecDirection;

			// Rotate thrust direction with the prop.
			VectorRotate(
				m_vecLocalDirection,
				pTarget->EntityToWorldTransform(),
				vecDirection
			);

			Vector vecWorldPos;

			VectorTransform(
				m_vecLocalOffset,
				pTarget->EntityToWorldTransform(),
				vecWorldPos
			);

			// Apply the selected impulse at the actual mounting point.
			Vector vecForce =
				vecDirection * m_flForce * dt;

			pPhysics->ApplyForceOffset(
				vecForce,
				vecWorldPos
			);

			pPhysics->Wake();
		}

		SetNextThink(gpGlobals->curtime + 0.02f);
	}

	EHANDLE m_hCreator;
	int m_nActivationKey;
	void Configure(CBasePlayer* owner, int key, float force)
	{
		m_hCreator = owner; m_nActivationKey = key; m_bEnabled = key == 0;
		if (force > 0) m_flForce = force;
	}
	void Toggle()
	{
		m_bEnabled = !m_bEnabled;
		if (!m_bEnabled) SetExhaustActive(false);
	}

	CBaseEntity* GetTarget()
	{
		return m_hTarget.Get();
	}

private:
	EHANDLE m_hTarget;
	EHANDLE m_hExhaust;
	bool m_bExhaustSound;

	Vector m_vecLocalOffset;
	Vector m_vecLocalDirection;

	float m_flForce, m_flLastThink;
	bool m_bEnabled;
	int m_nPowerLevel;
};

LINK_ENTITY_TO_CLASS(tool_thruster, CToolThruster);

BEGIN_DATADESC(CToolThruster)
DEFINE_FIELD(m_hTarget, FIELD_EHANDLE),
DEFINE_FIELD(m_hExhaust, FIELD_EHANDLE),
DEFINE_FIELD(m_hCreator, FIELD_EHANDLE),
DEFINE_FIELD(m_nActivationKey, FIELD_INTEGER),
DEFINE_FIELD(m_vecLocalOffset, FIELD_VECTOR),
DEFINE_FIELD(m_vecLocalDirection, FIELD_VECTOR),
DEFINE_FIELD(m_flForce, FIELD_FLOAT),
DEFINE_FIELD(m_flLastThink, FIELD_TIME),
DEFINE_FIELD(m_bEnabled, FIELD_BOOLEAN),
DEFINE_FIELD(m_nPowerLevel, FIELD_INTEGER),
DEFINE_THINKFUNC(ThrusterThink),
END_DATADESC()

class CWeaponMultitool : public CBaseHL2MPCombatWeapon
{
public:
	DECLARE_CLASS(CWeaponMultitool, CBaseHL2MPCombatWeapon);
	DECLARE_SERVERCLASS();
	DECLARE_DATADESC();

	CWeaponMultitool();

	virtual void Precache();
	virtual void PrimaryAttack();
	virtual void SecondaryAttack();
	virtual void ItemPostFrame();
	virtual bool Reload() { return false; }
	bool SetToolProperty(const char* property, const char* value);
	void ClearToolConstraints();
	void ClearPointMessages();
	virtual bool Deploy();
	virtual bool Holster(CBaseCombatWeapon *pSwitchingTo = NULL);
	virtual void Drop(const Vector &velocity);
	virtual void UpdateOnRemove();

private:
	void UpdateScaleGesture(CBasePlayer *player);
	void FinishScaleGesture(bool apply);
	EHANDLE m_hScaleTarget;
	float m_flScaleStart, m_flScalePreview, m_flScaleStarted, m_flScaleLast;
	int m_nScaleButton;
	float m_flScaleSetting;
	CBaseEntity* FindEntityInFront();
	void SendHudUpdate();
	void ApplyToolAction(CBaseEntity* pEnt);
	void ShowDistance(CBaseEntity* pEnt);
	void ThrowLightWatermelon();
	void CreateBalloon(CBaseEntity* pTarget);
	void ApplyExtendedTool(CBaseEntity* pEnt, bool secondary);

	int m_nMultitoolMode;
	int m_nColorIndex;
	int m_nDecalIndex;
	EHANDLE m_hConstraintTarget1;
	EHANDLE m_hConstraintTarget2;
	int m_nConstraintType; // BallSocket, Weld, Rope, Slider, Hinge
	float m_flRopeWidth, m_flRopeExtra, m_flSliderTravel;
	int m_nRopeSegments, m_nRopeMaterial;
	int m_nEmitterType;
	float m_flEmitterRate, m_flLampLength, m_flLampWidth;
	int m_iLampRGB;
	Vector m_vecConstraintLocal1;
	void SyncConstraintMode();
	Vector m_vecConstraintPos1;

	int m_nLightWatermelonColor;

	int m_nMaterialIndex;

	CUtlVector<EHANDLE> m_Constraints;
	CUtlVector<EHANDLE> m_PointMessages;


	struct DupedRagdollBone_t
	{
		Vector  localPos;   // offset from entity origin
		QAngle  ang;        // world angles are fine
	};

	struct DupedEntityData_t
	{
		string_t className;
		string_t modelName;

		QAngle   angles;
		color32  color;

		Vector   mins;
		Vector   maxs;

		float    mass;
		bool     valid;

		bool     isRagdoll;
		int      boneCount;

		DupedRagdollBone_t bones[MAX_DUPE_RAGDOLL_BONES];
	};

	int m_nFaceIndex;
	bool m_bCustomFace;
	float m_flFaceWeights[GABE_FACE_COUNT];
	void ApplyCustomFace(CBaseFlex* flex);
	EHANDLE m_hFaceTarget;

	DupedEntityData_t m_DupeData;

	// Balloon lift forces
	float m_BalloonLiftForces[10] = { 100.0f, 200.0f, 300.0f, 400.0f, 500.0f, 600.0f, 700.0f, 800.0f, 900.0f, 1000.0f };
	int m_nBalloonLiftIndex;

	int m_nThrusterPower;
	int m_nThrusterDirection, m_nWheelDirection, m_nWheelModel, m_nWheelAxle;
	int m_nThrusterKey, m_nDeviceKey, m_nLogicKey;
	float m_flThrusterForce, m_flBalloonLift;
	float m_flToolWeight;
	float m_flToolGravity;
	float m_flToolDamping;
	float m_flToolStackCount;
	float m_flToolStackGap;
	float m_flToolMotorSpeed;
	float m_flToolMagnetRadius;
	float m_flToolStrength;
	float m_flHoverOffset;
	float m_flHoverDamping;
	float m_flLaunchSpeed;
	float m_flOpacity;
	char m_szPointMessageText[256];
	float m_flSpinSpeed;
	float m_flWheelSpeed, m_flWheelTorque, m_flSpringLength, m_flSpringDamping;
	float m_flPlacementGap, m_flSensorRadius, m_flTimerInterval;
	Vector m_vecBuildAxis;
	bool m_bCopiedProperties;
	float m_flCopiedMass, m_flCopiedLinearDamping, m_flCopiedAngularDamping;
	bool m_bCopiedGravity;
	color32 m_CopiedColor;
	int m_nCopiedRenderMode;
	void ApplyConstructionTool(CBasePlayer* player, CBaseEntity* ent, const trace_t& tr, bool secondary);


	int m_iCustomRGB, m_iCustomLightRGB;
};

IMPLEMENT_SERVERCLASS_ST(CWeaponMultitool, DT_WeaponMultitool)
END_SEND_TABLE()

LINK_ENTITY_TO_CLASS(weapon_multitool, CWeaponMultitool);
PRECACHE_WEAPON_REGISTER(weapon_multitool);

BEGIN_DATADESC(CWeaponMultitool)
DEFINE_FIELD(m_hConstraintTarget1, FIELD_EHANDLE),
DEFINE_FIELD(m_hConstraintTarget2, FIELD_EHANDLE),
DEFINE_FIELD(m_nConstraintType, FIELD_INTEGER),
DEFINE_FIELD(m_flRopeWidth, FIELD_FLOAT),
DEFINE_FIELD(m_flRopeExtra, FIELD_FLOAT),
DEFINE_FIELD(m_flSliderTravel, FIELD_FLOAT),
DEFINE_FIELD(m_nRopeSegments, FIELD_INTEGER),
DEFINE_FIELD(m_nRopeMaterial, FIELD_INTEGER),
DEFINE_FIELD(m_nEmitterType, FIELD_INTEGER),
DEFINE_FIELD(m_flEmitterRate, FIELD_FLOAT),
DEFINE_FIELD(m_flLampLength, FIELD_FLOAT),
DEFINE_FIELD(m_flLampWidth, FIELD_FLOAT),
DEFINE_FIELD(m_iLampRGB, FIELD_INTEGER),
DEFINE_FIELD(m_vecConstraintLocal1, FIELD_VECTOR),
DEFINE_FIELD(m_nMultitoolMode, FIELD_INTEGER),
DEFINE_FIELD(m_nLightWatermelonColor, FIELD_INTEGER),
DEFINE_FIELD(m_nColorIndex, FIELD_INTEGER),
DEFINE_FIELD(m_nDecalIndex, FIELD_INTEGER),
DEFINE_FIELD(m_nFaceIndex, FIELD_INTEGER),
DEFINE_FIELD(m_bCustomFace, FIELD_BOOLEAN),
DEFINE_ARRAY(m_flFaceWeights, FIELD_FLOAT, GABE_FACE_COUNT),
DEFINE_FIELD(m_nThrusterKey, FIELD_INTEGER),
DEFINE_FIELD(m_nThrusterDirection, FIELD_INTEGER),
DEFINE_FIELD(m_nWheelDirection, FIELD_INTEGER),
DEFINE_FIELD(m_nWheelModel, FIELD_INTEGER),
DEFINE_FIELD(m_nWheelAxle, FIELD_INTEGER),
DEFINE_FIELD(m_nDeviceKey, FIELD_INTEGER),
DEFINE_FIELD(m_nLogicKey, FIELD_INTEGER),
DEFINE_FIELD(m_flThrusterForce, FIELD_FLOAT),
DEFINE_FIELD(m_flBalloonLift, FIELD_FLOAT),
DEFINE_FIELD(m_flToolWeight, FIELD_FLOAT),
DEFINE_FIELD(m_flToolGravity, FIELD_FLOAT),
DEFINE_FIELD(m_flToolDamping, FIELD_FLOAT),
DEFINE_FIELD(m_flToolStackCount, FIELD_FLOAT),
DEFINE_FIELD(m_flToolStackGap, FIELD_FLOAT),
DEFINE_FIELD(m_flToolMotorSpeed, FIELD_FLOAT),
DEFINE_FIELD(m_flToolMagnetRadius, FIELD_FLOAT),
DEFINE_FIELD(m_flToolStrength, FIELD_FLOAT),
DEFINE_FIELD(m_flHoverOffset, FIELD_FLOAT),
DEFINE_FIELD(m_flHoverDamping, FIELD_FLOAT),
DEFINE_FIELD(m_flLaunchSpeed, FIELD_FLOAT),
DEFINE_FIELD(m_flOpacity, FIELD_FLOAT),
DEFINE_FIELD(m_flSpinSpeed, FIELD_FLOAT),
DEFINE_FIELD(m_flWheelSpeed, FIELD_FLOAT),
DEFINE_FIELD(m_flWheelTorque, FIELD_FLOAT),
DEFINE_FIELD(m_flSpringLength, FIELD_FLOAT),
DEFINE_FIELD(m_flSpringDamping, FIELD_FLOAT),
DEFINE_FIELD(m_flPlacementGap, FIELD_FLOAT),
DEFINE_FIELD(m_flSensorRadius, FIELD_FLOAT),
DEFINE_FIELD(m_flTimerInterval, FIELD_FLOAT),
DEFINE_FIELD(m_vecBuildAxis, FIELD_VECTOR),


DEFINE_FIELD(m_iCustomRGB, FIELD_INTEGER),
DEFINE_FIELD(m_iCustomLightRGB, FIELD_INTEGER),
DEFINE_FIELD(m_hFaceTarget, FIELD_EHANDLE),
END_DATADESC()

CWeaponMultitool::CWeaponMultitool()
{
	m_hScaleTarget = NULL;
	m_flScaleStart = m_flScalePreview = m_flScaleSetting = 1.0f;
	m_flScaleStarted = m_flScaleLast = 0.0f;
	m_nScaleButton = 0;
	m_nMultitoolMode = 0;
	m_nColorIndex = 0;
	m_nDecalIndex = 0;
	m_hConstraintTarget1 = NULL;
	m_hConstraintTarget2 = NULL;
	m_nConstraintType = 0;
	m_flRopeWidth = 2; m_flRopeExtra = 8; m_flSliderTravel = 128;
	m_nRopeSegments = 12; m_nRopeMaterial = 0;
	m_nEmitterType = 0; m_flEmitterRate = 20;
	m_flLampLength = 256; m_flLampWidth = 48; m_iLampRGB = 0xFFFFDC;
	m_DupeData.valid = false;
	m_bFiresUnderwater = true;
	m_nLightWatermelonColor = 0;
	m_nMaterialIndex = 0;
	m_nFaceIndex = 0;
	m_bCustomFace = false;
	for (int i = 0; i < GABE_FACE_COUNT; ++i) m_flFaceWeights[i] = 0;
	m_hFaceTarget = nullptr;
	m_nBalloonLiftIndex = 2;
	m_nThrusterKey = m_nDeviceKey = 0; m_nLogicKey = 1;
	m_flThrusterForce = 0; m_flBalloonLift = 300;
	m_flToolWeight = 50;
	m_flToolGravity = 1;
	m_flToolDamping = 0.5;
	m_flToolStackCount = 4;
	m_flToolStackGap = 2;
	m_flToolMotorSpeed = 180;
	m_flToolMagnetRadius = 256;
	m_flToolStrength = 1;
	m_flHoverOffset = 0;
	m_flHoverDamping = 5;
	m_flLaunchSpeed = 600;
	Q_strncpy(m_szPointMessageText, "Customize Me!",
		sizeof(m_szPointMessageText));
	m_flOpacity = 180;
	m_flSpinSpeed = 180;
	m_flWheelSpeed = 360; m_flWheelTorque = 10000;
	m_nThrusterDirection = m_nWheelDirection = m_nWheelModel = m_nWheelAxle = 0;
	m_flSpringLength = 64; m_flSpringDamping = 5;
	m_flPlacementGap = 2; m_flSensorRadius = 128; m_flTimerInterval = 2;
	m_vecBuildAxis.Init(0, 0, 1); m_bCopiedProperties = false;
	m_flCopiedMass = 50; m_flCopiedLinearDamping = m_flCopiedAngularDamping = 0;
	m_bCopiedGravity = true; m_CopiedColor.r = m_CopiedColor.g = m_CopiedColor.b = m_CopiedColor.a = 255;
	m_nCopiedRenderMode = kRenderNormal;


	m_iCustomRGB = m_iCustomLightRGB = -1;
	m_nThrusterPower = 0; // Red / Low
}

enum MultitoolMode_t
{
	MODE_REMOVE = 0,
	MODE_DISTANCE,
	MODE_COLOR,
	MODE_CONSTRAINT,
	MODE_IGNITE,
	MODE_DUPLICATE,
	MODE_EXPLODE,
	MODE_POINTMESSAGE,
	MODE_LIGHT_WATERMELON,
	MODE_DECAL,
	MODE_MATERIAL,
	MODE_FACEPOSER,
	MODE_BALLOON,
	MODE_THRUSTER,
	MODE_ELASTIC,
	MODE_HYDRAULIC,
	MODE_MUSCLE,
	MODE_WINCH,
	MODE_MOTOR,
	MODE_BUOYANCY,
	MODE_HOVERBALL,
	MODE_UPRIGHT,
	MODE_MAGNET,
	MODE_WEIGHT,
	MODE_PHYSICAL,
	MODE_STACKER,
	MODE_EMITTER,
	MODE_LAMP,
	MODE_BUTTON,
	MODE_DOOR,
	MODE_SCALE,
	MODE_FREEZE,
	MODE_GRAVITY,
	MODE_BRAKE,
	MODE_LAUNCH,
	MODE_ALIGN,
	MODE_OPACITY,
	MODE_DRAG,
	MODE_SPIN,
	MODE_WHEEL,
	MODE_NOCOLLIDE,
	MODE_SUSPENSION,
	MODE_PRECISION,
	MODE_COPYPROPERTIES,
	MODE_PROXIMITY,
	MODE_TIMER,
	MODE_MAX
};

static const char* const g_ConstraintAliases[] = { "ballsocket", "weld", "rope", "slider", "hinge" };
static const char* const g_RopeMaterials[] = { "cable/cable.vmt", "cable/rope.vmt", "cable/chain.vmt", "cable/redlaser.vmt", "cable/blue_elec.vmt", "cable/physbeam.vmt", "cable/xbeam.vmt" };
static int ConstraintAlias(const char* mode)
{
	for (int i = 0; i < ARRAYSIZE(g_ConstraintAliases); ++i)
		if (!Q_stricmp(mode, g_ConstraintAliases[i])) return i;
	if (!Q_stricmp(mode, "axis")) return 4;
	return -1;
}
void CWeaponMultitool::SyncConstraintMode()
{
	int type = ConstraintAlias(mtool_mode.GetString());
	if (type < 0 || type == m_nConstraintType) return;
	m_nConstraintType = type;
	m_hConstraintTarget1 = NULL; m_hConstraintTarget2 = NULL;
	SendHudUpdate();
}
MultitoolMode_t StringToMode(const char* psz)
{
	if (!psz || !*psz)
		return MODE_MAX;

	if (!Q_stricmp(psz, "remove")) return MODE_REMOVE;
	if (!Q_stricmp(psz, "distance")) return MODE_DISTANCE;
	if (!Q_stricmp(psz, "color")) return MODE_COLOR;
	if (!Q_stricmp(psz, "constraint") || ConstraintAlias(psz) >= 0) return MODE_CONSTRAINT;
	if (!Q_stricmp(psz, "ignite")) return MODE_IGNITE;
	if (!Q_stricmp(psz, "duplicate")) return MODE_DUPLICATE;
	if (!Q_stricmp(psz, "explode")) return MODE_EXPLODE;
	if (!Q_stricmp(psz, "pointmessage")) return MODE_POINTMESSAGE;
	if (!Q_stricmp(psz, "light_watermelon")) return MODE_LIGHT_WATERMELON;
	if (!Q_stricmp(psz, "decal")) return MODE_DECAL;
	if (!Q_stricmp(psz, "material")) return MODE_MATERIAL;
	if (!Q_stricmp(psz, "faceposer")) return MODE_FACEPOSER;
	if (!Q_stricmp(psz, "balloon")) return MODE_BALLOON;
	if (!Q_stricmp(psz, "thruster")) return MODE_THRUSTER;

	if (!Q_stricmp(psz, "elastic")) return MODE_ELASTIC;
	if (!Q_stricmp(psz, "hydraulic")) return MODE_HYDRAULIC;
	if (!Q_stricmp(psz, "muscle")) return MODE_MUSCLE;
	if (!Q_stricmp(psz, "winch")) return MODE_WINCH;
	if (!Q_stricmp(psz, "motor")) return MODE_MOTOR;
	if (!Q_stricmp(psz, "buoyancy")) return MODE_BUOYANCY;
	if (!Q_stricmp(psz, "hoverball")) return MODE_HOVERBALL;
	if (!Q_stricmp(psz, "keepupright")) return MODE_UPRIGHT;
	if (!Q_stricmp(psz, "magnetise")) return MODE_MAGNET;
	if (!Q_stricmp(psz, "weight")) return MODE_WEIGHT;
	if (!Q_stricmp(psz, "physicalproperties")) return MODE_PHYSICAL;
	if (!Q_stricmp(psz, "stacker")) return MODE_STACKER;
	if (!Q_stricmp(psz, "emitter")) return MODE_EMITTER;
	if (!Q_stricmp(psz, "lamp")) return MODE_LAMP;
	if (!Q_stricmp(psz, "button")) return MODE_BUTTON;
	if (!Q_stricmp(psz, "door")) return MODE_DOOR;

	if (!Q_stricmp(psz, "freeze")) return MODE_FREEZE;
	if (!Q_stricmp(psz, "gravity")) return MODE_GRAVITY;
	if (!Q_stricmp(psz, "brake")) return MODE_BRAKE;
	if (!Q_stricmp(psz, "launch")) return MODE_LAUNCH;
	if (!Q_stricmp(psz, "align")) return MODE_ALIGN;
	if (!Q_stricmp(psz, "opacity")) return MODE_OPACITY;
	if (!Q_stricmp(psz, "drag")) return MODE_DRAG;
	if (!Q_stricmp(psz, "spin")) return MODE_SPIN;
	if (!Q_stricmp(psz, "wheel")) return MODE_WHEEL;
	if (!Q_stricmp(psz, "nocollide")) return MODE_NOCOLLIDE;
	if (!Q_stricmp(psz, "suspension")) return MODE_SUSPENSION;
	if (!Q_stricmp(psz, "precision")) return MODE_PRECISION;
	if (!Q_stricmp(psz, "copyproperties")) return MODE_COPYPROPERTIES;
	if (!Q_stricmp(psz, "proximity")) return MODE_PROXIMITY;
	if (!Q_stricmp(psz, "timer")) return MODE_TIMER;
	if (!Q_stricmp(psz, "scale")) return MODE_SCALE;
	return MODE_MAX;
}


bool GabeMultitool_SelectMode(const char* mode)
{
	const MultitoolMode_t selected = StringToMode(mode);
	if (selected == MODE_MAX)
	{
		Warning("[Multitool] Unknown mode: '%s'\n", mode ? mode : "(null)");
		return false;
	}
	mtool_mode.SetValue(mode);
	Msg("[Multitool] Server selected '%s' (ID %d)\n", mode, (int)selected);
	return true;
}

// Extended sandbox tools. Each persistent device is an undoable server entity.

 // Generated collision meshes are owned until the physics environment is destroyed.
struct GabeScaledCollide
{
    const CPhysCollide *original;
    CPhysCollide *scaled;
    float scale;
};
static CUtlVector<GabeScaledCollide> g_GabeScaledCollides;

void GabeScaleShutdown()
{
    for (int i = 0; i < g_GabeScaledCollides.Count(); ++i)
        physcollision->DestroyCollide(g_GabeScaledCollides[i].scaled);
    g_GabeScaledCollides.Purge();
}

static bool GabeScaleProp(CBaseAnimating *ent, float scale)
{
    IPhysicsObject *old = ent->VPhysicsGetObject();
    if (!old || old->IsStatic() || old->IsTrigger() || old->IsFluid() ||
        old->IsAttachedToConstraint(false) || old->GetShadowController() ||
        (old->GetGameFlags() & (FVPHYSICS_PLAYER_HELD | FVPHYSICS_MULTIOBJECT_ENTITY |
            FVPHYSICS_PART_OF_RAGDOLL | FVPHYSICS_CONSTRAINT_STATIC)))
        return false;
    IPhysicsObject *objects[2];
    if (ent->VPhysicsGetObjectList(objects, 2) != 1 || !old->GetCollide())
        return false;

    const CPhysCollide *original = old->GetCollide();
    float previous = 1.0f;
    for (int i = 0; i < g_GabeScaledCollides.Count(); ++i)
    {
        if (g_GabeScaledCollides[i].scaled == original)
        {
            previous = g_GabeScaledCollides[i].scale;
            original = g_GabeScaledCollides[i].original;
            break;
        }
    }
    if (previous == scale)
    {
        ent->SetModelScale(scale, 0.0f);
        return true;
    }

    const CPhysCollide *collision = original;
    if (scale != 1.0f)
    {
        collision = NULL;
        for (int i = 0; i < g_GabeScaledCollides.Count(); ++i)
            if (g_GabeScaledCollides[i].original == original &&
                g_GabeScaledCollides[i].scale == scale)
                collision = g_GabeScaledCollides[i].scaled;

        if (!collision)
        {
            if (g_GabeScaledCollides.Count() >= 256)
                return false;
            ICollisionQuery *query = physcollision->CreateQueryModel(const_cast<CPhysCollide *>(original));
            if (!query)
                return false;
            CUtlVector<CPhysConvex *> hulls;
            bool valid = query->ConvexCount() > 0 && query->ConvexCount() <= 256;
            for (int c = 0; valid && c < query->ConvexCount(); ++c)
            {
                int count = query->TriangleCount(c);
                if (count < 4 || count > 8192) { valid = false; break; }
                CUtlVector<Vector> vertices;
                CUtlVector<Vector *> pointers;
                vertices.SetCount(count * 3);
                pointers.SetCount(count * 3);
                for (int t = 0; t < count; ++t)
                    query->GetTriangleVerts(c, t, &vertices[t * 3]);
                for (int v = 0; v < vertices.Count(); ++v)
                {
                    vertices[v] *= scale;
                    pointers[v] = &vertices[v];
                }
                CPhysConvex *hull = physcollision->ConvexFromVerts(pointers.Base(), pointers.Count());
                if (!hull) { valid = false; break; }
                hulls.AddToTail(hull);
            }
            physcollision->DestroyQueryModel(query);
            if (!valid)
            {
                for (int i = 0; i < hulls.Count(); ++i)
                    physcollision->ConvexFree(hulls[i]);
                return false;
            }
            convertconvexparams_t conversion;
            conversion.Defaults();
            conversion.buildDragAxisAreas = true;
            CPhysCollide *built = physcollision->ConvertConvexToCollideParams(hulls.Base(), hulls.Count(), conversion);
            if (!built) return false;
            GabeScaledCollide entry;
            entry.original = original;
            entry.scaled = built;
            entry.scale = scale;
            g_GabeScaledCollides.AddToTail(entry);
            collision = built;
        }
    }

    Vector position, velocity;
    QAngle angles;
    AngularImpulse angular;
    old->GetPosition(&position, &angles);
    old->GetVelocity(&velocity, &angular);
    const float ratio = scale / previous;
    objectparams_t params = g_PhysDefaultObjectParams;
    params.mass = clamp(old->GetMass() * ratio * ratio * ratio, 0.1f, 50000.0f);
    old->GetDamping(&params.damping, &params.rotdamping);
    params.volume = physcollision->CollideVolume(const_cast<CPhysCollide *>(collision));
    params.pGameData = ent;
    params.pName = "Gabe scaled prop";
    params.enableCollisions = false;
    IPhysicsObject *replacement = physenv->CreatePolyObject(collision, old->GetMaterialIndex(), position, angles, &params);
    if (!replacement) return false;

    const bool motion = old->IsMotionEnabled();
    const bool asleep = old->IsAsleep();
    const bool collisions = old->IsCollisionEnabled();
    replacement->SetGameFlags(old->GetGameFlags() & ~FVPHYSICS_PENETRATING);
    replacement->SetGameIndex(old->GetGameIndex());
    replacement->SetCallbackFlags(old->GetCallbackFlags());
    replacement->SetContents(old->GetContents());
    replacement->EnableGravity(old->IsGravityEnabled());
    replacement->EnableDrag(old->IsDragEnabled());
    ent->VPhysicsDestroyObject();
    ent->VPhysicsSetObject(replacement);
    ent->SetModelScale(scale, 0.0f);
    replacement->EnableCollisions(collisions);
    replacement->EnableMotion(motion);
    if (motion)
        replacement->SetVelocity(&velocity, &angular);
    if (asleep || !motion) replacement->Sleep();
    else replacement->Wake();
    return true;
}

ConVar mtool_scale("mtool_scale", "1", FCVAR_ARCHIVE, "Prop model and VPhysics scale", true, 0.1f, true, 20.0f);
ConVar mtool_weight("mtool_weight", "50", FCVAR_ARCHIVE, "Mass in kg", true, 1, true, 5000);
ConVar mtool_gravity("mtool_gravity", "1", FCVAR_ARCHIVE, "Gravity for physical properties tool");
ConVar mtool_damping("mtool_damping", "0.5", FCVAR_ARCHIVE, "Linear/angular damping", true, 0, true, 20);
ConVar mtool_stack_count("mtool_stack_count", "4", FCVAR_ARCHIVE, "Number of stacked copies", true, 1, true, 12);
ConVar mtool_stack_gap("mtool_stack_gap", "2", FCVAR_ARCHIVE, "Stack clearance", true, 1, true, 128);
ConVar mtool_motor_speed("mtool_motor_speed", "180", FCVAR_ARCHIVE, "Motor target angular velocity", true, -720, true, 720);
ConVar mtool_magnet_radius("mtool_magnet_radius", "256", FCVAR_ARCHIVE, "Magnet radius", true, 32, true, 512);
ConVar mtool_device_strength("mtool_device_strength", "1", FCVAR_ARCHIVE, "Force device strength", true, 0.1, true, 4);

static bool ExtendedPhysicsTarget(CBaseEntity* e)
{
	return e && !e->IsWorld() && !e->IsPlayer() && !e->IsNPC() &&
		e->GetMoveType() == MOVETYPE_VPHYSICS && e->VPhysicsGetObject();
}

class CMultitoolDevice : public CBaseEntity
{
public:
	DECLARE_CLASS(CMultitoolDevice, CBaseEntity);
	DECLARE_DATADESC();
	EHANDLE m_hA, m_hB, m_hCreator;
	int m_Mode;
	float m_Length, m_Height, m_Start;
	bool m_bReverse;
	bool m_bDisabled;
	int m_nActivationKey;
	float m_flStrength, m_flMotorSpeed, m_flMagnetRadius, m_flHoverDamping;
	Vector m_LocalA, m_LocalB;
	QAngle m_Angles;
	void Spawn() override
	{
		SetSolid(SOLID_NONE); SetMoveType(MOVETYPE_NONE);
		AddEffects(EF_NODRAW);
		SetThink(&CMultitoolDevice::DeviceThink);
		SetNextThink(gpGlobals->curtime + 0.05f);
	}
	void DeviceThink()
	{
		CBaseEntity* a = m_hA.Get(); CBaseEntity* b = m_hB.Get();
		if (!m_hCreator.Get() || !ExtendedPhysicsTarget(a) ||
			(m_Mode <= MODE_WINCH && !ExtendedPhysicsTarget(b)))
		{
			UTIL_Remove(this); return;
		}
		IPhysicsObject* pa = a->VPhysicsGetObject();
		if (m_bDisabled) { SetNextThink(gpGlobals->curtime + 0.05f); return; }
		const float strength = m_flStrength;
		const float mass = pa->GetMass();
		Vector v; AngularImpulse av; pa->GetVelocity(&v, &av);
		if (m_Mode <= MODE_WINCH)
		{
			IPhysicsObject* pb = b->VPhysicsGetObject();
			Vector x, y, vb; pa->LocalToWorld(&x, m_LocalA); pb->LocalToWorld(&y, m_LocalB);
			pb->GetVelocity(&vb, NULL);
			Vector dir = y - x; float len = VectorNormalize(dir);
			float rest = m_Length;
			if (m_Mode == MODE_HYDRAULIC) rest *= m_bReverse ? 1.75f : 0.55f;
			if (m_Mode == MODE_MUSCLE) rest *= 1.0f + 0.3f * sinf((gpGlobals->curtime - m_Start) * 3.0f);
			if (m_Mode == MODE_WINCH)
			{
				m_Length = clamp(m_Length + (m_bReverse ? 1.5f : -1.5f), 16.0f, 2048.0f);
				rest = m_Length;
			}
			float error = len - rest;
			if (m_Mode != MODE_WINCH || error > 0)
			{
				float reducedMass = mass * pb->GetMass() / MAX(1.0f, mass + pb->GetMass());
				float force = clamp((error * 18.0f + DotProduct(vb - v, dir) * 5.0f) * reducedMass * strength,
					-reducedMass * 2500.0f, reducedMass * 2500.0f);
				pa->ApplyForceOffset(dir * force, x); pb->ApplyForceOffset(-dir * force, y);
				pa->Wake(); pb->Wake();
			}
		}
		else if (m_Mode == MODE_MOTOR || m_Mode == MODE_UPRIGHT)
		{
			QAngle ang; pa->GetPosition(NULL, &ang);
			Vector torque;
			if (m_Mode == MODE_MOTOR)
			{
				Vector axis; AngleVectors(ang, NULL, NULL, &axis);
				// Angular velocity is in physics local space; drive local Z.
				torque = axis * clamp((m_flMotorSpeed - av.z) * mass * strength, -mass * 2000.0f, mass * 2000.0f);
			}
			else
			{
				Vector up, desiredUp; AngleVectors(ang, NULL, NULL, &up); AngleVectors(m_Angles, NULL, NULL, &desiredUp);
				Vector axis = CrossProduct(up, desiredUp);
				Vector worldAV; VectorRotate(av, ang, worldAV);
				torque = (axis * 1000.0f - worldAV * 2.0f) * mass * strength;
			}
			pa->ApplyTorqueCenter(torque); pa->Wake();
		}
		else if (m_Mode == MODE_HOVERBALL || m_Mode == MODE_BUOYANCY)
		{
			static ConVarRef gravity("sv_gravity");
			float g = gravity.IsValid() ? gravity.GetFloat() : 600.0f;
			if (m_Mode == MODE_HOVERBALL || (UTIL_PointContents(a->WorldSpaceCenter()) & CONTENTS_WATER))
			{
				if (!pa->IsMotionEnabled()) { SetNextThink(gpGlobals->curtime + 0.05f); return; }
				Vector pos; pa->GetPosition(&pos, NULL);
				// Gravity compensation is independent of spring strength.
				const float error = clamp(m_Height - pos.z, -256.0f, 256.0f);
				const float k = 8.0f * clamp(strength, 0.1f, 4.0f);
				const float damping = MAX(2.0f * sqrtf(k), m_flHoverDamping);
				const float correction = m_Mode == MODE_HOVERBALL ? error * k - v.z * damping : 150.0f * strength - v.z * 5.0f;
				const float lift = (pa->IsGravityEnabled() ? g : 0.0f) + clamp(correction, -1200.0f, 1200.0f);
				pa->ApplyForceCenter(Vector(0, 0, mass * lift)); pa->Wake();
			}
		}
		else if (m_Mode == MODE_MAGNET)
		{
			float radius = m_flMagnetRadius;
			CBaseEntity* e = NULL; int count = 0;
			while ((e = gEntList.FindEntityInSphere(e, a->WorldSpaceCenter(), radius)) != NULL && count < 32)
			{
				if (e == a || !ExtendedPhysicsTarget(e)) continue;
				IPhysicsObject* phys = e->VPhysicsGetObject();
				if (!phys->IsMotionEnabled()) continue;
				Vector dir = a->WorldSpaceCenter() - e->WorldSpaceCenter(); float dist = VectorNormalize(dir);
				if (dist < 8.0f) continue;
				phys->ApplyForceCenter(dir * phys->GetMass() * 600.0f * strength * (1.0f - dist / radius));
				phys->Wake(); ++count;
			}
		}
		SetNextThink(gpGlobals->curtime + 0.05f);
	}
};
LINK_ENTITY_TO_CLASS(gabe_multitool_device, CMultitoolDevice);
BEGIN_DATADESC(CMultitoolDevice)
DEFINE_FIELD(m_hA, FIELD_EHANDLE), DEFINE_FIELD(m_hB, FIELD_EHANDLE),
DEFINE_FIELD(m_hCreator, FIELD_EHANDLE), DEFINE_FIELD(m_Mode, FIELD_INTEGER),
DEFINE_FIELD(m_Length, FIELD_FLOAT), DEFINE_FIELD(m_Height, FIELD_FLOAT),
DEFINE_FIELD(m_Start, FIELD_TIME), DEFINE_FIELD(m_bReverse, FIELD_BOOLEAN),
DEFINE_FIELD(m_bDisabled, FIELD_BOOLEAN), DEFINE_FIELD(m_nActivationKey, FIELD_INTEGER),
DEFINE_FIELD(m_flHoverDamping, FIELD_FLOAT),
DEFINE_FIELD(m_flStrength, FIELD_FLOAT), DEFINE_FIELD(m_flMotorSpeed, FIELD_FLOAT), DEFINE_FIELD(m_flMagnetRadius, FIELD_FLOAT),
DEFINE_FIELD(m_LocalA, FIELD_VECTOR), DEFINE_FIELD(m_LocalB, FIELD_VECTOR),
DEFINE_FIELD(m_Angles, FIELD_VECTOR), DEFINE_THINKFUNC(DeviceThink),
END_DATADESC()

BEGIN_LIST(g_szModeNames)
LIST_ENTRY(Remove),
LIST_ENTRY(Distance),
LIST_ENTRY(Color),
LIST_ENTRY(Constraints),
LIST_ENTRY(Ignite),
LIST_ENTRY(Duplicate),
LIST_ENTRY(Explode),
LIST_ENTRY(Point_Message),
LIST_ENTRY(Light_Watermelon),
LIST_ENTRY(Decal),
LIST_ENTRY(Render_FX),
LIST_ENTRY(Faceposer_NPCs)
LIST_ENTRY(Balloon),
LIST_ENTRY(Thruster),
LIST_ENTRY(Elastic),
LIST_ENTRY(Hydraulics),
LIST_ENTRY(Muscle),
LIST_ENTRY(Winch),
LIST_ENTRY(Motor),
LIST_ENTRY(Buoyancy),
LIST_ENTRY(Hover_Ball),
LIST_ENTRY(Keep_Upright),
LIST_ENTRY(Magnetise),
LIST_ENTRY(Weight),
LIST_ENTRY(Physical_Properties),
LIST_ENTRY(Stacker),
LIST_ENTRY(Emitter),
LIST_ENTRY(Lamp),
LIST_ENTRY(Buttons),
LIST_ENTRY(Door),
LIST_ENTRY(Scale),
LIST_ENTRY(FREEZE),
LIST_ENTRY(GRAVITY),
LIST_ENTRY(BRAKE),
LIST_ENTRY(LAUNCH),
LIST_ENTRY(ALIGN),
LIST_ENTRY(OPACITY),
LIST_ENTRY(DRAG),
LIST_ENTRY(SPIN)
END_LIST(g_szModeNames)

BEGIN_LIST(g_szConstraintTypes)
LIST_ENTRY(BallSocket),
LIST_ENTRY(Weld),
LIST_ENTRY(Rope),
LIST_ENTRY(Slider),
LIST_ENTRY(Hinge)
END_LIST(g_szConstraintTypes)

CBaseEntity* CWeaponMultitool::FindEntityInFront()
{
	if (!ToBasePlayer(GetOwner())) return NULL;
	trace_t tr;
	Vector start = GetOwner()->EyePosition();
	Vector forward;
	ToBasePlayer(GetOwner())->EyeVectors(&forward);

	UTIL_TraceLine(start, start + forward * 2000, MASK_SOLID, GetOwner(), COLLISION_GROUP_NONE, &tr);
	return tr.m_pEnt;
}

bool CWeaponMultitool::Deploy()
{
	bool result = BaseClass::Deploy();
	MultitoolMode_t selected = StringToMode(mtool_mode.GetString());
	if (selected != MODE_MAX) m_nMultitoolMode = selected;
	SyncConstraintMode();
	Msg("[Multitool] Deploy: cvar=%s, ID=%d\n", mtool_mode.GetString(), m_nMultitoolMode);
	SendHudUpdate();
	return result;
}

void CWeaponMultitool::Precache()
{
	BaseClass::Precache();
	for (int i = 0; i < ARRAYSIZE(g_RopeMaterials); ++i) PrecacheModel(g_RopeMaterials[i]);
	for (int i = 0; i < ARRAYSIZE(g_GabeWheelModels); ++i)
		if (filesystem->FileExists(g_GabeWheelModels[i], "GAME")) PrecacheModel(g_GabeWheelModels[i]);
	PrecacheModel(GABE_THRUSTER_MODEL);
}

void CWeaponMultitool::PrimaryAttack()
{
	CBasePlayer* pPermissionPlayer = ToBasePlayer(GetOwner());
	if (!GabePermissionAllowed(pPermissionPlayer, sbox_multitool, "Multitool")) return;
	if ((m_nMultitoolMode == MODE_DUPLICATE || m_nMultitoolMode == MODE_STACKER) && !GabePermissionAllowed(pPermissionPlayer, sbox_duplication, "Duplication")) return;
	if ((m_nMultitoolMode == MODE_CONSTRAINT || (m_nMultitoolMode >= MODE_ELASTIC && m_nMultitoolMode <= MODE_MAGNET)) && !GabePermissionAllowed(pPermissionPlayer, sbox_constraints, "Constraints")) return;

	CBaseEntity* pEnt = FindEntityInFront();
	if (!pEnt || pEnt == GetOwner())
		return;

	ApplyToolAction(pEnt);

	CBasePlayer* pPlayer = ToBasePlayer(GetOwner());
	if (!pPlayer)
		return;

	int r = random->RandomInt(1, 2);

	char snd[128];
	Q_snprintf(snd, sizeof(snd), "multitool/airboat_gun_lastshot%d.wav", r);

	PrecacheSound(snd);
	EmitSound(snd);

	trace_t tr;
	Vector vecStart = pPlayer->EyePosition();
	Vector vecForward;
	pPlayer->EyeVectors(&vecForward);
	Vector vecEnd = vecStart + vecForward * 2048;

	UTIL_TraceLine(vecStart, vecEnd, MASK_SOLID, pPlayer, COLLISION_GROUP_NONE, &tr);

	PrecacheModel("effects/tool_tracer.vmt");
	CBeam* pBeam = CBeam::BeamCreate("effects/tool_tracer.vmt", 5);
	if (pBeam)
	{
		pBeam->PointEntInit(tr.endpos, this);
		pBeam->SetEndAttachment(1);
		pBeam->SetBrightness(255);
		pBeam->SetColor(255, 255, 255);
		pBeam->RelinkBeam();
		pBeam->LiveForTime(0.1);
	}

	CSingleUserRecipientFilter filter(pPlayer);
	filter.MakeReliable();

	CSprite* pSprite = CSprite::SpriteCreate("sprites/select_dot.vmt", tr.endpos, false);
	if (pSprite)
	{
		// align to surface
		QAngle ang;
		VectorAngles(tr.plane.normal, ang);

		pSprite->SetAbsAngles(ang);

		// push slightly off surface to avoid z-fighting
		pSprite->SetAbsOrigin(tr.endpos + tr.plane.normal * 0.5f);

		// visuals
		pSprite->SetScale(0.5f);
		pSprite->SetBrightness(255);
		pSprite->SetColor(255, 255, 255);

		// make it fade quickly like a tracer
		pSprite->FadeAndDie(0.1f);
	}

	if (tr.fraction < 1.0f)
	{
		g_pEffects->Sparks(tr.endpos, 1, 1);
	}

	SendWeaponAnim(ACT_VM_PRIMARYATTACK);

	m_flNextPrimaryAttack = gpGlobals->curtime + 0.15f;
}

void CWeaponMultitool::SecondaryAttack()
{
	CBasePlayer* pPermissionPlayer = ToBasePlayer(GetOwner());
	if (!GabePermissionAllowed(pPermissionPlayer, sbox_multitool, "Multitool")) return;
	if ((m_nMultitoolMode == MODE_DUPLICATE || m_nMultitoolMode == MODE_STACKER) && !GabePermissionAllowed(pPermissionPlayer, sbox_duplication, "Duplication")) return;
	if ((m_nMultitoolMode == MODE_CONSTRAINT || (m_nMultitoolMode >= MODE_ELASTIC && m_nMultitoolMode <= MODE_MAGNET)) && !GabePermissionAllowed(pPermissionPlayer, sbox_constraints, "Constraints")) return;

	CBasePlayer* pPlayer = ToBasePlayer(GetOwner());
	if (!pPlayer)
		return;

	if (m_nMultitoolMode == MODE_CONSTRAINT)
	{
		if (m_hConstraintTarget1)
		{
			m_hConstraintTarget1 = NULL;
			m_hConstraintTarget2 = NULL;
			CGabeServerFuncs::HudText(pPlayer, "Constraint selection cancelled.", 255, 200, 100);
		}
		else
			ClearToolConstraints();
		m_flNextSecondaryAttack = gpGlobals->curtime + 0.3f;
		return;
	}
	if (m_nMultitoolMode == MODE_POINTMESSAGE)
	{
		ClearPointMessages();
		m_flNextSecondaryAttack = gpGlobals->curtime + 0.3f;
		return;
	}
	if (m_nMultitoolMode == MODE_FACEPOSER)
	{
		CBaseFlex* flex = dynamic_cast<CBaseFlex*>(FindEntityInFront());
		if (flex && !flex->IsPlayer() && flex->GetNumFlexControllers() > 0)
		{
			m_hFaceTarget = flex;
			if (m_bCustomFace) ApplyCustomFace(flex);
			CGabeServerFuncs::HudText(pPlayer, "Face selected. Hold Q to edit.", 150, 255, 150);
		}
		m_flNextSecondaryAttack = gpGlobals->curtime + 0.3f;
		return;
	}
	if (m_nMultitoolMode >= MODE_ELASTIC && m_nMultitoolMode < MODE_MAX)
	{
		ApplyExtendedTool(FindEntityInFront(), true);
		m_flNextSecondaryAttack = gpGlobals->curtime + 0.3f;
		return;
	}

	if (m_nMultitoolMode == MODE_DUPLICATE)
	{

		CBaseEntity* pEnt = FindEntityInFront();

		if (!pEnt)
		{
			Warning("[Duplicator] could not copy whatever's in-front!\n");
			return;
		}

		if (pEnt->GetClassname() && (Q_stricmp(pEnt->GetClassname(), "prop_vehicle_jeep") == 0 || Q_stricmp(pEnt->GetClassname(), "prop_vehicle_airboat") == 0))
		{
			pEnt->AddTimedOverlay("Cannot dupe vehicles, sorry!", 2);
			return;
		}

		if (pEnt->IsWorld())
		{
			CGabeServerFuncs::HudText(pPlayer, "Nothing to copy.", 255, 100, 100);
			return;
		}

		// -----------------------------------------
		// Base info (always safe)
		// -----------------------------------------
		m_DupeData.className = AllocPooledString(pEnt->GetClassname());
		m_DupeData.modelName = pEnt->GetModelName();
		m_DupeData.angles = pEnt->GetAbsAngles();
		m_DupeData.color = pEnt->GetRenderColor();
		m_DupeData.valid = true;

		// -----------------------------------------
		// Collision bounds (SAFE)
		// -----------------------------------------
		if (pEnt->CollisionProp())
		{
			m_DupeData.mins = pEnt->CollisionProp()->OBBMins();
			m_DupeData.maxs = pEnt->CollisionProp()->OBBMaxs();
		}
		else
		{
			m_DupeData.mins = Vector(-8, -8, -8);
			m_DupeData.maxs = Vector(8, 8, 8);
		}

		// -----------------------------------------
		// Physics mass (SAFE)
		// -----------------------------------------
		m_DupeData.mass = 0.0f;

		IPhysicsObject* pPhys = pEnt->VPhysicsGetObject();
		if (pPhys)
		{
			m_DupeData.mass = pPhys->GetMass();
		}

		// -----------------------------------------
		// Ragdoll handling (SAFE)
		// -----------------------------------------
		m_DupeData.isRagdoll = false;
		m_DupeData.boneCount = 0;

		CBaseAnimating* pAnim = pEnt->GetBaseAnimating();

		if (pAnim && pAnim->IsRagdoll())
		{
			CRagdollProp* ragdollProp =
				dynamic_cast<CRagdollProp*>(pAnim);

			if (ragdollProp)
			{
				ragdoll_t* pRagdoll =
					ragdollProp->GetRagdoll();

				if (pRagdoll && pRagdoll->listCount > 0)
				{
					m_DupeData.isRagdoll = true;

					Vector baseOrigin =
						pEnt->GetAbsOrigin();

					m_DupeData.boneCount =
						MIN(pRagdoll->listCount,
							MAX_DUPE_RAGDOLL_BONES);

					for (int i = 0;
						i < m_DupeData.boneCount;
						i++)
					{
						IPhysicsObject* pBonePhys =
							pRagdoll->list[i].pObject;

						if (pBonePhys)
						{
							Vector worldPos;
							QAngle worldAng;

							pBonePhys->GetPosition(
								&worldPos,
								&worldAng
							);

							m_DupeData.bones[i].localPos =
								worldPos - baseOrigin;

							m_DupeData.bones[i].ang =
								worldAng;
						}
					}
				}
			}
		}

		// -----------------------------------------
		// Success feedback
		// -----------------------------------------
		CGabeServerFuncs::HudText(
			pPlayer,
			UTIL_VarArgs(
				"Copied: %s",
				STRING(m_DupeData.className)
			),
			150, 255, 150
		);
	}

	else if (m_nMultitoolMode == MODE_THRUSTER)
	{
		if (!(pPlayer->m_afButtonPressed & IN_ATTACK2)) return;
		Vector forward; pPlayer->EyeVectors(&forward);
		trace_t tr; UTIL_TraceLine(pPlayer->EyePosition(), pPlayer->EyePosition() + forward * 2000,
			MASK_SOLID, pPlayer, COLLISION_GROUP_NONE, &tr);
		CToolThruster* best = NULL; float bestDist = 96.0f * 96.0f;
		CBaseEntity* e = NULL;
		while ((e = gEntList.FindEntityByClassname(e, "tool_thruster")) != NULL)
		{
			CToolThruster* d = static_cast<CToolThruster*>(e);
			if (d->IsMarkedForDeletion() || d->m_hCreator.Get() != pPlayer) continue;
			if (tr.m_pEnt != d && tr.m_pEnt != d->GetTarget()) continue;
			float dist = (d->GetAbsOrigin() - tr.endpos).LengthSqr();
			if (dist < bestDist) { best = d; bestDist = dist; }
		}
		if (best) { best->Toggle(); CGabeServerFuncs::HudText(pPlayer, "Thruster toggled.", 150, 255, 150); }
		else CGabeServerFuncs::HudText(pPlayer, "Aim near the base of your thruster.", 255, 150, 100);
		m_flNextSecondaryAttack = gpGlobals->curtime + 0.3f;
		return;
	}
	else
	{
		return;
	}

	// -----------------------------------------
	// Visual trace feedback
	// -----------------------------------------
	trace_t tr;
	Vector vecStart = pPlayer->EyePosition();
	Vector vecForward;
	pPlayer->EyeVectors(&vecForward);
	Vector vecEnd = vecStart + vecForward * 2048;

	UTIL_TraceLine(
		vecStart,
		vecEnd,
		MASK_SOLID,
		pPlayer,
		COLLISION_GROUP_NONE,
		&tr
	);

	if (tr.fraction < 1.0f)
	{
		g_pEffects->Sparks(tr.endpos, 1, 1);
		g_pEffects->Ricochet(tr.endpos, tr.plane.normal);
		g_pEffects->EnergySplash(tr.endpos, tr.plane.normal);
	}

	SendWeaponAnim(ACT_VM_RELOAD);
	WeaponSound(RELOAD);

	m_flNextSecondaryAttack =
		gpGlobals->curtime + 0.3f;
}

void CWeaponMultitool::ThrowLightWatermelon()
{
	CBasePlayer* pPlayer = ToBasePlayer(GetOwner());
	if (!pPlayer)
		return;

	Vector vecSrc = pPlayer->Weapon_ShootPosition();
	Vector vecDir;
	pPlayer->EyeVectors(&vecDir);

	if (!GabeLimit_Check(pPlayer, GL_LAMP)) return;
	CBaseEntity* pEnt = CreateEntityByName("l_watermelon");
	if (!pEnt)
		return;

	pEnt->SetAbsOrigin(vecSrc);
	pEnt->SetAbsAngles(pPlayer->EyeAngles());
	if (DispatchSpawn(pEnt) < 0) return;
	pEnt->Activate();
	GabeLimit_Track(pPlayer, pEnt, GL_LAMP);
	GabeUndo_AddEntity(pPlayer, pEnt, "Light");

	IPhysicsObject* pPhys = pEnt->VPhysicsGetObject();
	if (pPhys)
	{
		Vector vel = vecDir * 1000.0f;
		Vector ang = RandomAngularImpulse(-200, 200);
		pPhys->AddVelocity(&vel, &ang);
	}

	// Apply color
	const ColorPreset& col = g_ColorPresets[m_nLightWatermelonColor];
	int rgb = m_iCustomLightRGB;
	int red = rgb < 0 ? col.r : (rgb >> 16) & 255;
	int green = rgb < 0 ? col.g : (rgb >> 8) & 255;
	int blue = rgb < 0 ? col.b : rgb & 255;
	pEnt->SetRenderColor(red, green, blue);
	static_cast<CL_Watermelon*>(pEnt)->SetLightColor(red, green, blue);
}

void CWeaponMultitool::CreateBalloon(CBaseEntity* pTarget)
{
	CBasePlayer* pPlayer = ToBasePlayer(GetOwner());

	if (!pPlayer)
		return;

	trace_t tr;

	Vector start = pPlayer->EyePosition();
	Vector forward;
	pPlayer->EyeVectors(&forward);

	UTIL_TraceLine(
		start,
		start + forward * 2048.0f,
		MASK_SOLID,
		pPlayer,
		COLLISION_GROUP_NONE,
		&tr
	);

	if (tr.fraction == 1.0f)
		return;

	Vector balloonPos =
		tr.endpos + Vector(0, 0, 64.0f);

	if (!GabeLimit_Check(pPlayer, GL_BALLOON)) return;
	CToolBalloon* pBalloon =
		static_cast<CToolBalloon*>(
			CreateEntityByName("tool_balloon")
			);

	if (!pBalloon)
		return;

	pBalloon->SetAbsOrigin(balloonPos);
	pBalloon->SetAbsAngles(vec3_angle);
	pBalloon->SetRenderColor(g_pRandom->RandomInt(0, 255), g_pRandom->RandomInt(0, 255), g_pRandom->RandomInt(0, 255), 255);

	if (DispatchSpawn(pBalloon) < 0) return;
	pBalloon->Activate();
	GabeUndo_Begin(pPlayer, "Balloon");
	GabeLimit_Track(pPlayer, pBalloon, GL_BALLOON);
	GabeUndo_Add(pBalloon);

	CGabeServerFuncs::HudText(
		pPlayer,
		"Balloon created.",
		150, 255, 150
	);

	IPhysicsObject* pTargetPhys =
		pTarget->VPhysicsGetObject();

	IPhysicsObject* pBalloonPhys =
		pBalloon->VPhysicsGetObject();

	if (pTargetPhys && pBalloonPhys && GabeLimit_Check(pPlayer, GL_CONSTRAINT))
	{
		Vector targetPos = tr.endpos;
		Vector balloonAttach =
			pBalloon->WorldSpaceCenter();

		constraint_lengthparams_t rope;
		rope.Defaults();

		rope.InitWorldspace(
			pTargetPhys,
			pBalloonPhys,
			targetPos,
			balloonAttach,
			false
		);

		rope.totalLength =
			(balloonAttach - targetPos).Length();

		rope.minLength = 0.0f;

		IPhysicsConstraint* pConstraint =
			physenv->CreateLengthConstraint(
				pTargetPhys,
				pBalloonPhys,
				NULL,
				rope
			);

		CBaseEntity* pConstraintOwner = GabeUndo_OwnConstraint(pConstraint);
		if (pConstraintOwner)
		{
			m_Constraints.AddToTail(EHANDLE(pConstraintOwner));
			GabeLimit_Track(pPlayer, pConstraintOwner, GL_CONSTRAINT);
			GabeUndo_Add(pConstraintOwner);
		}

		PrecacheModel("cable/cable.vmt");

		CRopeKeyframe* pRope = pConstraintOwner ?
			CRopeKeyframe::Create(
				pTarget,
				pBalloon,
				0,
				0,
				2,
				"cable/cable.vmt",
				10
			) : NULL;

		if (pRope)
		{
			pRope->m_Width = 1.5f;
			pRope->m_Slack = 20.0f;
			pRope->m_nSegments = 12;

			GabeUndo_AddConstraintVisual(pConstraintOwner, pRope);
		}
	}


	float mass = pTargetPhys ? pTargetPhys->GetMass() : 0.0f;

	pBalloon->SetLift(m_flBalloonLift + mass * 25.0f);
	GabeUndo_Finish();
}


void RainbowThink(CBaseEntity* pEnt)
{
	if (!pEnt)
		return;

	float t = gpGlobals->curtime * 2.0f;
	int r = static_cast<int>(sin(t + 0.0f) * 127 + 128);
	int g = static_cast<int>(sin(t + 2.0f) * 127 + 128);
	int b = static_cast<int>(sin(t + 4.0f) * 127 + 128);

	pEnt->SetRenderColor(r, g, b);
	pEnt->SetNextThink(gpGlobals->curtime + 0.05f);
}

// ------------------------------------------------------------
// Faceposer: use actual model flex controller names, not
// imaginary preset names. Each model may expose different controls.
// ------------------------------------------------------------
ConVar mtool_face_debug("mtool_face_debug", "0", FCVAR_NONE,
	"Print available flex controllers on faceposer click");

struct FlexPair
{
	const char* flex;
	float weight;
};

struct FacePreset
{
	const char* name;
	const FlexPair* pairs;
	int pairCount;
};

#define FACE_PRESET(_name, _arr) { _name, _arr, ARRAYSIZE(_arr) }

// Left/right pairs are intentional. These are names used by
// common Source facial models; unsupported names are skipped.
static const FlexPair g_Face_Smile[] =
{
	{ "left_smile", 0.95f }, { "right_smile", 0.95f },
	{ "smile", 0.95f },
	{ "left_cheek_raiser", 0.45f }, { "right_cheek_raiser", 0.45f },
	{ "left_lid_closer", 0.15f }, { "right_lid_closer", 0.15f }
};
static const FlexPair g_Face_Sad[] =
{
	{ "left_frown", 0.9f }, { "right_frown", 0.9f },
	{ "frown", 0.9f },
	{ "left_brow_lower", 0.35f }, { "right_brow_lower", 0.35f },
	{ "left_brow_raiser", 0.30f }, { "right_brow_raiser", 0.30f }
};
static const FlexPair g_Face_Angry[] =
{
	{ "left_brow_lower", 1.0f }, { "right_brow_lower", 1.0f },
	{ "left_brow_lowerer", 1.0f }, { "right_brow_lowerer", 1.0f },
	{ "left_frown", 0.65f }, { "right_frown", 0.65f },
	{ "left_sneer", 0.35f }, { "right_sneer", 0.35f },
	{ "jaw_clencher", 0.65f }
};
static const FlexPair g_Face_Scared[] =
{
	{ "left_brow_raiser", 0.95f }, { "right_brow_raiser", 0.95f },
	{ "left_lid_raiser", 0.8f }, { "right_lid_raiser", 0.8f },
	{ "jaw_drop", 0.55f },
	{ "left_stretcher", 0.4f }, { "right_stretcher", 0.4f }
};
static const FlexPair g_Face_Surprised[] =
{
	{ "left_brow_raiser", 0.9f }, { "right_brow_raiser", 0.9f },
	{ "left_lid_raiser", 0.7f }, { "right_lid_raiser", 0.7f },
	{ "jaw_drop", 0.85f }, { "mouth_open", 0.85f }
};
static const FlexPair g_Face_Neutral[] =
{
	{ "", 0.0f }
};
static const FacePreset g_FacePresets[] =
{
	FACE_PRESET("Smile", g_Face_Smile),
	FACE_PRESET("Sad", g_Face_Sad),
	FACE_PRESET("Angry", g_Face_Angry),
	FACE_PRESET("Scared", g_Face_Scared),
	FACE_PRESET("Surprised", g_Face_Surprised),
	FACE_PRESET("Neutral", g_Face_Neutral)
};
static const int FACE_COUNT = ARRAYSIZE(g_FacePresets);
#undef FACE_PRESET

static void ResetFaceControllers(CBaseFlex* pFlex)
{
	if (!pFlex) return;
	const int count = (int)pFlex->GetNumFlexControllers();
	for (int i = 0; i < count; ++i)
		pFlex->SetFlexWeight((LocalFlexController_t)i, 0.0f);
}

// Returns how many controller names in the selected preset
// actually exist on this NPC's studio model.
static int ApplyFacePreset(CBaseFlex* pFlex, int presetIndex, bool reset)
{
	if (!pFlex || presetIndex < 0 || presetIndex >= FACE_COUNT)
		return 0;

	if (reset)
		ResetFaceControllers(pFlex);

	if (presetIndex == FACE_COUNT - 1) // Neutral
		return (int)pFlex->GetNumFlexControllers();

	const FacePreset& preset = g_FacePresets[presetIndex];
	const int count = (int)pFlex->GetNumFlexControllers();
	int applied = 0;

	for (int i = 0; i < count; ++i)
	{
		const char* controller = pFlex->GetFlexControllerName((LocalFlexController_t)i);
		if (!controller || !*controller) continue;

		for (int j = 0; j < preset.pairCount; ++j)
		{
			if (!Q_stricmp(controller, preset.pairs[j].flex))
			{
				pFlex->SetFlexWeight((LocalFlexController_t)i,
					clamp(preset.pairs[j].weight, 0.0f, 1.0f));
				++applied;
				break;
			}
		}
	}
	return applied;
}

void CWeaponMultitool::ApplyCustomFace(CBaseFlex* flex)
{
	if (!flex || flex->IsPlayer()) return;
	for (int i = 0; i < (int)flex->GetNumFlexControllers(); ++i)
	{
		const char* name = flex->GetFlexControllerName((LocalFlexController_t)i);
		if (!name) continue;
		for (int j = 0; j < GABE_FACE_COUNT; ++j)
			if (!Q_stricmp(name, g_FaceChannels[j])) { flex->SetFlexWeight((LocalFlexController_t)i, m_flFaceWeights[j]); break; }
	}
}

static void DebugFaceControllers(CBaseFlex* pFlex)
{
	if (!pFlex || !mtool_face_debug.GetBool()) return;
	Msg("[Multitool Faceposer] %s controllers:\n", pFlex->GetClassname());
	for (int i = 0; i < (int)pFlex->GetNumFlexControllers(); ++i)
	{
		const char* name = pFlex->GetFlexControllerName((LocalFlexController_t)i);
		Msg("  %d: %s\n", i, name ? name : "(null)");
	}
}


void CWeaponMultitool::SendHudUpdate()
{
	CBasePlayer* pPlayer = ToBasePlayer(GetOwner());
	if (!pPlayer)
		return;

	CSingleUserRecipientFilter filter(pPlayer);
	filter.MakeReliable();

	UserMessageBegin(filter, "MultitoolHUD");

	// Fixed nine-byte message: mode + eight mode-specific data bytes.
	int data[8] = { m_nColorIndex, m_nDecalIndex, m_nMaterialIndex,
		m_nFaceIndex, m_nConstraintType, m_nLightWatermelonColor,
		m_nBalloonLiftIndex, m_nThrusterPower };
	int value = 0;
	switch (m_nMultitoolMode)
	{
	case MODE_WHEEL:
		data[0] = m_nWheelModel; data[1] = m_nWheelDirection;
		data[2] = m_nWheelAxle; data[3] = m_nDeviceKey;
		value = (int)m_flWheelSpeed; data[4] = value & 255; data[5] = (value >> 8) & 255;
		value = (int)m_flWheelTorque; data[6] = value & 255; data[7] = (value >> 8) & 255;
		break;
	case MODE_THRUSTER:
		data[0] = m_nThrusterDirection; data[1] = m_nThrusterKey;
		value = (int)m_flThrusterForce;
		if (value <= 0) value = m_nThrusterPower == 0 ? 5000 : m_nThrusterPower == 1 ? 15000 : 40000;
		data[2] = value & 255; data[3] = (value >> 8) & 255;
		break;
	case MODE_COLOR:
	case MODE_LIGHT_WATERMELON:
		value = m_nMultitoolMode == MODE_COLOR ? m_iCustomRGB : m_iCustomLightRGB;
		data[1] = value >= 0; data[2] = (value >> 16) & 255; data[3] = (value >> 8) & 255; data[4] = value & 255;
		break;
	case MODE_CONSTRAINT:
		data[0] = m_nRopeMaterial; data[1] = (int)(m_flRopeWidth * 10.0f + 0.5f);
		value = (int)m_flRopeExtra; data[2] = value & 255; data[3] = (value >> 8) & 255;
		data[5] = m_nRopeSegments;
		value = (int)m_flSliderTravel; data[6] = value & 255; data[7] = (value >> 8) & 255;
		break;
	case MODE_BALLOON:
		value = (int)m_flBalloonLift; data[0] = value & 255; data[1] = (value >> 8) & 255;
		break;
	case MODE_EMITTER:
		data[0] = m_nEmitterType; data[1] = (int)m_flEmitterRate; break;
	case MODE_LAMP:
		value = (int)m_flLampLength; data[0] = value & 255; data[1] = (value >> 8) & 255;
		data[2] = (int)m_flLampWidth; break;
	case MODE_HOVERBALL:
		value = (int)m_flHoverOffset + 256; data[0] = value & 255; data[1] = (value >> 8) & 255;
		data[2] = (int)(m_flHoverDamping * 10.0f); data[3] = m_nDeviceKey; break;
	case MODE_TIMER:
		data[0] = m_nLogicKey; value = (int)(m_flTimerInterval * 10.0f); data[1] = value & 255; data[2] = (value >> 8) & 255; break;
	case MODE_PROXIMITY:
		data[0] = m_nLogicKey; value = (int)m_flSensorRadius; data[1] = value & 255; data[2] = (value >> 8) & 255; break;
	}
	WRITE_BYTE(m_nMultitoolMode);
	for (int i = 0; i < 8; ++i) WRITE_BYTE(data[i] & 255);

	MessageEnd();
}


// Undo must turn off a point_spotlight before removing its controller.
// Source's efficient spotlight owns a separate beam and spotlight_end.
class CGabeLampUndo : public CBaseEntity
{
public:
	DECLARE_CLASS(CGabeLampUndo, CBaseEntity);
	DECLARE_DATADESC();

	EHANDLE m_hLamp;

	void Spawn() override
	{
		SetSolid(SOLID_NONE);
		SetMoveType(MOVETYPE_NONE);
		AddEffects(EF_NODRAW);
		SetThink(&CGabeLampUndo::CheckLamp);
		SetNextThink(gpGlobals->curtime + 0.25f);
	}

	void CheckLamp()
	{
		CBaseEntity* lamp = m_hLamp.Get();
		if (!lamp || lamp->IsMarkedForDeletion())
		{
			UTIL_Remove(this);
			return;
		}
		SetNextThink(gpGlobals->curtime + 0.25f);
	}

	void UpdateOnRemove() override
	{
		CBaseEntity* lamp = m_hLamp.Get();
		m_hLamp = NULL;
		if (lamp && !lamp->IsMarkedForDeletion())
		{
			lamp->AcceptInput("LightOff", this, this, variant_t(), 0);
			UTIL_Remove(lamp);
		}
		BaseClass::UpdateOnRemove();
	}
};
LINK_ENTITY_TO_CLASS(gabe_lamp_undo, CGabeLampUndo);
BEGIN_DATADESC(CGabeLampUndo)
DEFINE_FIELD(m_hLamp, FIELD_EHANDLE),
DEFINE_THINKFUNC(CheckLamp),
END_DATADESC()

// Tool effects are nonsolid. Select their origin within a small radius of the aim ray.
static bool RemoveGabeEffect(CBasePlayer* player, bool lamps, bool emitters)
{
	if (!player) return false;
	Vector start = player->EyePosition(), forward;
	player->EyeVectors(&forward);
	trace_t tr;
	UTIL_TraceLine(start, start + forward * 2000.0f, MASK_SOLID,
		player, COLLISION_GROUP_NONE, &tr);
	const float maxDistance = tr.fraction * 2000.0f + 12.0f;
	CBaseEntity* best = NULL;
	float bestScore = 1e30f;
	CBaseEntity* e = NULL;
	while ((e = gEntList.FindEntityByName(e, "gabe_tool_effect")) != NULL)
	{
		if (e->GetOwnerEntity() != player || e->IsMarkedForDeletion()) continue;
		bool lamp = FClassnameIs(e, "point_spotlight");
		if ((lamp && !lamps) || (!lamp && !emitters)) continue;
		Vector delta = e->GetAbsOrigin() - start;
		float along = DotProduct(delta, forward);
		if (along < 0 || along > maxDistance) continue;
		float miss = (delta - forward * along).Length();
		if (miss > 24.0f) continue;
		float score = miss + along * 0.002f;
		if (score < bestScore) { bestScore = score; best = e; }
	}
	if (!best) return false;
	if (FClassnameIs(best, "point_spotlight"))
		best->AcceptInput("LightOff", player, player, variant_t(), 0);
	UTIL_Remove(best);
	CGabeServerFuncs::HudText(player, "Effect removed.", 150, 255, 150);
	return true;
}

void CWeaponMultitool::ApplyToolAction(CBaseEntity* pEnt)
{
	CBasePlayer* pPlayer = ToBasePlayer(GetOwner());
	if (!pPlayer) return;
	if (m_nMultitoolMode >= MODE_ELASTIC && m_nMultitoolMode < MODE_MAX)
	{
		ApplyExtendedTool(pEnt, false); return;
	}

	switch (m_nMultitoolMode)
	{
	case MODE_REMOVE:
	{
		if (RemoveGabeEffect(pPlayer, true, true)) break;
		if (pEnt->IsWorld())
			break;

		// Don’t dissolve players
		if (pEnt->IsPlayer())
		{
			CGabeServerFuncs::HudText(pPlayer, "No players.", 255, 100, 100);
			break;
		}

		CBaseAnimating* pAnim = pEnt->GetBaseAnimating();
		if (pAnim)
		{
			pAnim->Dissolve(
				NULL,
				gpGlobals->curtime,
				false,
				ENTITY_DISSOLVE_CORE,
				GetAbsOrigin(),
				500
			);

		}
		else
		{
			// fallback if it can't dissolve
			UTIL_Remove(pEnt);
		}

		break;
	}

	case MODE_DISTANCE:
	{
		ShowDistance(pEnt);
		break;
	}

	case MODE_EXPLODE:
	{
		trace_t tr;
		Vector vecStart = pPlayer->EyePosition();
		Vector vecForward;
		pPlayer->EyeVectors(&vecForward);
		Vector vecEnd = vecStart + vecForward * 2048;

		UTIL_TraceLine(vecStart, vecEnd, MASK_SOLID, pPlayer, COLLISION_GROUP_NONE, &tr);

		ExplosionCreate(tr.endpos, QAngle(0, 0, 0), this, 150, 128, true);
		break;
	}

	case MODE_DECAL:
	{
		trace_t tr;
		Vector vecStart = pPlayer->EyePosition();
		Vector vecForward;
		pPlayer->EyeVectors(&vecForward);
		Vector vecEnd = vecStart + vecForward * 2048;

		UTIL_TraceLine(vecStart, vecEnd, MASK_SOLID, pPlayer, COLLISION_GROUP_NONE, &tr);

		if (tr.fraction < 1.0f && tr.m_pEnt)
		{
			CBroadcastRecipientFilter filter;
			UTIL_DecalTrace(&tr, g_DecalNames[m_nDecalIndex]);
		}
		break;
	}

	case MODE_COLOR:
	{
		if (m_iCustomRGB < 0 && m_nColorIndex == g_ColorPresets_COUNT - 1) // Rainbow
		{

			CBaseEntity* pChild = NULL;
			while ((pChild = gEntList.FindEntityByClassname(pChild, "env_rainbowthink")) != NULL)
			{
				CRainbowThinker* pThinker = dynamic_cast<CRainbowThinker*>(pChild);
				if (pThinker && pThinker->m_hTargetEnt == pEnt)
				{
					UTIL_Remove(pThinker);
				}
			}


			CRainbowThinker* pThink = static_cast<CRainbowThinker*>(CreateEntityByName("env_rainbowthink"));
			if (pThink)
			{
				pThink->m_hTargetEnt = pEnt;
				if (DispatchSpawn(pThink) >= 0)
					GabeUndo_AddEntity(pPlayer, pThink, "Rainbow");
			}
		}
		else
		{

			CBaseEntity* pChild = NULL;
			while ((pChild = gEntList.FindEntityByClassname(pChild, "env_rainbowthink")) != NULL)
			{
				CRainbowThinker* pThinker = dynamic_cast<CRainbowThinker*>(pChild);
				if (pThinker && pThinker->m_hTargetEnt == pEnt)
				{
					UTIL_Remove(pThinker);
				}
			}

			const ColorPreset& color = g_ColorPresets[m_nColorIndex];
			if (m_iCustomRGB >= 0) pEnt->SetRenderColor((m_iCustomRGB >> 16) & 255, (m_iCustomRGB >> 8) & 255, m_iCustomRGB & 255);
			else pEnt->SetRenderColor(color.r, color.g, color.b);
		}
		break;
	}

	case MODE_MATERIAL:
	{
		if (!pEnt || pEnt->IsWorld())
			break;

		RenderFxEntry& entry = g_RenderFxModes[m_nMaterialIndex];

		// Always reset first
		pEnt->m_nRenderFX = kRenderFxNone;
		pEnt->m_nRenderMode = kRenderNormal;
		pEnt->SetRenderColor(255, 255, 255, 255);
		pEnt->RemoveEffects(EF_NODRAW);

		// Apply selected FX
		pEnt->m_nRenderFX = entry.fx;

		// FX that need alpha blending to be visible
		switch (entry.fx)
		{
		case kRenderFxPulseSlow:
		case kRenderFxPulseFast:
		case kRenderFxPulseSlowWide:
		case kRenderFxFadeSlow:
		case kRenderFxFadeFast:
		case kRenderFxSolidSlow:
		case kRenderFxSolidFast:
		case kRenderFxStrobeSlow:
		case kRenderFxStrobeFast:
		case kRenderFxStrobeFaster:
		case kRenderFxFlickerSlow:
		case kRenderFxFlickerFast:
		case kRenderFxDistort:
		{
			pEnt->m_nRenderMode = kRenderTransAlpha;
			pEnt->SetRenderColor(255, 255, 255, 180);
			break;
		}

		case kRenderFxGlowShell:
		{
			pEnt->SetRenderColor(0, 255, 0);
			break;
		}

		case kRenderFxHologram:
		{
			pEnt->m_nRenderMode = kRenderTransColor;
			pEnt->SetRenderColor(0, 150, 255, 160);
			break;
		}

		case kRenderFxExplode:
		{
			pEnt->m_nRenderMode = kRenderTransAlpha;
			pEnt->SetRenderColor(255, 120, 0, 200);
			break;
		}

		case kRenderFxNoDissipation:
		case kRenderFxClampMinScale:
		case kRenderFxNone:
		default:
		{
			// These don't need special handling
			break;
		}
		}

		CGabeServerFuncs::HudText(
			pPlayer,
			UTIL_VarArgs("RenderFX: %s", entry.name),
			200, 255, 200
		);

		break;
	}

	case MODE_FACEPOSER:
	{
		CBaseFlex* pFlex = dynamic_cast<CBaseFlex*>(pEnt);
		if (!pFlex || pFlex->IsPlayer() || pFlex->GetNumFlexControllers() <= 0)
		{
			CGabeServerFuncs::HudText(pPlayer,
				"Target has no usable facial controllers.", 255, 100, 100);
			break;
		}

		DebugFaceControllers(pFlex);
		if (m_bCustomFace) { m_hFaceTarget = pFlex; ApplyCustomFace(pFlex); break; }
		int applied = ApplyFacePreset(pFlex, m_nFaceIndex, true);
		if (applied == 0)
		{
			CGabeServerFuncs::HudText(pPlayer,
				"Preset not supported by this model (mtool_face_debug 1).",
				255, 150, 100);
			// Do not bind future updates to an unsupported model.
			m_hFaceTarget = NULL;
			break;
		}

		m_hFaceTarget = pEnt;
		CGabeServerFuncs::HudText(pPlayer,
			UTIL_VarArgs("Face: %s (%d controllers)",
				g_FacePresets[m_nFaceIndex].name, applied), 150, 255, 150);
		break;
	}

	case MODE_CONSTRAINT:
	{
		// Every constraint uses the same two-click state machine.
		// Save the EXACT hit point, not an entity origin.
		trace_t tr;
		Vector start = pPlayer->EyePosition();
		Vector forward;
		pPlayer->EyeVectors(&forward);
		UTIL_TraceLine(start, start + forward * 2048.0f,
			MASK_SOLID, pPlayer, COLLISION_GROUP_NONE, &tr);

		if (tr.fraction == 1.0f || (tr.surface.flags & SURF_SKY))
		{
			CGabeServerFuncs::HudText(pPlayer, "Aim at an object or the world.", 255, 100, 100);
			break;
		}

		CBaseEntity* pHit = tr.m_pEnt;
		if (!pHit)
		{
			CGabeServerFuncs::HudText(pPlayer, "No target.", 255, 100, 100);
			break;
		}

		// First click must be a real movable physics object.
		if (!m_hConstraintTarget1)
		{
			if (pHit->IsWorld() || !pHit->VPhysicsGetObject())
			{
				CGabeServerFuncs::HudText(pPlayer, "First target needs VPhysics.", 255, 100, 100);
				break;
			}
			m_hConstraintTarget1 = pHit;
			m_hConstraintTarget2 = NULL;
			m_vecConstraintPos1 = tr.endpos;
			pHit->VPhysicsGetObject()->WorldToLocal(&m_vecConstraintLocal1, tr.endpos);
			CGabeServerFuncs::HudText(pPlayer, "First point selected. Select second point.", 200, 255, 255);
			break;
		}

		CBaseEntity* pEnt1 = m_hConstraintTarget1.Get();
		CBaseEntity* pEnt2 = pHit;
		Vector pos1 = m_vecConstraintPos1;
		Vector pos2 = tr.endpos;

		// Always clear pending selection on a completed second click.
		m_hConstraintTarget1 = NULL;
		m_hConstraintTarget2 = NULL;

		if (!pEnt1 || !pEnt2 || pEnt1 == pEnt2)
		{
			CGabeServerFuncs::HudText(pPlayer, "Invalid second target.", 255, 100, 100);
			break;
		}

		IPhysicsObject* pPhys1 = pEnt1->VPhysicsGetObject();
		IPhysicsObject* pPhys2 = pEnt2->IsWorld() ? g_PhysWorldObject : pEnt2->VPhysicsGetObject();
		if (!pPhys1 || !pPhys2)
		{
			CGabeServerFuncs::HudText(pPlayer, "Second target needs VPhysics or world.", 255, 100, 100);
			break;
		}

		pPhys1->LocalToWorld(&pos1, m_vecConstraintLocal1);
		if (!GabeLimit_Check(pPlayer, GL_CONSTRAINT)) break;
		IPhysicsConstraint* pConstraint = NULL;
		const char* pszCreated = "Constraint";
		switch (m_nConstraintType)
		{
		case 0: // Ballsocket -- pivot is the second clicked location.
		{
			constraint_ballsocketparams_t params;
			params.Defaults();
			params.InitWithCurrentObjectState(pPhys1, pPhys2, pos2);
			pConstraint = physenv->CreateBallsocketConstraint(pPhys1, pPhys2, NULL, params);
			pszCreated = "Ballsocket";
			break;
		}
		case 1: // Weld -- preserve existing relative transform.
		{
			constraint_fixedparams_t params;
			params.Defaults();
			params.InitWithCurrentObjectState(pPhys1, pPhys2);
			pConstraint = physenv->CreateFixedConstraint(pPhys1, pPhys2, NULL, params);
			pszCreated = "Weld";
			break;
		}
		case 2: // Rope -- physics anchors are the selected impact points.
		{
			constraint_lengthparams_t params;
			params.Defaults();
			params.InitWorldspace(pPhys1, pPhys2, pos1, pos2, false);
			params.totalLength = MAX(1.0f, (pos2 - pos1).Length() + m_flRopeExtra);
			params.minLength = 0.0f;
			pConstraint = physenv->CreateLengthConstraint(pPhys1, pPhys2, NULL, params);
			pszCreated = "Rope";
			break;
		}
		case 3: // Slider
		{
			Vector axis = pos2 - pos1;
			if (VectorNormalize(axis) < 0.001f)
				pPlayer->EyeVectors(&axis);
			pConstraint = CGabeServerFuncs::Gabe_CreateSlider(pEnt1, pEnt2, axis, -m_flSliderTravel, m_flSliderTravel);
			pszCreated = "Slider";
			break;
		}
		case 4: // Hinge -- second point is the hinge pivot.
		{
			Vector axis = tr.plane.normal;
			if (VectorNormalize(axis) < 0.001f)
				axis.Init(0, 0, 1);
			pConstraint = CGabeServerFuncs::Gabe_CreateHinge(pEnt1, pEnt2, pos2, axis);
			pszCreated = "Hinge";
			break;
		}
		}

		if (!pConstraint)
		{
			CGabeServerFuncs::HudText(pPlayer, "Failed to create constraint.", 255, 100, 100);
			break;
		}

		CBaseEntity* pConstraintOwner = GabeUndo_OwnConstraint(pConstraint);
		if (!pConstraintOwner) break;
		m_Constraints.AddToTail(EHANDLE(pConstraintOwner));
		GabeLimit_Track(pPlayer, pConstraintOwner, GL_CONSTRAINT);
		GabeUndo_AddEntity(pPlayer, pConstraintOwner, pszCreated);
		pPhys1->Wake();
		pPhys2->Wake();

		if (m_nConstraintType == 2)
		{
			// Visual-only anchors are attached at the actual hit points.
			// They follow prop movement; an unparented endpoint stays on the world.
			CBaseEntity* pAnchor1 = CreateEntityByName("info_target");
			CBaseEntity* pAnchor2 = CreateEntityByName("info_target");
			if (pAnchor1 && pAnchor2)
			{
				pAnchor1->SetAbsOrigin(pos1);
				pAnchor2->SetAbsOrigin(pos2);
				DispatchSpawn(pAnchor1);
				DispatchSpawn(pAnchor2);
				pAnchor1->AddEffects(EF_NODRAW);
				pAnchor2->AddEffects(EF_NODRAW);
				pAnchor1->SetParent(pEnt1);
				if (!pEnt2->IsWorld()) pAnchor2->SetParent(pEnt2);
				pAnchor1->SetAbsOrigin(pos1);
				pAnchor2->SetAbsOrigin(pos2);

				const int materialIndex = clamp(m_nRopeMaterial, 0, (int)ARRAYSIZE(g_RopeMaterials) - 1);
				const char* ropeMaterial = g_RopeMaterials[materialIndex];
				CRopeKeyframe* pRope = CRopeKeyframe::Create(
					pAnchor1, pAnchor2, 0, 0, MAX(1, (int)m_flRopeWidth), ropeMaterial, clamp(m_nRopeSegments, 2, 32));
				if (pRope)
				{
					pRope->m_Width = m_flRopeWidth;
					pRope->m_Slack = m_flRopeExtra;
					pRope->m_nSegments = m_nRopeSegments;
					GabeUndo_AddConstraintVisual(pConstraintOwner, pRope);
				}
				GabeUndo_AddConstraintVisual(pConstraintOwner, pAnchor1);
				GabeUndo_AddConstraintVisual(pConstraintOwner, pAnchor2);
			}
			else
			{
				if (pAnchor1) UTIL_Remove(pAnchor1);
				if (pAnchor2) UTIL_Remove(pAnchor2);
			}
		}

		CGabeServerFuncs::HudText(pPlayer,
			UTIL_VarArgs("%s constraint created.", pszCreated), 100, 255, 100);
		break;
	}
	case MODE_IGNITE:
	{
		if (pEnt->IsWorld())
		{
			CGabeServerFuncs::HudText(pPlayer, "Cannot ignite the world.", 255, 100, 100);
			break;
		}

		// Check if entity already has a flame attached
		CEntityFlame* pFlame = dynamic_cast<CEntityFlame*>(
			gEntList.FindEntityByClassname(NULL, "entityflame")
			);

		bool bAlreadyOnFire = false;

		while (pFlame)
		{
			if (pFlame->GetMoveParent() == pEnt)
			{
				bAlreadyOnFire = true;
				break;
			}
			pFlame = dynamic_cast<CEntityFlame*>(
				gEntList.FindEntityByClassname(pFlame, "entityflame")
				);
		}

		if (bAlreadyOnFire)
		{
			// Extinguish = remove flame entity
			UTIL_Remove(pFlame);
			CGabeServerFuncs::HudText(pPlayer, "Fire extinguished.", 150, 200, 255);
		}
		else
		{
			// Ignite by attaching an entityflame
			CEntityFlame* pNewFlame = CEntityFlame::Create(pEnt);
			if (pNewFlame)
			{
				GabeUndo_AddEntity(pPlayer, pNewFlame, "Fire");
				pNewFlame->SetLifetime(10.0f); // seconds
				CGabeServerFuncs::HudText(pPlayer, "Entity ignited.", 255, 150, 50);
			}
		}

		break;
	}
	case MODE_THRUSTER:
	{
		if (!(pPlayer->m_afButtonPressed & IN_ATTACK) || !ExtendedPhysicsTarget(pEnt) || FClassnameIs(pEnt, "tool_thruster"))
			break;

		IPhysicsObject* pPhysics = pEnt->VPhysicsGetObject();

		if (!pPhysics)
		{
			CGabeServerFuncs::HudText(
				pPlayer,
				"Target has no physics.",
				255, 100, 100
			);
			break;
		}

		trace_t tr;

		Vector vecStart = pPlayer->EyePosition();
		Vector vecForward;
		pPlayer->EyeVectors(&vecForward);

		UTIL_TraceLine(
			vecStart,
			vecStart + vecForward * 2048.0f,
			MASK_SOLID,
			pPlayer,
			COLLISION_GROUP_NONE,
			&tr
		);

		if (!tr.DidHit() || tr.startsolid || tr.m_pEnt != pEnt || (tr.surface.flags & SURF_SKY)) break;
		Vector visualOrigin; QAngle visualAngles;
		if (!GabeSurfaceModelPose(GABE_THRUSTER_MODEL, tr.endpos, tr.plane.normal, false, visualOrigin, visualAngles)) break;
		if (!GabeLimit_Check(pPlayer, GL_THRUSTER)) break;
		CToolThruster* pThruster =
			static_cast<CToolThruster*>(
				CreateEntityByName("tool_thruster")
				);

		if (!pThruster)
			break;

		pThruster->SetAbsOrigin(visualOrigin); pThruster->SetAbsAngles(visualAngles);
		if (DispatchSpawn(pThruster) < 0) break;
		// Use the chosen surface-relative force direction.
		pThruster->SetupThruster(
			pEnt,
			tr.endpos,
			GabeThrusterDirection(tr.plane.normal, m_nThrusterDirection),
			visualOrigin, visualAngles,
			m_nThrusterPower
		);



		pThruster->Configure(pPlayer, m_nThrusterKey, m_flThrusterForce);
		pThruster->Activate();
		GabeLimit_Track(pPlayer, pThruster, GL_THRUSTER);
		GabeUndo_AddEntity(pPlayer, pThruster, "Thruster");

		CGabeServerFuncs::HudText(
			pPlayer,
			"Thruster attached!",
			100, 255, 100
		);

		break;
	}
	case MODE_DUPLICATE:
	{
		if (!m_DupeData.valid)
		{
			CGabeServerFuncs::HudText(pPlayer, "No copied object.", 255, 150, 100);
			break;
		}

		trace_t tr;
		Vector start = pPlayer->EyePosition();
		Vector forward;
		pPlayer->EyeVectors(&forward);

		Vector end = start + forward * 4096.0f;

		UTIL_TraceLine(
			start,
			end,
			MASK_SOLID,
			pPlayer,
			COLLISION_GROUP_NONE,
			&tr
		);

		if (tr.fraction == 1.0f)
		{
			CGabeServerFuncs::HudText(pPlayer, "Aim at a surface to place.", 255, 100, 100);
			break;
		}

		Vector spawnPos = tr.endpos + tr.plane.normal * 8.0f;

		// =====================================
		// RAGDOLL
		// =====================================
		if (m_DupeData.isRagdoll)
		{
			if (!GabeLimit_Check(pPlayer, GL_RAGDOLL)) break;
			CRagdollProp* pNew =
				dynamic_cast<CRagdollProp*>(
					CreateEntityByName("prop_ragdoll")
					);

			if (!pNew)
			{
				CGabeServerFuncs::HudText(pPlayer, "Ragdoll spawn failed.", 255, 100, 100);
				break;
			}

			pNew->SetModel(STRING(m_DupeData.modelName));
			pNew->SetAbsOrigin(spawnPos);
			pNew->SetAbsAngles(m_DupeData.angles);

			if (DispatchSpawn(pNew) < 0) break;
			pNew->Activate();
			GabeLimit_Track(pPlayer, pNew, GL_RAGDOLL);
			GabeUndo_AddEntity(pPlayer, pNew, "Ragdoll");

			ragdoll_t* pData = pNew->GetRagdoll();

			if (pData && pData->listCount > 0)
			{
				int count =
					MIN(m_DupeData.boneCount,
						pData->listCount);

				for (int i = 0; i < count; i++)
				{
					IPhysicsObject* pBonePhys =
						pData->list[i].pObject;

					if (pBonePhys)
					{
						Vector worldPos =
							spawnPos +
							m_DupeData.bones[i].localPos;

						pBonePhys->SetPosition(
							worldPos,
							m_DupeData.bones[i].ang,
							true
						);

						pBonePhys->Wake();
					}
				}
			}

			break;
		}

		// =====================================
		// NORMAL ENTITY
		// =====================================
		GabeLimitType dupeLimit = GabeLimit_Classify(STRING(m_DupeData.className));
		if (!GabeLimit_Check(pPlayer, dupeLimit)) break;
		CBaseEntity* pNew =
			CreateEntityByName(
				STRING(m_DupeData.className)
			);

		if (!pNew)
		{
			CGabeServerFuncs::HudText(pPlayer, "Spawn failed.", 255, 100, 100);
			break;
		}

		pNew->SetAbsOrigin(spawnPos);
		pNew->SetAbsAngles(m_DupeData.angles);

		if (m_DupeData.modelName != NULL_STRING)
			pNew->SetModel(STRING(m_DupeData.modelName));

		pNew->SetRenderColor(
			m_DupeData.color.r,
			m_DupeData.color.g,
			m_DupeData.color.b
		);

		if (DispatchSpawn(pNew) < 0) break;
		pNew->Activate();
		GabeLimit_Track(pPlayer, pNew, dupeLimit);
		GabeUndo_AddEntity(pPlayer, pNew, "Duplication");

		IPhysicsObject* pPhys = pNew->VPhysicsGetObject();
		if (pPhys && m_DupeData.mass > 0.0f)
		{
			pPhys->SetMass(m_DupeData.mass);
			pPhys->Wake();
		}

		break;
	}

	case MODE_POINTMESSAGE:
	{
		trace_t tr;
		Vector start = pPlayer->EyePosition();
		Vector forward;
		pPlayer->EyeVectors(&forward);

		Vector end = start + forward * 4096.0f;

		UTIL_TraceLine(
			start,
			end,
			MASK_SOLID,
			pPlayer,
			COLLISION_GROUP_NONE,
			&tr
		);

		if (tr.fraction == 1.0f)
		{
			Msg("Multitool: aim at a surface to place point_message.\n");
			break;
		}

		Vector spawnPos = tr.endpos + tr.plane.normal * 4.0f;

		if (!GabeLimit_Check(pPlayer, GL_SENT)) break;
		CBaseEntity* pMsg = CreateEntityByName("point_message");
		if (!pMsg)
		{
			Msg("Multitool: failed to create point_message.\n");
			break;
		}

		pMsg->SetAbsOrigin(spawnPos);

		// Apply keyvalues BEFORE spawn
		pMsg->KeyValue("targetname", "gabeplus_mtool_pmessage");
		pMsg->KeyValue("message", m_szPointMessageText);
		pMsg->KeyValue("radius", "512");

		if (DispatchSpawn(pMsg) < 0) break;
		pMsg->Activate();
		GabeLimit_Track(pPlayer, pMsg, GL_SENT);
		GabeUndo_AddEntity(pPlayer, pMsg, "Point Message");
		m_PointMessages.AddToTail(EHANDLE(pMsg));

		break;
	}
	case MODE_LIGHT_WATERMELON:
	{
		ThrowLightWatermelon();
		CGabeServerFuncs::HudText(pPlayer, "Light watermelon thrown.", 200, 255, 200);
		break;
	}

	case MODE_BALLOON:
	{
		if (pEnt->IsWorld())
			break;

		CreateBalloon(pEnt);

		break;
	}

	}
}



// Persistent construction devices. Undo removes their complete assembly.
static int GabeToggleConstructionGroup(CBasePlayer* player, int key);
class CGabeConstructionDevice : public CBaseEntity
{
public:
	DECLARE_CLASS(CGabeConstructionDevice, CBaseEntity);
	DECLARE_DATADESC();
	EHANDLE m_hA, m_hB, m_hCreator, m_hJoint;
	int m_Mode, m_Key;
	bool m_bEnabled, m_bDisabledCollision, m_bOccupied, m_bOwnsWheel;
	float m_flLastDriveThink;
	Vector m_LocalA, m_LocalB, m_Axis;
	float m_Value, m_Force, m_Damping, m_Strength, m_flNextPulse;
	CGabeConstructionDevice() : m_Mode(0), m_Key(0), m_bEnabled(true), m_bDisabledCollision(false), m_bOccupied(false), m_bOwnsWheel(false), m_flLastDriveThink(0), m_Value(0), m_Force(0), m_Damping(0), m_Strength(1), m_flNextPulse(0) {}
	void Spawn() override
	{
		SetSolid(SOLID_NONE); SetMoveType(MOVETYPE_NONE); AddEffects(EF_NODRAW);
		SetThink(&CGabeConstructionDevice::DeviceThink);
		SetNextThink(gpGlobals->curtime + 0.05f);
	}
	void UpdateOnRemove() override
	{
		CBaseEntity* a = m_hA.Get(); CBaseEntity* b = m_hB.Get();
		if (m_bDisabledCollision && a && b && !a->IsMarkedForDeletion() && !b->IsMarkedForDeletion())
			PhysEnableEntityCollisions(a, b);
		CBaseEntity* joint = m_hJoint.Get();
		if (joint && !joint->IsMarkedForDeletion()) UTIL_Remove(joint);
		if (m_bOwnsWheel && a && !a->IsMarkedForDeletion()) UTIL_Remove(a);
		BaseClass::UpdateOnRemove();
	}
	void DeviceThink()
	{
		CBaseEntity* a = m_hA.Get(); CBaseEntity* b = m_hB.Get();
		CBasePlayer* player = ToBasePlayer(m_hCreator.Get());
		const bool pair = m_Mode == MODE_WHEEL || m_Mode == MODE_NOCOLLIDE || m_Mode == MODE_SUSPENSION;
		if (!player || !ExtendedPhysicsTarget(a) || (pair && !ExtendedPhysicsTarget(b)) ||
			(m_Mode == MODE_WHEEL && !m_hJoint.Get())) {
			UTIL_Remove(this); return;
		}
		const float dt = clamp(gpGlobals->curtime - m_flLastDriveThink, 0.0f, 0.1f);
		m_flLastDriveThink = gpGlobals->curtime;
		SetNextThink(gpGlobals->curtime + (m_Mode == MODE_WHEEL ? 0.02f : 0.05f));
		if (m_bDisabledCollision && !PhysEntityCollisionsAreDisabled(a, b)) PhysDisableEntityCollisions(a, b);
		if (!m_bEnabled) return;
		if ((m_Mode == MODE_PROXIMITY || m_Mode == MODE_TIMER) && !GabePermissionAllowed(player, sbox_constraints, "Constraints", false)) return;
		IPhysicsObject* pa = a->VPhysicsGetObject();
		if (m_Mode == MODE_WHEEL)
		{
			IPhysicsObject* pb = b->VPhysicsGetObject();
			if (!pa->IsMotionEnabled()) return;
			QAngle aa, ab; pa->GetPosition(NULL, &aa); pb->GetPosition(NULL, &ab);
			Vector axis, avA, avB, worldA, worldB;
			VectorRotate(m_Axis, aa, axis); VectorNormalize(axis);
			pa->GetVelocity(NULL, &avA); pb->GetVelocity(NULL, &avB);
			VectorRotate(avA, aa, worldA); VectorRotate(avB, ab, worldB);
			float error = m_Value - DotProduct(worldA - worldB, axis);
			// VPhysics torque is an angular impulse. Drive relative wheel/chassis speed.
			Vector torque = axis * (clamp(error * pa->GetMass() * 10.0f, -m_Force, m_Force) * dt);
			pa->ApplyTorqueCenter(torque); pa->Wake();
			if (pb->IsMotionEnabled()) { pb->ApplyTorqueCenter(-torque); pb->Wake(); }
		}
		else if (m_Mode == MODE_SUSPENSION)
		{
			IPhysicsObject* pb = b->VPhysicsGetObject();
			Vector x, y, va, vb; pa->LocalToWorld(&x, m_LocalA); pb->LocalToWorld(&y, m_LocalB);
			Vector dir = y - x; float length = VectorNormalize(dir); if (length < 0.01f) return;
			pa->GetVelocity(&va, NULL); pb->GetVelocity(&vb, NULL);
			float ma = pa->GetMass(), mb = pb->GetMass();
			float mass = pa->IsMotionEnabled() ? (pb->IsMotionEnabled() ? ma * mb / MAX(1.0f, ma + mb) : ma) : mb;
			float force = clamp(((length - m_Value) * 20.0f * m_Strength + DotProduct(vb - va, dir) * m_Damping) * mass, -mass * 2000.0f, mass * 2000.0f);
			if (pa->IsMotionEnabled()) { pa->ApplyForceOffset(dir * force, x); pa->Wake(); }
			if (pb->IsMotionEnabled()) { pb->ApplyForceOffset(-dir * force, y); pb->Wake(); }
		}
		else if (m_Mode == MODE_PROXIMITY)
		{
			bool occupied = false;
			for (int i = 1; i <= gpGlobals->maxClients; ++i)
			{
				CBasePlayer* other = UTIL_PlayerByIndex(i);
				if (other && other->IsAlive() && (other->GetAbsOrigin() - a->WorldSpaceCenter()).LengthSqr() <= m_Value * m_Value) { occupied = true; break; }
			}
			if (occupied && !m_bOccupied) GabeToggleConstructionGroup(player, m_Key);
			m_bOccupied = occupied;
		}
		else if (m_Mode == MODE_TIMER && gpGlobals->curtime >= m_flNextPulse)
		{
			m_flNextPulse = gpGlobals->curtime + m_Value;
			GabeToggleConstructionGroup(player, m_Key);
		}
	}
};
LINK_ENTITY_TO_CLASS(gabe_construction_device, CGabeConstructionDevice);
BEGIN_DATADESC(CGabeConstructionDevice)
DEFINE_FIELD(m_hA, FIELD_EHANDLE), DEFINE_FIELD(m_hB, FIELD_EHANDLE), DEFINE_FIELD(m_hCreator, FIELD_EHANDLE), DEFINE_FIELD(m_hJoint, FIELD_EHANDLE),
DEFINE_FIELD(m_Mode, FIELD_INTEGER), DEFINE_FIELD(m_Key, FIELD_INTEGER), DEFINE_FIELD(m_bEnabled, FIELD_BOOLEAN),
DEFINE_FIELD(m_bDisabledCollision, FIELD_BOOLEAN), DEFINE_FIELD(m_bOccupied, FIELD_BOOLEAN),
DEFINE_FIELD(m_bOwnsWheel, FIELD_BOOLEAN), DEFINE_FIELD(m_flLastDriveThink, FIELD_TIME),
DEFINE_FIELD(m_LocalA, FIELD_VECTOR), DEFINE_FIELD(m_LocalB, FIELD_VECTOR), DEFINE_FIELD(m_Axis, FIELD_VECTOR),
DEFINE_FIELD(m_Value, FIELD_FLOAT), DEFINE_FIELD(m_Force, FIELD_FLOAT), DEFINE_FIELD(m_Damping, FIELD_FLOAT), DEFINE_FIELD(m_Strength, FIELD_FLOAT),
DEFINE_FIELD(m_flNextPulse, FIELD_TIME), DEFINE_THINKFUNC(DeviceThink),
END_DATADESC()

static int GabeToggleConstructionGroup(CBasePlayer* player, int key)
{
	if (!player || key < 1 || key > 10 || !GabePermissionAllowed(player, sbox_multitool, "Multitool")) return 0;
	int count = 0;
	CBaseEntity* ent = NULL;
	while ((ent = gEntList.FindEntityByClassname(ent, "tool_thruster")) != NULL)
	{
		CToolThruster* d = static_cast<CToolThruster*>(ent);
		if (!d->IsMarkedForDeletion() && d->m_hCreator.Get() == player && d->m_nActivationKey == key) { d->Toggle(); ++count; }
	}
	if (!GabePermissionAllowed(player, sbox_constraints, "Constraints", false)) return count;
	ent = NULL;
	while ((ent = gEntList.FindEntityByClassname(ent, "gabe_multitool_device")) != NULL)
	{
		CMultitoolDevice* d = static_cast<CMultitoolDevice*>(ent);
		if (!d->IsMarkedForDeletion() && d->m_hCreator.Get() == player && d->m_nActivationKey == key) { d->m_bDisabled = !d->m_bDisabled; ++count; }
	}

	ent = NULL;
	while ((ent = gEntList.FindEntityByClassname(ent, "gabe_construction_device")) != NULL)
	{
		CGabeConstructionDevice* d = static_cast<CGabeConstructionDevice*>(ent);
		if (!d->IsMarkedForDeletion() && d->m_hCreator.Get() == player && d->m_Key == key &&
			(d->m_Mode == MODE_WHEEL || d->m_Mode == MODE_SUSPENSION)) {
			d->m_bEnabled = !d->m_bEnabled; ++count;
		}
	}
	return count;
}

void CWeaponMultitool::ApplyConstructionTool(CBasePlayer* player, CBaseEntity* ent, const trace_t& tr, bool secondary)
{
	const int mode = m_nMultitoolMode;
	const bool target = ExtendedPhysicsTarget(ent) && FClassnameIs(ent, "prop_physics");
	if (mode == MODE_COPYPROPERTIES)
	{
		if (!target) return;
		IPhysicsObject* p = ent->VPhysicsGetObject();
		if (secondary)
		{
			m_flCopiedMass = p->GetMass(); p->GetDamping(&m_flCopiedLinearDamping, &m_flCopiedAngularDamping);
			m_bCopiedGravity = p->IsGravityEnabled(); m_CopiedColor = ent->GetRenderColor(); m_nCopiedRenderMode = ent->GetRenderMode();
			m_bCopiedProperties = true; CGabeServerFuncs::HudText(player, "Properties copied.", 150, 255, 150);
		}
		else if (m_bCopiedProperties)
		{
			p->SetMass(m_flCopiedMass); p->SetDamping(&m_flCopiedLinearDamping, &m_flCopiedAngularDamping); p->EnableGravity(m_bCopiedGravity);
			ent->SetRenderMode((RenderMode_t)m_nCopiedRenderMode); ent->SetRenderColor(m_CopiedColor.r, m_CopiedColor.g, m_CopiedColor.b, m_CopiedColor.a); p->Wake();
			CGabeServerFuncs::HudText(player, "Properties applied.", 150, 255, 150);
		}
		return;
	}
	if (mode == MODE_PRECISION)
	{
		if (secondary) { m_hConstraintTarget1 = NULL; return; }
		if (!m_hConstraintTarget1) { if (target) { m_hConstraintTarget1 = ent; CGabeServerFuncs::HudText(player, "Prop selected. Choose destination.", 150, 255, 150); } return; }
		CBaseEntity* a = m_hConstraintTarget1.Get();
		if (!ExtendedPhysicsTarget(a) || a == ent) return;
		Vector mins, maxs; a->CollisionProp()->WorldSpaceAABB(&mins, &maxs);
		Vector origin = a->GetAbsOrigin(); mins -= origin; maxs -= origin;
		Vector n = tr.plane.normal;
		Vector support(n.x >= 0 ? mins.x : maxs.x, n.y >= 0 ? mins.y : maxs.y, n.z >= 0 ? mins.z : maxs.z);
		Vector dest = tr.endpos + n * (m_flPlacementGap - DotProduct(support, n));
		trace_t check; UTIL_TraceHull(dest, dest, mins, maxs, MASK_SOLID, a, COLLISION_GROUP_NONE, &check);
		if (check.startsolid || check.allsolid) { CGabeServerFuncs::HudText(player, "Destination blocked.", 255, 100, 100); return; }
		IPhysicsObject* p = a->VPhysicsGetObject(); Vector physPos; QAngle ang; p->GetPosition(&physPos, &ang);
		Vector zero = vec3_origin; AngularImpulse av(0, 0, 0); p->SetVelocity(&zero, &av); p->SetPosition(physPos + (dest - origin), ang, true); p->Wake();
		m_hConstraintTarget1 = NULL; return;
	}
	if (!GabePermissionAllowed(player, sbox_constraints, "Constraints")) return;
	if (mode == MODE_WHEEL)
	{
		if (secondary)
		{
			CGabeConstructionDevice* best = NULL; float bestDist = 128.0f * 128.0f;
			CBaseEntity* e = NULL;
			while ((e = gEntList.FindEntityByClassname(e, "gabe_construction_device")) != NULL)
			{
				CGabeConstructionDevice* d = static_cast<CGabeConstructionDevice*>(e);
				if (d->m_Mode != MODE_WHEEL || d->m_hCreator.Get() != player || d->IsMarkedForDeletion()) continue;
				CBaseEntity* wheel = d->m_hA.Get();
				if (!wheel || (ent != wheel && ent != d->m_hB.Get())) continue;
				float dist = (wheel->WorldSpaceCenter() - tr.endpos).LengthSqr();
				if (ent == wheel) { best = d; break; }
				if (dist < bestDist) { best = d; bestDist = dist; }
			}
			if (best)
			{
				// Reverse the existing drive without deleting its hinge or changing its key.
				best->m_Value = -best->m_Value;
				CBaseEntity* wheel = best->m_hA.Get();
				CBaseEntity* chassis = best->m_hB.Get();
				if (wheel && wheel->VPhysicsGetObject()) wheel->VPhysicsGetObject()->Wake();
				if (chassis && chassis->VPhysicsGetObject()) chassis->VPhysicsGetObject()->Wake();
				CGabeServerFuncs::HudText(player,
					best->m_Value == 0.0f ? "Wheel speed is zero." :
					(best->m_Value < 0.0f ? "Wheel direction: Reverse." : "Wheel direction: Forward."),
					150, 255, 150);
			}
			else
				CGabeServerFuncs::HudText(player, "Aim at one of your wheels.", 255, 180, 100);
			return;
		}
		if (!target || !GabeLimit_Check(player, GL_PROP) || !GabeLimit_Check(player, GL_CONSTRAINT)) return;
		Vector n = tr.plane.normal; if (VectorNormalize(n) < 0.01f) return;
		Vector origin; QAngle angles;
		const char* wheelModel = g_GabeWheelModels[clamp(m_nWheelModel, 0, (int)ARRAYSIZE(g_GabeWheelModels) - 1)];
		if (!filesystem->FileExists(wheelModel, "GAME") || !GabeSurfaceModelPose(wheelModel, tr.endpos, n, true, origin, angles, m_nWheelAxle))
		{
			CGabeServerFuncs::HudText(player, "Wheel model unavailable.", 255, 100, 100);
			return;
		}
		CBaseEntity* wheel = CreateEntityByName("prop_physics"); if (!wheel) return;
		wheel->SetModel(wheelModel); wheel->SetAbsOrigin(origin); wheel->SetAbsAngles(angles);
		if (DispatchSpawn(wheel) < 0) return;
		wheel->Activate();
		IPhysicsObject* wp = wheel->VPhysicsGetObject(); IPhysicsObject* cp = ent->VPhysicsGetObject();
		if (!wp || !cp) { UTIL_Remove(wheel); return; }
		// A real physics prop, not parented to the chassis: it must rotate freely.
		wp->EnableMotion(true);
		Vector pivot = wheel->WorldSpaceCenter();
		// Use the center along the axle line, not a trace point on the tire rim.
		CGabeConstructionDevice* d = static_cast<CGabeConstructionDevice*>(CreateEntityByName("gabe_construction_device"));
		if (!d) { UTIL_Remove(wheel); return; }
		d->m_Mode = MODE_WHEEL; d->m_hA = wheel; d->m_hB = ent; d->m_hCreator = player;
		d->m_Key = m_nDeviceKey; d->m_bEnabled = m_nDeviceKey == 0; d->m_bOwnsWheel = true;
		d->m_Value = fabsf(m_flWheelSpeed) * (m_nWheelDirection ? -1.0f : 1.0f); d->m_Force = m_flWheelTorque; d->m_flLastDriveThink = gpGlobals->curtime;
		QAngle physAngles; wp->GetPosition(NULL, &physAngles); VectorRotate(n, physAngles, d->m_Axis);
		wp->WorldToLocal(&d->m_LocalA, pivot); cp->WorldToLocal(&d->m_LocalB, pivot);
		d->SetAbsOrigin(pivot);
		if (DispatchSpawn(d) < 0) { UTIL_Remove(wheel); return; }
		IPhysicsConstraint* joint = CGabeServerFuncs::Gabe_CreateHinge(wheel, ent, pivot, n);
		if (!joint) { UTIL_Remove(d); return; }
		d->m_hJoint = GabeUndo_OwnConstraint(joint);
		if (!d->m_hJoint) { UTIL_Remove(d); return; }
		if (!PhysEntityCollisionsAreDisabled(wheel, ent)) { PhysDisableEntityCollisions(wheel, ent); d->m_bDisabledCollision = true; }
		d->Activate(); GabeLimit_Track(player, wheel, GL_PROP); GabeLimit_Track(player, d, GL_CONSTRAINT);
		GabeUndo_AddEntity(player, d, "Wheel"); wp->Wake(); cp->Wake();
		CGabeServerFuncs::HudText(player, "Wheel mounted on surface axis.", 150, 255, 150);
		return;
	}
	if (secondary)
	{
		if (m_hConstraintTarget1) { m_hConstraintTarget1 = NULL; return; }
		if (!target) return;
		CBaseEntity* e = NULL;
		while ((e = gEntList.FindEntityByClassname(e, "gabe_construction_device")) != NULL)
		{
			CGabeConstructionDevice* d = static_cast<CGabeConstructionDevice*>(e);
			if (d->m_Mode == mode && d->m_hCreator.Get() == player && !d->IsMarkedForDeletion() && (d->m_hA.Get() == ent || d->m_hB.Get() == ent)) UTIL_Remove(d);
		}
		return;
	}
	if (!target) return;
	const bool pair = mode == MODE_NOCOLLIDE || mode == MODE_SUSPENSION;
	CBaseEntity* a = ent; CBaseEntity* b = NULL;
	Vector localA = vec3_origin, localB = vec3_origin, axis = vec3_origin;
	if (pair)
	{
		if (!m_hConstraintTarget1)
		{
			m_hConstraintTarget1 = ent; IPhysicsObject* p = ent->VPhysicsGetObject();
			p->WorldToLocal(&m_vecConstraintLocal1, tr.endpos);
			QAngle ang; p->GetPosition(NULL, &ang); VectorRotate(tr.plane.normal, ang, m_vecBuildAxis);
			CGabeServerFuncs::HudText(player, "First prop selected. Select second prop.", 150, 255, 150); return;
		}
		a = m_hConstraintTarget1.Get(); b = ent; m_hConstraintTarget1 = NULL;
		if (!ExtendedPhysicsTarget(a) || a == b) return;
		localA = m_vecConstraintLocal1; b->VPhysicsGetObject()->WorldToLocal(&localB, tr.endpos); axis = m_vecBuildAxis;
	}
	if ((mode == MODE_PROXIMITY || mode == MODE_TIMER) && m_nLogicKey == 0) { CGabeServerFuncs::HudText(player, "Choose a numpad group first.", 255, 180, 100); return; }
	CBaseEntity* e = NULL;
	while ((e = gEntList.FindEntityByClassname(e, "gabe_construction_device")) != NULL)
	{
		CGabeConstructionDevice* d = static_cast<CGabeConstructionDevice*>(e);
		if (d->IsMarkedForDeletion()) continue;
		if (d->m_Mode == mode && ((d->m_hA.Get() == a && d->m_hB.Get() == b) || (b && d->m_hA.Get() == b && d->m_hB.Get() == a))) { CGabeServerFuncs::HudText(player, "Device already exists.", 255, 180, 100); return; }
		if (b && mode == MODE_NOCOLLIDE && d->m_bDisabledCollision && ((d->m_hA.Get() == a && d->m_hB.Get() == b) || (d->m_hA.Get() == b && d->m_hB.Get() == a))) return;
	}
	if (mode == MODE_NOCOLLIDE && PhysEntityCollisionsAreDisabled(a, b)) return;
	if (!GabeLimit_Check(player, GL_CONSTRAINT)) return;
	CGabeConstructionDevice* d = static_cast<CGabeConstructionDevice*>(CreateEntityByName("gabe_construction_device")); if (!d) return;
	d->m_Mode = mode; d->m_hA = a; d->m_hB = b; d->m_hCreator = player; d->m_Key = (mode == MODE_PROXIMITY || mode == MODE_TIMER) ? m_nLogicKey : m_nDeviceKey;
	d->m_LocalA = localA; d->m_LocalB = localB; d->m_Axis = axis;
	d->m_bEnabled = mode != MODE_SUSPENSION || m_nDeviceKey == 0;
	d->m_Strength = m_flToolStrength; d->m_Damping = m_flSpringDamping; d->m_Force = m_flWheelTorque;
	d->m_Value = mode == MODE_SUSPENSION ? m_flSpringLength : mode == MODE_PROXIMITY ? m_flSensorRadius : m_flTimerInterval;
	d->m_flNextPulse = gpGlobals->curtime + m_flTimerInterval;
	d->SetAbsOrigin(a->GetAbsOrigin()); if (DispatchSpawn(d) < 0) return;
	if (mode == MODE_NOCOLLIDE && !PhysEntityCollisionsAreDisabled(a, b)) { PhysDisableEntityCollisions(a, b); d->m_bDisabledCollision = true; }
	d->Activate(); GabeLimit_Track(player, d, GL_CONSTRAINT);
	GabeUndo_AddEntity(player, d, mode == MODE_NOCOLLIDE ? "No Collide" : mode == MODE_SUSPENSION ? "Suspension" : mode == MODE_PROXIMITY ? "Proximity Switch" : "Timer");
	CGabeServerFuncs::HudText(player, "Construction device created.", 150, 255, 150);
}

void CWeaponMultitool::ApplyExtendedTool(CBaseEntity* pEnt, bool secondary)
{
	CBasePlayer* player = ToBasePlayer(GetOwner());
	if (!player) return;
	const int mode = m_nMultitoolMode;
	if ((mode >= MODE_FREEZE || mode == MODE_HOVERBALL) &&
		!(player->m_afButtonPressed & (secondary ? IN_ATTACK2 : IN_ATTACK))) return;
	if (secondary && (mode == MODE_EMITTER || mode == MODE_LAMP))
	{
		if (!RemoveGabeEffect(player, mode == MODE_LAMP, mode == MODE_EMITTER))
			CGabeServerFuncs::HudText(player, "Aim at the base of your effect.", 255, 180, 100);
		return;
	}
	Vector forward; player->EyeVectors(&forward);
	trace_t tr;
	UTIL_TraceLine(player->EyePosition(), player->EyePosition() + forward * 2000,
		MASK_SOLID, player, COLLISION_GROUP_NONE, &tr);
	if (mode >= MODE_WHEEL && secondary && m_hConstraintTarget1) { m_hConstraintTarget1 = NULL; return; }
	if (!tr.DidHit() || tr.startsolid || (tr.surface.flags & SURF_SKY)) return;
	pEnt = tr.m_pEnt;
	if (mode >= MODE_WHEEL && mode < MODE_MAX) { ApplyConstructionTool(player, pEnt, tr, secondary); return; }
	if (!pEnt) return;
	if (mode == MODE_SCALE) return; // handled by ItemPostFrame
	if (mode == MODE_EMITTER || mode == MODE_LAMP)
	{
		if (secondary) return;
		GabeLimitType deviceLimit = mode == MODE_EMITTER ? GL_EMITTER : GL_LAMP;
		if (!GabeLimit_Check(player, deviceLimit)) return;
		static const char* const classes[] = { "env_spark", "env_steam", "env_steam", "env_smokestack", "env_smokestack", "env_smokestack" };
		const int type = clamp(m_nEmitterType, 0, 5);
		CBaseEntity* e = CreateEntityByName(mode == MODE_EMITTER ? classes[type] : "point_spotlight");
		if (!e) return;
		e->SetAbsOrigin(tr.endpos + tr.plane.normal * 4);
		QAngle angle; VectorAngles(tr.plane.normal, angle); e->SetAbsAngles(angle);
		e->KeyValue("targetname", "gabe_tool_effect");
		char buffer[64];
		if (mode == MODE_LAMP)
		{
			Q_snprintf(buffer, sizeof(buffer), "%.0f", m_flLampLength); e->KeyValue("spotlightlength", buffer);
			Q_snprintf(buffer, sizeof(buffer), "%.0f", m_flLampWidth); e->KeyValue("spotlightwidth", buffer);
			Q_snprintf(buffer, sizeof(buffer), "%d %d %d", (m_iLampRGB >> 16) & 255, (m_iLampRGB >> 8) & 255, m_iLampRGB & 255);
			e->KeyValue("rendercolor", buffer); e->KeyValue("spawnflags", "1");
		}
		else if (type == 0)
		{
			Q_snprintf(buffer, sizeof(buffer), "%.2f", clamp(10.0f / m_flEmitterRate, 0.1f, 5.0f));
			e->KeyValue("MaxDelay", buffer); e->KeyValue("spawnflags", "64");
		}
		else if (type <= 2)
		{
			e->KeyValue("Type", type == 2 ? "1" : "0");
			e->KeyValue("InitialState", "1"); e->KeyValue("Speed", "80");
			e->KeyValue("StartSize", "8"); e->KeyValue("EndSize", "48");
			e->KeyValue("JetLength", "160"); e->KeyValue("SpreadSpeed", "15");
			Q_snprintf(buffer, sizeof(buffer), "%.0f", m_flEmitterRate); e->KeyValue("Rate", buffer);
			e->KeyValue("rendercolor", "255 255 255"); e->KeyValue("renderamt", "180");
		}
		else
		{
			e->KeyValue("InitialState", "1"); e->KeyValue("SmokeMaterial", "particle/SmokeStack.vmt");
			e->KeyValue("BaseSpread", "8"); e->KeyValue("SpreadSpeed", "12");
			e->KeyValue("Speed", type == 5 ? "20" : "65");
			e->KeyValue("StartSize", "12"); e->KeyValue("EndSize", "64"); e->KeyValue("JetLength", "220");
			Q_snprintf(buffer, sizeof(buffer), "%.0f", m_flEmitterRate); e->KeyValue("Rate", buffer);
			e->KeyValue("rendercolor", type == 4 ? "45 45 45" : "220 220 220");
			e->KeyValue("renderamt", type == 5 ? "65" : "180");
		}
		if (DispatchSpawn(e) < 0) return;
		e->SetOwnerEntity(player);
		if (mode == MODE_LAMP)
		{
			// Register an undo controller, not the raw spotlight. Its
			// removal explicitly shuts down the beam and light endpoint.
			CGabeLampUndo* undo = static_cast<CGabeLampUndo*>(
				CreateEntityByName("gabe_lamp_undo"));
			if (!undo)
			{
				UTIL_Remove(e);
				return;
			}
			undo->SetAbsOrigin(e->GetAbsOrigin());
			undo->m_hLamp = e;
			if (DispatchSpawn(undo) < 0)
			{
				UTIL_Remove(e);
				return;
			}
			undo->SetOwnerEntity(player);
			undo->Activate();
			e->Activate();
			GabeLimit_Track(player, e, deviceLimit);
			GabeUndo_AddEntity(player, undo, "Lamp");
		}
		else
		{
			e->Activate();
			GabeLimit_Track(player, e, deviceLimit);
			GabeUndo_AddEntity(player, e, "Emitter");
		}
		return;
	}
	if (mode == MODE_BUTTON || mode == MODE_DOOR)
	{
		if (secondary) return;
		if (mode == MODE_BUTTON && (FClassnameIs(pEnt, "func_button") || FClassnameIs(pEnt, "func_rot_button")))
			pEnt->AcceptInput("Press", player, this, variant_t(), 0);
		else if (mode == MODE_DOOR && (FClassnameIs(pEnt, "func_door") || FClassnameIs(pEnt, "func_door_rotating") || FClassnameIs(pEnt, "prop_door_rotating")))
			pEnt->AcceptInput("Toggle", player, this, variant_t(), 0);
		return;
	}
	if (!ExtendedPhysicsTarget(pEnt))
	{
		CGabeServerFuncs::HudText(player, "Aim at a physics prop.", 255, 100, 100); return;
	}
	IPhysicsObject* phys = pEnt->VPhysicsGetObject();
	if (mode >= MODE_FREEZE && mode < MODE_MAX)
	{
		Vector zero = vec3_origin;
		AngularImpulse angularZero(0, 0, 0);
		switch (mode)
		{
		case MODE_FREEZE:
			if (!secondary) phys->SetVelocity(&zero, &angularZero);
			phys->EnableMotion(secondary); break;
		case MODE_GRAVITY: phys->EnableGravity(secondary); break;
		case MODE_BRAKE: if (!secondary) phys->SetVelocity(&zero, &angularZero); break;
		case MODE_LAUNCH:
			if (secondary) phys->SetVelocity(&zero, &angularZero);
			else if (phys->IsMotionEnabled()) { Vector vel = forward * m_flLaunchSpeed; phys->SetVelocity(&vel, NULL); }
			break;
		case MODE_ALIGN:
		{
			Vector pos; QAngle old; phys->GetPosition(&pos, &old);
			QAngle ang = vec3_angle;
			if (!secondary) { ang.y = floorf(old.y / 90.0f + 0.5f) * 90.0f; }
			phys->SetPosition(pos, ang, true);
		}
		break;
		case MODE_OPACITY:
			pEnt->SetRenderMode(secondary ? kRenderNormal : kRenderTransColor);
			pEnt->SetRenderColorA(secondary ? 255 : (int)m_flOpacity); break;
		case MODE_DRAG: phys->EnableDrag(!secondary); break;
		case MODE_SPIN:
		{
			AngularImpulse spin(0, 0, secondary ? 0.0f : m_flSpinSpeed);
			if (phys->IsMotionEnabled()) phys->SetVelocity(NULL, &spin);
		}
		break;
		}
		if (phys->IsMotionEnabled()) phys->Wake();
		CGabeServerFuncs::HudText(player, "Tool applied.", 150, 255, 150);
		return;
	}
	if (mode == MODE_WEIGHT)
	{
		if (!secondary) phys->SetMass((m_flToolWeight));
		CGabeServerFuncs::HudText(player, UTIL_VarArgs("Mass: %.1f kg", phys->GetMass()), 200, 255, 200); return;
	}
	if (mode == MODE_PHYSICAL)
	{
		if (secondary) phys->EnableGravity(!phys->IsGravityEnabled());
		else { float damping = (m_flToolDamping); phys->SetDamping(&damping, &damping); phys->EnableGravity((m_flToolGravity != 0)); }
		phys->Wake(); return;
	}
	if (mode == MODE_STACKER)
	{
		if (secondary || !FClassnameIs(pEnt, "prop_physics") || pEnt->GetModelName() == NULL_STRING) return;
		Vector mins, maxs; pEnt->CollisionProp()->WorldSpaceAABB(&mins, &maxs);
		Vector origin = pEnt->GetAbsOrigin();
		float step = MAX(2.0f, maxs.z - mins.z + (m_flToolStackGap));
		GabeUndo_Begin(player, "Stacker");
		for (int i = 1; i <= ((int)m_flToolStackCount); ++i)
		{
			Vector pos = origin + Vector(0, 0, step * i);
			trace_t check;
			UTIL_TraceHull(pos, pos, mins - origin, maxs - origin, MASK_SOLID, NULL, COLLISION_GROUP_NONE, &check);
			if (check.startsolid || check.allsolid) break;
			if (!GabeLimit_Check(player, GL_PROP)) break;
			CBaseEntity* copy = CreateEntityByName("prop_physics"); if (!copy) break;
			copy->SetModel(STRING(pEnt->GetModelName())); copy->SetAbsOrigin(pos); copy->SetAbsAngles(pEnt->GetAbsAngles());
			if (DispatchSpawn(copy) < 0) break;
			copy->Activate();
			color32 c = pEnt->GetRenderColor(); copy->SetRenderColor(c.r, c.g, c.b, c.a);
			if (copy->VPhysicsGetObject()) { copy->VPhysicsGetObject()->SetMass(phys->GetMass()); copy->VPhysicsGetObject()->EnableMotion(false); }
			GabeLimit_Track(player, copy, GL_PROP);
			GabeUndo_Add(copy);
		}
		GabeUndo_Finish(); return;
	}
	if (mode < MODE_ELASTIC || mode > MODE_MAGNET) return;
	if (secondary)
	{
		m_hConstraintTarget1 = NULL; m_hConstraintTarget2 = NULL;
		CBaseEntity* e = NULL;
		while ((e = gEntList.FindEntityByClassname(e, "gabe_multitool_device")) != NULL)
		{
			CMultitoolDevice* d = static_cast<CMultitoolDevice*>(e);
			if (d->m_Mode != mode || d->m_hCreator.Get() != player || (d->m_hA.Get() != pEnt && d->m_hB.Get() != pEnt) || d->IsMarkedForDeletion()) continue;
			if (mode == MODE_HYDRAULIC || mode == MODE_WINCH) d->m_bReverse = !d->m_bReverse;
			else UTIL_Remove(d);
		}
		return;
	}
	CBaseEntity* a = pEnt; CBaseEntity* b = NULL;
	Vector localA = vec3_origin, localB = vec3_origin;
	if (mode <= MODE_WINCH)
	{
		if (!m_hConstraintTarget1)
		{
			m_hConstraintTarget1 = pEnt;
			phys->WorldToLocal(&m_vecConstraintPos1, tr.endpos);
			CGabeServerFuncs::HudText(player, "First anchor selected. Select another prop.", 200, 255, 255); return;
		}
		a = m_hConstraintTarget1.Get(); b = pEnt; localA = m_vecConstraintPos1;
		m_hConstraintTarget1 = NULL;
		if (!ExtendedPhysicsTarget(a) || a == b) return;
		phys->WorldToLocal(&localB, tr.endpos);
	}
	CBaseEntity* e = NULL;
	while ((e = gEntList.FindEntityByClassname(e, "gabe_multitool_device")) != NULL)
	{
		CMultitoolDevice* d = static_cast<CMultitoolDevice*>(e);
		if (d->m_Mode == mode && !d->IsMarkedForDeletion() && ((d->m_hA.Get() == a && d->m_hB.Get() == b) || (b && d->m_hA.Get() == b && d->m_hB.Get() == a)))
		{
			if (mode == MODE_HOVERBALL && d->m_hCreator.Get() == player)
			{
				Vector pos; phys->GetPosition(&pos, NULL);
				d->m_Height = pos.z + m_flHoverOffset;
				d->m_flStrength = m_flToolStrength;
				d->m_flHoverDamping = m_flHoverDamping;
				d->m_nActivationKey = m_nDeviceKey;
				d->m_bDisabled = m_nDeviceKey != 0;
				CGabeServerFuncs::HudText(player, "Hoverball updated.", 150, 255, 150); return;
			}
			CGabeServerFuncs::HudText(player, "Device already exists.", 255, 150, 100); return;
		}
	}
	if (!GabeLimit_Check(player, GL_CONSTRAINT)) return;
	CMultitoolDevice* d = static_cast<CMultitoolDevice*>(CreateEntityByName("gabe_multitool_device")); if (!d) return;
	d->m_hA = a; d->m_hB = b; d->m_hCreator = player; d->m_Mode = mode;
	d->m_nActivationKey = m_nDeviceKey; d->m_bDisabled = m_nDeviceKey != 0;
	d->m_flStrength = (m_flToolStrength); d->m_flMotorSpeed = (m_flToolMotorSpeed); d->m_flMagnetRadius = (m_flToolMagnetRadius);
	d->m_LocalA = localA; d->m_LocalB = localB; d->m_Height = a->GetAbsOrigin().z;
	Vector physicsPos; a->VPhysicsGetObject()->GetPosition(&physicsPos, NULL);
	d->m_Height = physicsPos.z + (mode == MODE_HOVERBALL ? m_flHoverOffset : 0.0f);
	d->m_flHoverDamping = m_flHoverDamping;
	d->m_Angles = a->GetAbsAngles(); d->m_Start = gpGlobals->curtime; d->m_bReverse = false; d->m_Length = 0;
	if (b) { Vector x, y; a->VPhysicsGetObject()->LocalToWorld(&x, localA); b->VPhysicsGetObject()->LocalToWorld(&y, localB); d->m_Length = MAX(16.0f, (y - x).Length()); }
	if (DispatchSpawn(d) < 0) return;
	d->Activate();
	GabeLimit_Track(player, d, GL_CONSTRAINT);
	GabeUndo_AddEntity(player, d, g_szModeNames[mode]);
	CGabeServerFuncs::HudText(player, "Device created.", 150, 255, 150);
}

void CWeaponMultitool::ShowDistance(CBaseEntity* pEnt)
{
	CBasePlayer* pPlayer = ToBasePlayer(GetOwner());
	if (!pPlayer) return;

	float flDist = (pEnt->GetAbsOrigin() - pPlayer->EyePosition()).Length();
	CGabeServerFuncs::HudText(pPlayer, UTIL_VarArgs("Distance: %.1f units", flDist), 200, 255, 200);
}


void CWeaponMultitool::FinishScaleGesture(bool apply)
{
    CBaseAnimating *anim = m_hScaleTarget.Get() ? m_hScaleTarget->GetBaseAnimating() : NULL;
    m_hScaleTarget = NULL;
    m_nScaleButton = 0;
    if (!anim) return;
    // Restore the original visual size before attempting the physical rebuild.
    anim->SetModelScale(m_flScaleStart, 0.0f);
    if (!apply) return;
    float desired = clamp(m_flScalePreview, 0.1f, 20.0f);
    // Quantize final sizes to reduce collision cache churn.
    desired = clamp(floorf(desired * 20.0f + 0.5f) / 20.0f, 0.1f, 20.0f);
    CBasePlayer *player = ToBasePlayer(GetOwner());
    if (!GabeScaleProp(anim, desired))
    {
        if (player) CGabeServerFuncs::HudText(player, "Scale failed: release or unconstrain prop first.", 255, 120, 100);
        return;
    }
    if (player) CGabeServerFuncs::HudText(player, UTIL_VarArgs("Model + VPhysics scale: %.2fx", desired), 200, 255, 160);
}

void CWeaponMultitool::UpdateScaleGesture(CBasePlayer *player)
{
    const int buttons = player->m_nButtons & (IN_ATTACK | IN_ATTACK2);
    if (m_nScaleButton)
    {
        if (!m_hScaleTarget.Get()) { m_nScaleButton = 0; return; }
        if (!(buttons & m_nScaleButton))
        {
            if (gpGlobals->curtime - m_flScaleStarted < 0.2f)
                m_flScalePreview = m_nScaleButton == IN_ATTACK ? m_flScaleSetting : 1.0f;
            FinishScaleGesture(true);
            return;
        }
        CBaseAnimating *anim = m_hScaleTarget->GetBaseAnimating();
        if (!anim) { FinishScaleGesture(false); return; }
        if (gpGlobals->curtime - m_flScaleStarted < 0.2f) return;
        float dt = clamp(gpGlobals->curtime - m_flScaleLast, 0.0f, 0.1f);
        m_flScaleLast = gpGlobals->curtime;
        m_flScalePreview = clamp(m_flScalePreview * powf(2.0f, m_nScaleButton == IN_ATTACK ? dt : -dt), 0.1f, 20.0f);
        anim->SetModelScale(m_flScalePreview, 0.0f);
        return;
    }
    int pressed = player->m_afButtonPressed & (IN_ATTACK | IN_ATTACK2);
    if (!pressed) return;
    CBaseEntity *target = FindEntityInFront();
    if (!target || (!FClassnameIs(target, "prop_physics") && !FClassnameIs(target, "prop_physics_multiplayer"))) return;
    CBaseAnimating *anim = target->GetBaseAnimating();
    IPhysicsObject *phys = target->VPhysicsGetObject();
    if (!anim || !phys || phys->IsStatic() || phys->IsAttachedToConstraint(false) ||
        phys->GetShadowController() || (phys->GetGameFlags() & (FVPHYSICS_PLAYER_HELD | FVPHYSICS_MULTIOBJECT_ENTITY))) return;
    m_hScaleTarget = target;
    m_nScaleButton = (pressed & IN_ATTACK) ? IN_ATTACK : IN_ATTACK2;
    m_flScaleStart = m_flScalePreview = anim->GetModelScale();
    m_flScaleStarted = m_flScaleLast = gpGlobals->curtime;
}

bool CWeaponMultitool::Holster(CBaseCombatWeapon *pSwitchingTo)
{
    FinishScaleGesture(false);
    return BaseClass::Holster(pSwitchingTo);
}

void CWeaponMultitool::Drop(const Vector &velocity)
{
    FinishScaleGesture(false);
    BaseClass::Drop(velocity);
}

void CWeaponMultitool::UpdateOnRemove()
{
    FinishScaleGesture(false);
    BaseClass::UpdateOnRemove();
}


void CWeaponMultitool::ItemPostFrame()
{
	CBasePlayer* pPlayer = ToBasePlayer(GetOwner());
	if (!pPlayer) { FinishScaleGesture(false); return; }
	if (!GabePermissionAllowed(pPlayer, sbox_multitool, "Multitool", (pPlayer->m_nButtons & (IN_ATTACK | IN_ATTACK2)) != 0))
	{
		FinishScaleGesture(false);
		m_hConstraintTarget1 = NULL; m_hConstraintTarget2 = NULL; return;
	}

	MultitoolMode_t newMode = StringToMode(mtool_mode.GetString());
	if (newMode == MODE_MAX)
	{
		static char lastInvalid[256] = "";
		if (Q_strcmp(lastInvalid, mtool_mode.GetString()))
		{
			Warning("[Multitool] Invalid mode '%s'; retaining ID %d\n", mtool_mode.GetString(), m_nMultitoolMode);
			Q_strncpy(lastInvalid, mtool_mode.GetString(), sizeof(lastInvalid));
		}
	}

	if (newMode != MODE_MAX && newMode != m_nMultitoolMode)
	{
		m_hConstraintTarget1 = NULL;
		m_hConstraintTarget2 = NULL;
		m_hFaceTarget = NULL;
		FinishScaleGesture(false);
		m_nMultitoolMode = newMode;
		Msg("[Multitool] Active mode: %s (ID %d)\n", mtool_mode.GetString(), m_nMultitoolMode);
		SendHudUpdate();
	}

	if (m_nMultitoolMode == MODE_SCALE)
	{
		UpdateScaleGesture(pPlayer);
		return;
	}
	SyncConstraintMode();

	// Apply facial edits only on explicit input, not every weapon frame.

	if (m_nMultitoolMode == MODE_DUPLICATE && m_DupeData.valid)
	{
		trace_t tr;

		Vector start = pPlayer->EyePosition();
		Vector forward;
		pPlayer->EyeVectors(&forward);

		Vector end = start + forward * 4096.0f;

		UTIL_TraceLine(
			start,
			end,
			MASK_SOLID,
			pPlayer,
			COLLISION_GROUP_NONE,
			&tr
		);

		if (tr.fraction < 1.0f)
		{
			Vector renderOrigin = tr.endpos + tr.plane.normal * 2.0f;

			// Draw bounding box preview
			NDebugOverlay::BoxAngles(
				renderOrigin,
				m_DupeData.mins,
				m_DupeData.maxs,
				m_DupeData.angles,
				0, 255, 0,   // Green
				40,          // Alpha
				0.0f         // Duration 0 = draw for one frame (we redraw every frame)
			);
		}
	}

	BaseClass::ItemPostFrame();
}

// Spawnmenu property bridge. No reload/use-key property cycling.
void CWeaponMultitool::ClearToolConstraints()
{
	CBasePlayer* player = ToBasePlayer(GetOwner());
	if (!player || !GabePermissionAllowed(player, sbox_multitool, "Multitool") ||
		!GabePermissionAllowed(player, sbox_constraints, "Constraints")) return;
	for (int i = 0; i < m_Constraints.Count(); ++i)
	{
		CBaseEntity* ent = m_Constraints[i].Get();
		if (ent && !ent->IsMarkedForDeletion()) UTIL_Remove(ent);
	}
	m_Constraints.RemoveAll();
	m_hConstraintTarget1 = NULL;
	m_hConstraintTarget2 = NULL;
	CGabeServerFuncs::HudText(player, "Constraints cleared.", 255, 200, 100);
}

void CWeaponMultitool::ClearPointMessages()
{
	CBasePlayer* player = ToBasePlayer(GetOwner());
	if (!player || !GabePermissionAllowed(player, sbox_multitool, "Multitool")) return;
	for (int i = 0; i < m_PointMessages.Count(); ++i)
	{
		CBaseEntity* ent = m_PointMessages[i].Get();
		if (ent && !ent->IsMarkedForDeletion()) UTIL_Remove(ent);
	}
	m_PointMessages.RemoveAll();
	CGabeServerFuncs::HudText(player, "Point messages cleared.", 255, 200, 100);
}

bool CWeaponMultitool::SetToolProperty(const char* property, const char* value)
{
	CBasePlayer* player = ToBasePlayer(GetOwner());
	if (!player || !property || !value || !GabePermissionAllowed(player, sbox_multitool, "Multitool")) return false;
	int index = -1;
	if (!Q_stricmp(property, "facebatch"))
	{
		if (StringToMode(mtool_mode.GetString()) != MODE_FACEPOSER || Q_strlen(value) != GABE_FACE_COUNT * 2) return false;
		float weights[GABE_FACE_COUNT];
		for (int i = 0; i < GABE_FACE_COUNT; ++i) {
			int n = 0;
			for (int j = 0; j < 2; ++j) {
				char c = value[i * 2 + j];
				int digit = (c >= '0' && c <= '9') ? c - '0' : (c >= 'A' && c <= 'F') ? c - 'A' + 10 : -1;
				if (digit < 0) return false;
				n = n * 16 + digit;
			}
			if (n > 200) return false;
			weights[i] = (n - 100) / 50.0f;
		}
		for (int i = 0; i < GABE_FACE_COUNT; ++i) m_flFaceWeights[i] = weights[i];
		m_bCustomFace = true;
		ApplyCustomFace(dynamic_cast<CBaseFlex*>(m_hFaceTarget.Get()));
		return true;
	}
	if (!Q_strnicmp(property, "faceflex_", 9) || !Q_stricmp(property, "facepreset") || !Q_stricmp(property, "facereset"))
	{
		if (StringToMode(mtool_mode.GetString()) != MODE_FACEPOSER) return false;
		char* end = NULL; double n = strtod(value, &end);
		if (end == value || *end || !(n >= -2 && n <= 1000)) return false;
		if (!Q_stricmp(property, "facereset")) { for (int i = 0; i < GABE_FACE_COUNT; ++i) m_flFaceWeights[i] = 0; }
		else if (!Q_stricmp(property, "facepreset")) {
			if (n != (int)n || n < 0 || n >= ARRAYSIZE(g_GabeExpressions)) return false;
			for (int i = 0; i < GABE_FACE_COUNT; ++i) if (g_GabeExpressions[(int)n].values[i] != -99.0f) m_flFaceWeights[i] = clamp(g_GabeExpressions[(int)n].values[i], -2.0f, 2.0f);
		}
		else {
			char* tail = NULL; long i = strtol(property + 9, &tail, 10);
			if (tail == property + 9 || *tail || i < 0 || i >= GABE_FACE_COUNT || n>2) return false;
			m_flFaceWeights[i] = (float)n;
		}
		m_bCustomFace = true;
		ApplyCustomFace(dynamic_cast<CBaseFlex*>(m_hFaceTarget.Get()));
		return true;
	}
	if (!Q_stricmp(property, "color") || !Q_stricmp(property, "lightcolor"))
	{
		for (int i = 0; i < g_ColorPresets_COUNT; ++i)
			if (!Q_stricmp(value, g_ColorPresets[i].name)) { index = i; break; }
		if (index < 0) return false;
		if (!Q_stricmp(property, "color")) { m_nColorIndex = index; m_iCustomRGB = -1; }
		else { m_nLightWatermelonColor = index; m_iCustomLightRGB = -1; }
	}
	else if (!Q_stricmp(property, "rgb") || !Q_stricmp(property, "lightrgb"))
	{
		char* end = NULL; long rgb = strtol(value, &end, 10);
		if (end == value || *end || rgb < 0 || rgb > 0xFFFFFF) return false;
		if (!Q_stricmp(property, "rgb")) m_iCustomRGB = (int)rgb;
		else m_iCustomLightRGB = (int)rgb;
	}
	else if (!Q_stricmp(property, "emitter_type") || !Q_stricmp(property, "emitter_rate") ||
		!Q_stricmp(property, "lamp_length") || !Q_stricmp(property, "lamp_width") || !Q_stricmp(property, "lamprgb"))
	{
		char* end = NULL; double n = strtod(value, &end);
		if (end == value || *end || !(n >= 0 && n <= 16777215)) return false;
		if (!Q_stricmp(property, "emitter_type")) { if (n != (int)n || n > 5) return false; m_nEmitterType = (int)n; }
		else if (!Q_stricmp(property, "emitter_rate")) m_flEmitterRate = clamp((float)n, 2.0f, 60.0f);
		else if (!Q_stricmp(property, "lamp_length")) m_flLampLength = clamp((float)n, 64.0f, 1024.0f);
		else if (!Q_stricmp(property, "lamp_width")) m_flLampWidth = clamp((float)n, 8.0f, 128.0f);
		else { if (n != (int)n) return false; m_iLampRGB = (int)n; }
	}
	else if (!Q_stricmp(property, "wheel_model") || !Q_stricmp(property, "wheel_axle") ||
		!Q_stricmp(property, "wheel_direction") || !Q_stricmp(property, "thruster_direction"))
	{
		char* end = NULL; long n = strtol(value, &end, 10);
		if (end == value || *end || n < 0) return false;
		if (!Q_stricmp(property, "wheel_model")) {
			if (n >= ARRAYSIZE(g_GabeWheelModels)) return false;
			m_nWheelModel = (int)n;
		}
		else if (!Q_stricmp(property, "wheel_axle")) { if (n > 3)return false; m_nWheelAxle = (int)n; }
		else if (!Q_stricmp(property, "wheel_direction")) { if (n > 1)return false; m_nWheelDirection = (int)n; }
		else { if (n > 5)return false; m_nThrusterDirection = (int)n; }
	}
	else if (!Q_stricmp(property, "thruster_key") || !Q_stricmp(property, "device_key") || !Q_stricmp(property, "logic_key"))
	{
		char* end = NULL; long key = strtol(value, &end, 10);
		if (end == value || *end || key < 0 || key > 10) return false;
		if (!Q_stricmp(property, "thruster_key")) m_nThrusterKey = (int)key;
		else if (!Q_stricmp(property, "logic_key")) m_nLogicKey = (int)key;
		else m_nDeviceKey = (int)key;
	}
	else if (!Q_stricmp(property, "thruster_force") || !Q_stricmp(property, "balloon_lift"))
	{
		char* end = NULL; double n = strtod(value, &end);
		if (end == value || *end || !(n >= 100 && n <= 40000)) return false;
		if (!Q_stricmp(property, "thruster_force")) m_flThrusterForce = (float)n;
		else { m_flBalloonLift = clamp((float)n, 100.0f, 1000.0f); m_nBalloonLiftIndex = clamp((int)(m_flBalloonLift / 100) - 1, 0, 9); }
	}
	else if (!Q_stricmp(property, "rope_width") || !Q_stricmp(property, "rope_extra") ||
		!Q_stricmp(property, "rope_segments") || !Q_stricmp(property, "rope_material") || !Q_stricmp(property, "slider_travel"))
	{
		if (!GabePermissionAllowed(player, sbox_constraints, "Constraints")) return false;
		char* end = NULL; double n = strtod(value, &end);
		if (end == value || *end || !(n >= 0 && n <= 4096)) return false;
		if (!Q_stricmp(property, "rope_width")) m_flRopeWidth = clamp((float)n, 0.5f, 16.0f);
		else if (!Q_stricmp(property, "rope_extra")) m_flRopeExtra = clamp((float)n, 0.0f, 512.0f);
		else if (!Q_stricmp(property, "rope_segments")) m_nRopeSegments = clamp((int)n, 2, 32);
		else if (!Q_stricmp(property, "slider_travel")) m_flSliderTravel = clamp((float)n, 1.0f, 1024.0f);
		else { if (n != (int)n || n >= ARRAYSIZE(g_RopeMaterials)) return false; m_nRopeMaterial = (int)n; }
	}
	else if (!Q_stricmp(property, "constraint"))
	{
		if (!GabePermissionAllowed(player, sbox_constraints, "Constraints")) return false;
		for (int i = 0; i < g_szConstraintTypes_COUNT; ++i)
			if (!Q_stricmp(value, g_szConstraintTypes[i])) { index = i; break; }
		if (index < 0) return false;
		m_nConstraintType = index;
		m_hConstraintTarget1 = NULL;
		m_hConstraintTarget2 = NULL;
	}
	else if (!Q_stricmp(property, "decal") || !Q_stricmp(property, "material"))
	{
		bool decal = !Q_stricmp(property, "decal");
		char normalized[128]; Q_strncpy(normalized, value, sizeof(normalized));
		for (char* p = normalized; *p; ++p) if (*p == '_') *p = decal ? '.' : ' ';
		if (!decal && !Q_stricmp(normalized, "glowshell")) Q_strncpy(normalized, "Glow Shell", sizeof(normalized));
		for (int i = 0; i < (decal ? DECAL_COUNT : RENDERFX_COUNT); ++i)
			if (!Q_stricmp(normalized, decal ? g_DecalNames[i] : g_RenderFxModes[i].name)) { index = i; break; }
		if (index < 0) return false;
		if (decal) m_nDecalIndex = index; else m_nMaterialIndex = index;
	}
	else if (!Q_stricmp(property, "face"))
	{
		for (int i = 0; i < FACE_COUNT; ++i)
			if (!Q_stricmp(value, g_FacePresets[i].name)) { index = i; break; }
		if (index < 0) return false;
		m_nFaceIndex = index;
		m_bCustomFace = false;
		m_hFaceTarget = NULL; // Apply the new preset on the next click only.
	}
	else if (!Q_stricmp(property, "balloon"))
	{
		char* end = NULL; long lift = strtol(value, &end, 10);
		if (end == value || *end || lift < 100 || lift > 1000 || lift % 100) return false;
		m_nBalloonLiftIndex = (int)(lift / 100 - 1); m_flBalloonLift = (float)lift;
	}
	else if (!Q_stricmp(property, "pointmessage_text"))
	{
		if (!GabePermissionAllowed(player, sbox_multitool, "Multitool"))
			return false;

		if (!value || !value[0])
			return false;

		Q_strncpy(
			m_szPointMessageText,
			value,
			sizeof(m_szPointMessageText)
		);

		SendHudUpdate();
		return true;
	}
	else if (!Q_stricmp(property, "thruster"))
	{
		if (!Q_stricmp(value, "low")) m_nThrusterPower = 0;
		else if (!Q_stricmp(value, "medium")) m_nThrusterPower = 1;
		else if (!Q_stricmp(value, "high")) m_nThrusterPower = 2;
		else return false;
		m_flThrusterForce = 0;
	}
	else if (!Q_stricmp(property, "action"))
	{
		if (!Q_stricmp(value, "clearconstraints"))
		{
			if (!GabePermissionAllowed(player, sbox_constraints, "Constraints")) return false;
			ClearToolConstraints();
		}
		else if (!Q_stricmp(value, "clearpointmessages")) ClearPointMessages();
		else return false;
	}
	else
	{
		char* end = NULL;
		double number = strtod(value, &end);
		if (end == value || *end || !(number >= -1000000.0 && number <= 1000000.0)) return false;
		if (!Q_stricmp(property, "scale"))
		{
			if (number < 0.1 || number > 20.0) return false;
			m_flScaleSetting = (float)number;
		}
		else if (!Q_stricmp(property, "weight"))
		{
			m_flToolWeight = clamp((float)number, 1.0f, 5000.0f);
		}
		else if (!Q_stricmp(property, "gravity"))
		{
			m_flToolGravity = number != 0 ? 1.0f : 0.0f;
		}
		else if (!Q_stricmp(property, "damping"))
		{
			m_flToolDamping = clamp((float)number, 0.0f, 20.0f);
		}
		else if (!Q_stricmp(property, "stack_count"))
		{
			if (!GabePermissionAllowed(player, sbox_duplication, "Duplication")) return false;
			m_flToolStackCount = (float)(int)clamp((float)number, 1.0f, 12.0f);
		}
		else if (!Q_stricmp(property, "stack_gap"))
		{
			if (!GabePermissionAllowed(player, sbox_duplication, "Duplication")) return false;
			m_flToolStackGap = clamp((float)number, 1.0f, 128.0f);
		}
		else if (!Q_stricmp(property, "motor_speed"))
		{
			if (!GabePermissionAllowed(player, sbox_constraints, "Constraints")) return false;
			m_flToolMotorSpeed = clamp((float)number, -720.0f, 720.0f);
		}
		else if (!Q_stricmp(property, "magnet_radius"))
		{
			if (!GabePermissionAllowed(player, sbox_constraints, "Constraints")) return false;
			m_flToolMagnetRadius = clamp((float)number, 32.0f, 512.0f);
		}
		else if (!Q_stricmp(property, "hover_offset")) m_flHoverOffset = clamp((float)number, -256.0f, 512.0f);
		else if (!Q_stricmp(property, "hover_damping")) m_flHoverDamping = clamp((float)number, 1.0f, 12.0f);
		else if (!Q_stricmp(property, "launch_speed")) m_flLaunchSpeed = clamp((float)number, 0.0f, 1500.0f);
		else if (!Q_stricmp(property, "opacity")) m_flOpacity = clamp((float)number, 0.0f, 255.0f);
		else if (!Q_stricmp(property, "wheel_speed")) { m_flWheelSpeed = clamp(fabsf((float)number), 0.0f, 720.0f); if (number < 0) m_nWheelDirection = 1; }
		else if (!Q_stricmp(property, "wheel_torque")) m_flWheelTorque = clamp((float)number, 100.0f, 50000.0f);
		else if (!Q_stricmp(property, "spring_length")) m_flSpringLength = clamp((float)number, 1.0f, 512.0f);
		else if (!Q_stricmp(property, "spring_damping")) m_flSpringDamping = clamp((float)number, 0.0f, 20.0f);
		else if (!Q_stricmp(property, "placement_gap")) m_flPlacementGap = clamp((float)number, 1.0f, 64.0f);
		else if (!Q_stricmp(property, "sensor_radius")) m_flSensorRadius = clamp((float)number, 32.0f, 512.0f);
		else if (!Q_stricmp(property, "timer_interval")) m_flTimerInterval = clamp((float)number, 0.5f, 60.0f);
		else if (!Q_stricmp(property, "spin_speed")) m_flSpinSpeed = clamp((float)number, -720.0f, 720.0f);
		else if (!Q_stricmp(property, "strength"))
		{
			if (!GabePermissionAllowed(player, sbox_constraints, "Constraints")) return false;
			m_flToolStrength = clamp((float)number, 0.1f, 4.0f);
		}
		else return false;
	}
	Msg("[Multitool] %s: %s = %s\n", player->GetPlayerName(), property, value);
	SendHudUpdate();
	return true;
}

CON_COMMAND_F(gabe_mtool_setting, "Set a Multitool property from the spawnmenu.", FCVAR_GAMEDLL)
{
	CBasePlayer* player = UTIL_GetCommandClient();
	if (!player || !GabePermissionAllowed(player, sbox_multitool, "Multitool")) return;
	if (args.ArgC() != 3)
	{
		Msg("Usage: gabe_mtool_setting <property> <value>\n");
		return;
	}
	CWeaponMultitool* tool = dynamic_cast<CWeaponMultitool*>(player->Weapon_OwnsThisType("weapon_multitool"));
	if (!tool)
	{
		CGabeServerFuncs::HudText(player, "You need a Multitool.", 255, 100, 100);
		return;
	}
	if (!tool->SetToolProperty(args[1], args[2]))
		CGabeServerFuncs::HudText(player, "Invalid or restricted tool property.", 255, 100, 100);
}

// Key groups are owner-scoped; 1..9 = keypad 1..9, 10 = keypad 0.
CON_COMMAND_F(gabe_device_toggle, "Toggle owned devices in a keypad group.", FCVAR_GAMEDLL)
{
	CBasePlayer* player = UTIL_GetCommandClient();
	if (!player || args.ArgC() != 2) return;
	char* end = NULL; long key = strtol(args[1], &end, 10);
	if (end == args[1] || *end || key < 1 || key > 10) return;
	const int count = GabeToggleConstructionGroup(player, (int)key);
	Msg("[Multitool] %s toggled keypad group %d (%d devices)\n", player->GetPlayerName(), (int)key, count);
	CGabeServerFuncs::HudText(player, UTIL_VarArgs("Keypad %d: %d device(s) toggled", (int)key % 10, count), 150, 255, 150);
}
