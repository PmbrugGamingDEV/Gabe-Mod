//========= Copyright � 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
// $NoKeywords: $
//=============================================================================//

#include "cbase.h"
#include "gabe_permissions.h"
#ifndef CLIENT_DLL
#include "gabe_achievements.h"
#endif
#include "beam_shared.h"
#ifndef CLIENT_DLL
#include "player.h"
#endif
#include "gamerules.h"
#ifdef CLIENT_DLL
#include "ClientEffectPrecacheSystem.h"
#endif
#include "weapon_hl2mpbasehlmpcombatweapon.h"
#ifndef CLIENT_DLL
#include "baseviewmodel.h"
#endif
#include "vphysics/constraints.h"
#include "physics.h"
#include "in_buttons.h"
#include "IEffects.h"
#include "soundenvelope.h"
#include "engine/IEngineSound.h"
#ifndef CLIENT_DLL
#include "ndebugoverlay.h"
#endif
#include "physics_saverestore.h"
#ifndef CLIENT_DLL
#include "player_pickup.h"
#endif
#include "soundemittersystem/isoundemittersystembase.h"
#ifdef CLIENT_DLL
#include "model_types.h"
#include "view_shared.h"
#include "view.h"
#include "iviewrender.h"
#include "ragdoll.h"
#include "c_baseviewmodel.h"
#else
#include "te_effect_dispatch.h"
#include "physics_prop_ragdoll.h"
#endif

#ifdef CLIENT_DLL
#include "glow_overlay.h"
#include "glow_outline_effect.h"
#endif

#ifndef CLIENT_DLL
#include "weapon_physgun.h"
#endif

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

static int g_physgunBeam1;
static int g_physgunBeam;
static int g_physgunGlow;
#define PHYSGUN_BEAM_SPRITE1	"sprites/physbeama.vmt"
#define PHYSGUN_BEAM_SPRITE		"sprites/physgbeamb.vmt"
#define PHYSGUN_BEAM_GLOW		"sprites/physglow.vmt"

#define	PHYSGUN_SKIN	1

class CWeaponGravityGun;
static bool PhysgunIsManualEntity(CBaseEntity* pEnt);

ConVar phys_guntogglesound("gabe_physgun_togglesound", "0", FCVAR_REPLICATED); // 

#ifdef CLIENT_DLL

CLIENTEFFECT_REGISTER_BEGIN(PrecacheEffectGravityGun)
CLIENTEFFECT_MATERIAL("sprites/physbeama")
CLIENTEFFECT_MATERIAL("sprites/physgbeamb")
CLIENTEFFECT_MATERIAL("sprites/physglow")
CLIENTEFFECT_MATERIAL("sprites/physg_glow1")
CLIENTEFFECT_MATERIAL("sprites/physg_glow2")
CLIENTEFFECT_REGISTER_END()

#endif
IPhysicsObject* GetPhysObjFromPhysicsBone(CBaseEntity* pEntity, short physicsbone)
{
	if (!pEntity) return NULL;
	if (pEntity->IsNPC())
	{
		return pEntity->VPhysicsGetObject();
	}

	CBaseAnimating* pModel = pEntity->GetBaseAnimating();
	if (pModel != NULL)
	{
		IPhysicsObject* pPhysicsObject = NULL;

		//Find the real object we hit.
		if (physicsbone >= 0)
		{
#ifdef CLIENT_DLL
			if (pModel->m_pRagdoll)
			{
				CRagdoll* pCRagdoll = dynamic_cast <CRagdoll*> (pModel->m_pRagdoll);
#else
			// Affect the object
			CRagdollProp* pCRagdoll = dynamic_cast<CRagdollProp*>(pEntity);
#endif
			if (pCRagdoll)
			{
				ragdoll_t* pRagdollT = pCRagdoll->GetRagdoll();

				if (!pRagdollT)
					return pEntity->VPhysicsGetObject();

				if (physicsbone >= 0 &&
					physicsbone < pRagdollT->listCount &&
					pRagdollT->list[physicsbone].pObject)
				{
					return pRagdollT->list[physicsbone].pObject;
				}

				return pEntity->VPhysicsGetObject();
			}
#ifdef CLIENT_DLL
			}
#endif
		}
	}

return pEntity->VPhysicsGetObject();
}

class CGravControllerPoint : public IMotionEvent
{
	DECLARE_SIMPLE_DATADESC();

public:
	CGravControllerPoint(void);
	~CGravControllerPoint(void);
	void AttachEntity(CBasePlayer* pPlayer, CBaseEntity* pEntity, IPhysicsObject* pPhys, short physicsbone, const Vector& position);
	void DetachEntity(void);

	bool UpdateObject(CBasePlayer* pPlayer, CBaseEntity* pEntity);

	void SetTargetPosition(const Vector& target, const QAngle& targetOrientation)
	{
		m_shadow.targetPosition = target;
		m_shadow.targetRotation = targetOrientation;

		m_timeToArrive = gpGlobals->frametime;

		CBaseEntity* pAttached = m_attachedEntity;
		if (pAttached)
		{
			IPhysicsObject* pObj = GetPhysObjFromPhysicsBone(pAttached, m_attachedPhysicsBone);

			if (pObj != NULL)
			{
				pObj->Wake();
			}
			else
			{
				DetachEntity();
			}
		}
	}
	QAngle TransformAnglesToPlayerSpace(const QAngle& anglesIn, CBasePlayer* pPlayer);
	QAngle TransformAnglesFromPlayerSpace(const QAngle& anglesIn, CBasePlayer* pPlayer);

	IMotionEvent::simresult_e Simulate(IPhysicsMotionController* pController, IPhysicsObject* pObject, float deltaTime, Vector& linear, AngularImpulse& angular);
	Vector			m_localPosition;
	Vector			m_targetPosition;
	Vector			m_worldPosition;
	float			m_saveDamping;
	float			m_saveMass;
	float			m_maxAcceleration;
	Vector			m_maxAngularAcceleration;
	EHANDLE			m_attachedEntity;
	short			m_attachedPhysicsBone;
	QAngle			m_targetRotation;
	float			m_timeToArrive;

#ifdef ARGG
	// adnan
	// set up the modified pickup angles... allow the player to rotate the object in their grip
	QAngle		m_vecRotatedCarryAngles;
	bool			m_bHasRotatedCarryAngles;
	// end adnan
#endif

	IPhysicsMotionController* m_controller;

private:
	hlshadowcontrol_params_t	m_shadow;
};


BEGIN_SIMPLE_DATADESC(CGravControllerPoint)

DEFINE_FIELD(m_localPosition, FIELD_VECTOR),
DEFINE_FIELD(m_targetPosition, FIELD_POSITION_VECTOR),
DEFINE_FIELD(m_worldPosition, FIELD_POSITION_VECTOR),
DEFINE_FIELD(m_saveDamping, FIELD_FLOAT),
DEFINE_FIELD(m_saveMass, FIELD_FLOAT),
DEFINE_FIELD(m_maxAcceleration, FIELD_FLOAT),
DEFINE_FIELD(m_maxAngularAcceleration, FIELD_VECTOR),
DEFINE_FIELD(m_attachedEntity, FIELD_EHANDLE),
DEFINE_FIELD(m_attachedPhysicsBone, FIELD_SHORT),
DEFINE_FIELD(m_targetRotation, FIELD_VECTOR),
DEFINE_FIELD(m_timeToArrive, FIELD_FLOAT),
#ifdef ARGG
// adnan
// set up the fields for our added vars
DEFINE_FIELD(m_vecRotatedCarryAngles, FIELD_VECTOR),
DEFINE_FIELD(m_bHasRotatedCarryAngles, FIELD_BOOLEAN),
// end adnan
#endif

	// Physptrs can't be saved in embedded classes... this is to silence classcheck
	// DEFINE_PHYSPTR( m_controller ),

	END_DATADESC()


	CGravControllerPoint::CGravControllerPoint(void)
{
	m_controller = NULL;
	m_targetRotation = vec3_angle;
	m_targetPosition = vec3_origin;
	m_localPosition = vec3_origin;
	m_shadow.dampFactor = 0.8;
	m_shadow.teleportDistance = 0;
	// make this controller really stiff!
	m_shadow.maxSpeed = 5000;
	m_shadow.maxAngular = m_shadow.maxSpeed;
	m_shadow.maxDampSpeed = m_shadow.maxSpeed * 2;
	m_shadow.maxDampAngular = m_shadow.maxAngular * 2;
	m_attachedEntity = NULL;
	m_attachedPhysicsBone = 0;

#ifdef ARGG
	// adnan
	// initialize our added vars
	m_vecRotatedCarryAngles = vec3_angle;
	m_bHasRotatedCarryAngles = false;
	// end adnan
#endif
}

CGravControllerPoint::~CGravControllerPoint(void)
{
	DetachEntity();
}


QAngle CGravControllerPoint::TransformAnglesToPlayerSpace(const QAngle& anglesIn, CBasePlayer* pPlayer)
{
	matrix3x4_t test;
	QAngle angleTest = pPlayer->EyeAngles();
	angleTest.x = 0;
	AngleMatrix(angleTest, test);
	return TransformAnglesToLocalSpace(anglesIn, test);
}

QAngle CGravControllerPoint::TransformAnglesFromPlayerSpace(const QAngle& anglesIn, CBasePlayer* pPlayer)
{
	matrix3x4_t test;
	QAngle angleTest = pPlayer->EyeAngles();
	angleTest.x = 0;
	AngleMatrix(angleTest, test);
	return TransformAnglesToWorldSpace(anglesIn, test);
}


void CGravControllerPoint::AttachEntity(
	CBasePlayer* pPlayer,
	CBaseEntity* pEntity,
	IPhysicsObject* pPhys,
	short physicsbone,
	const Vector& vGrabPosition)
{
	m_attachedEntity = pEntity;
	m_attachedPhysicsBone = physicsbone;

	// 🔥 CRITICAL: re-find correct physics object based on hit position
	IPhysicsObject* pCorrectPhys = GetPhysObjFromPhysicsBone(
		pEntity,
		physicsbone
	);

	if (!pCorrectPhys)
		return;

	// Replace with correct bone
	pPhys = pCorrectPhys;

	// --------------------------------------------------
	// Store grab positions properly
	// --------------------------------------------------
	pPhys->WorldToLocal(&m_localPosition, vGrabPosition);
	m_worldPosition = vGrabPosition;

	// Save physics state
	pPhys->GetDamping(NULL, &m_saveDamping);
	m_saveMass = pPhys->GetMass();

	float damping = 2.0f;
	pPhys->SetDamping(NULL, &damping);

	// --------------------------------------------------
	// Attach controller to CORRECT bone
	// --------------------------------------------------
	m_controller = physenv->CreateMotionController(this);
	m_controller->AttachObject(pPhys, true);

	Vector position;
	QAngle angles;
	pPhys->GetPosition(&position, &angles);

	SetTargetPosition(position, angles);
	m_targetRotation = TransformAnglesToPlayerSpace(angles, pPlayer);

#ifdef ARGG
	m_vecRotatedCarryAngles = m_targetRotation;
#endif
}

void CGravControllerPoint::DetachEntity(void)
{
	CBaseEntity* pEntity = m_attachedEntity;
	if (pEntity)
	{
		IPhysicsObject* pPhys = GetPhysObjFromPhysicsBone(pEntity, m_attachedPhysicsBone);
		if (pPhys)
		{
			// on the odd chance that it's gone to sleep while under anti-gravity
			pPhys->Wake();
			pPhys->SetDamping(NULL, &m_saveDamping);
			pPhys->SetMass(m_saveMass);
		}
	}
	m_attachedEntity = NULL;
	m_attachedPhysicsBone = 0;

	if (physenv && m_controller)
	{
		physenv->DestroyMotionController(m_controller);
	}
	m_controller = NULL;

	// UNDONE: Does this help the networking?
	m_targetPosition = vec3_origin;
	m_worldPosition = vec3_origin;
}

void AxisAngleQAngle(const Vector& axis, float angle, QAngle& outAngles)
{
	// map back to HL rotation axes
	outAngles.z = axis.x * angle;
	outAngles.x = axis.y * angle;
	outAngles.y = axis.z * angle;
}

IMotionEvent::simresult_e CGravControllerPoint::Simulate(IPhysicsMotionController* pController, IPhysicsObject* pObject, float deltaTime, Vector& linear, AngularImpulse& angular)
{
	hlshadowcontrol_params_t shadowParams = m_shadow;
#ifndef CLIENT_DLL
	m_timeToArrive = pObject->ComputeShadowControl(shadowParams, m_timeToArrive, deltaTime);
#else
	m_timeToArrive = pObject->ComputeShadowControl(shadowParams, (TICK_INTERVAL * 2), deltaTime);
#endif

	linear.Init();
	angular.Init();

	return SIM_LOCAL_ACCELERATION;
}


#ifdef CLIENT_DLL
#define CWeaponGravityGun C_WeaponGravityGun
#endif

class CWeaponGravityGun : public CBaseHL2MPCombatWeapon
{
	DECLARE_DATADESC();

public:
	DECLARE_CLASS(CWeaponGravityGun, CBaseHL2MPCombatWeapon);

	DECLARE_NETWORKCLASS();
	DECLARE_PREDICTABLE();

#ifndef CLIENT_DLL
	DECLARE_ENT_SCRIPTDESC();
#endif

	CWeaponGravityGun();

#ifdef CLIENT_DLL
	void GetRenderBounds(Vector& mins, Vector& maxs)
	{
		BaseClass::GetRenderBounds(mins, maxs);

		// add to the bounds, don't clear them.
		// ClearBounds( mins, maxs );
		AddPointToBounds(vec3_origin, mins, maxs);
		AddPointToBounds(m_targetPosition, mins, maxs);
		AddPointToBounds(m_worldPosition, mins, maxs);
		CBaseEntity* pEntity = GetBeamEntity();
		if (pEntity)
		{
			mins -= pEntity->GetRenderOrigin();
			maxs -= pEntity->GetRenderOrigin();
		}
	}

	void GetRenderBoundsWorldspace(Vector& mins, Vector& maxs)
	{
		BaseClass::GetRenderBoundsWorldspace(mins, maxs);

		// add to the bounds, don't clear them.
		// ClearBounds( mins, maxs );
		AddPointToBounds(vec3_origin, mins, maxs);
		AddPointToBounds(m_targetPosition, mins, maxs);
		AddPointToBounds(m_worldPosition, mins, maxs);
		mins -= GetRenderOrigin();
		maxs -= GetRenderOrigin();
	}

	int KeyInput(int down, ButtonCode_t keynum, const char* pszCurrentBinding)
	{
		if (gHUD.m_iKeyBits & IN_ATTACK)
		{
			switch (keynum)
			{
			case MOUSE_WHEEL_UP:
				m_bInWeapon1 = true;
				// gHUD.m_iKeyBits |= IN_WEAPON1;
				if (gpGlobals->maxClients > 1)
					gHUD.m_bSkipClear = true;
				return 0;

			case MOUSE_WHEEL_DOWN:
				m_bInWeapon2 = true;
				// gHUD.m_iKeyBits |= IN_WEAPON2;
				if (gpGlobals->maxClients > 1)
					gHUD.m_bSkipClear = true;
				return 0;
			}
		}

		// Allow engine to process
		return BaseClass::KeyInput(down, keynum, pszCurrentBinding);
	}

	void HandleInput()
	{
		if (m_bInWeapon1)
		{
			gHUD.m_iKeyBits |= IN_WEAPON1;
			m_bInWeapon1 = false;
		}

		if (m_bInWeapon2)
		{
			gHUD.m_iKeyBits |= IN_WEAPON2;
			m_bInWeapon2 = false;
		}
	}

	int	 DrawModel(int flags);
	void ViewModelDrawn(C_BaseViewModel* pBaseViewModel);
	bool IsTransparent(void);

	// We need to render opaque and translucent pieces
	RenderGroup_t	GetRenderGroup(void) { return RENDER_GROUP_TWOPASS; }
#endif

	void Spawn(void);
	void OnRestore(void);
	void Precache(void);

#ifdef ARGG
	// adnan
	// for overriding the mouse -> view angles (but still calc view angles)
	bool OverrideViewAngles(void);
	// end adnan
#endif

	virtual void	UpdateOnRemove(void);
	virtual bool	Deploy() override;
	void PrimaryAttack(void);
	void SecondaryAttack(void);
	void ItemPreFrame(void);
	void ItemPostFrame(void);
	virtual bool Holster(CBaseCombatWeapon* pSwitchingTo)
	{
		EffectDestroy();
		SoundDestroy();
		return BaseClass::Holster(pSwitchingTo);
	}

	bool Reload(void);
	void Drop(const Vector& vecVelocity)
	{
		EffectDestroy();
		SoundDestroy();

#ifndef CLIENT_DLL
		UTIL_Remove(this);
#endif
	}

	bool HasAnyAmmo(void);

	void AttachObject(CBaseEntity* pEdict, IPhysicsObject* pPhysics, short physicsbone, const Vector& start, const Vector& end, float distance);
	void UpdateObject(void);
	void DetachObject(void);

	void TraceLine(trace_t* ptr);

	void EffectCreate(void);
	void EffectUpdate(void);
	void EffectDestroy(void);

	void SoundCreate(void);
	void SoundDestroy(void);
	void SoundStop(void);
	void SoundStart(void);
	void SoundUpdate(void);

	CBaseEntity* GetHeldObject() const
	{
		return m_hObject.Get();
	}

	int ObjectCaps(void)
	{
		int caps = BaseClass::ObjectCaps();
		if (m_active)
		{
			caps |= FCAP_DIRECTIONAL_USE;
		}
		return caps;
	}

	CBaseEntity* GetBeamEntity();

#ifndef CLIENT_DLL
	HSCRIPT GetHeldEntity()
	{
		return ToHScript(m_hObject.Get());
	}

	bool IsHoldingObject()
	{
		return m_hObject != NULL;
	}

	float GetHoldDistance()
	{
		return m_distance;
	}

	bool IsRotatingObject()
	{
		return m_bIsCurrentlyRotating;
	}

	void DropHeldObject()
	{
		DetachObject();
	}

	void ReleaseHeldObject()
	{
		DetachObject();
	}

	int GetFrozenObjectCount()
	{
		return m_frozenObjects;
	}

	void ReleaseFrozenObjects()
	{
		Reload();
	}
#endif

private:
	CNetworkVar(int, m_active);
	bool		m_useDown;
	CNetworkHandle(CBaseEntity, m_hObject);
	CNetworkVar(int, m_physicsBone);
	float		m_distance;
	float		m_movementLength;
	int			m_soundState;
	Vector		m_originalObjectPosition;
	CNetworkVector(m_targetPosition);
	CNetworkVector(m_worldPosition);  // bone-local grab point
	CNetworkVector(m_beamWorldPosition); // world-space endpoint for both beam views

#ifdef ARGG
	// adnan
	// this is how we tell if we're rotating what we're holding
	CNetworkVar(bool, m_bIsCurrentlyRotating);
	// end adnan
#endif

	CSoundPatch* m_sndMotor;		// Whirring sound for the gun
	CSoundPatch* m_sndLockedOn;
	CSoundPatch* m_sndLightObject;
	CSoundPatch* m_sndHeavyObject;

	CGravControllerPoint		m_gravCallback;

	// add an int to measure the amount of frozen props
#ifndef CLIENT_DLL
	CUtlVector<IPhysicsObject*> m_vecFrozenPhys;
#endif
	int			m_frozenObjects;

	bool		m_bInWeapon1;
	bool		m_bInWeapon2;

	bool m_bManualHold;

#ifdef CLIENT_DLL
	int GetMuzzleAttachment(C_BaseViewModel* pVM);
	bool GetMuzzlePosition(C_BaseViewModel* pVM, Vector& origin, QAngle& angles);
#endif

	DECLARE_ACTTABLE();
};

IMPLEMENT_NETWORKCLASS_ALIASED(WeaponGravityGun, DT_WeaponGravityGun)

BEGIN_NETWORK_TABLE(CWeaponGravityGun, DT_WeaponGravityGun)
#ifdef CLIENT_DLL
RecvPropEHandle(RECVINFO(m_hObject)),
RecvPropInt(RECVINFO(m_physicsBone)),
RecvPropVector(RECVINFO(m_targetPosition)),
RecvPropVector(RECVINFO(m_worldPosition)),
RecvPropVector(RECVINFO(m_beamWorldPosition)),
RecvPropInt(RECVINFO(m_active)),
#ifdef ARGG
// adnan
// also receive if we're rotating what we're holding (by pressing use)
RecvPropBool(RECVINFO(m_bIsCurrentlyRotating)),
// end adnan
#endif
#else
SendPropEHandle(SENDINFO(m_hObject)),
SendPropInt(SENDINFO(m_physicsBone)),
SendPropVector(SENDINFO(m_targetPosition), -1, SPROP_COORD),
SendPropVector(SENDINFO(m_worldPosition), -1, SPROP_COORD),
SendPropVector(SENDINFO(m_beamWorldPosition), -1, SPROP_COORD),
SendPropInt(SENDINFO(m_active), 1, SPROP_UNSIGNED),
#ifdef ARGG
// adnan
// need to seind if we're rotating what we're holding
SendPropBool(SENDINFO(m_bIsCurrentlyRotating)),
// end adnan
#endif
#endif
END_NETWORK_TABLE()

#ifdef CLIENT_DLL
BEGIN_PREDICTION_DATA(CWeaponGravityGun)
END_PREDICTION_DATA()
#endif

#ifndef CLIENT_DLL

BEGIN_ENT_SCRIPTDESC(CWeaponGravityGun, CBaseCombatWeapon, "Physics Gun")

DEFINE_SCRIPTFUNC(GetHeldEntity, "Returns the currently held entity.")
DEFINE_SCRIPTFUNC(IsHoldingObject, "Returns true if the physgun is holding something.")
DEFINE_SCRIPTFUNC(GetHoldDistance, "Returns the current hold distance.")
DEFINE_SCRIPTFUNC(IsRotatingObject, "Returns true if the player is rotating the held object.")

DEFINE_SCRIPTFUNC(DropHeldObject, "Drops the currently held object.")
DEFINE_SCRIPTFUNC(ReleaseHeldObject, "Alias for DropHeldObject.")

DEFINE_SCRIPTFUNC(GetFrozenObjectCount, "Returns the number of frozen physics objects.")
DEFINE_SCRIPTFUNC(ReleaseFrozenObjects, "Releases all frozen objects.")

END_SCRIPTDESC()

#endif

LINK_ENTITY_TO_CLASS(weapon_physgun, CWeaponGravityGun);
PRECACHE_WEAPON_REGISTER(weapon_physgun);

acttable_t	CWeaponGravityGun::m_acttable[] =
{
	{ ACT_MP_STAND_IDLE,				ACT_HL2MP_IDLE_PHYSGUN,					false },
	{ ACT_MP_CROUCH_IDLE,				ACT_HL2MP_IDLE_CROUCH_PHYSGUN,			false },

	{ ACT_MP_RUN,						ACT_HL2MP_RUN_PHYSGUN,					false },
	{ ACT_MP_CROUCHWALK,				ACT_HL2MP_WALK_CROUCH_PHYSGUN,			false },

	{ ACT_MP_ATTACK_STAND_PRIMARYFIRE,	ACT_HL2MP_GESTURE_RANGE_ATTACK_PHYSGUN,	false },
	{ ACT_MP_ATTACK_CROUCH_PRIMARYFIRE,	ACT_HL2MP_GESTURE_RANGE_ATTACK_PHYSGUN,	false },

	{ ACT_MP_RELOAD_STAND,				ACT_HL2MP_GESTURE_RELOAD_PHYSGUN,		false },
	{ ACT_MP_RELOAD_CROUCH,				ACT_HL2MP_GESTURE_RELOAD_PHYSGUN,		false },

	{ ACT_MP_JUMP,						ACT_HL2MP_JUMP_PHYSGUN,					false },
};

IMPLEMENT_ACTTABLE(CWeaponGravityGun);


//---------------------------------------------------------
// Save/Restore
//---------------------------------------------------------
BEGIN_DATADESC(CWeaponGravityGun)

DEFINE_FIELD(m_active, FIELD_INTEGER),
DEFINE_FIELD(m_useDown, FIELD_BOOLEAN),
DEFINE_FIELD(m_bManualHold, FIELD_BOOLEAN),
DEFINE_FIELD(m_hObject, FIELD_EHANDLE),
DEFINE_FIELD(m_physicsBone, FIELD_INTEGER),
DEFINE_FIELD(m_beamWorldPosition, FIELD_POSITION_VECTOR),
DEFINE_FIELD(m_distance, FIELD_FLOAT),
DEFINE_FIELD(m_movementLength, FIELD_FLOAT),
DEFINE_FIELD(m_soundState, FIELD_INTEGER),
DEFINE_FIELD(m_originalObjectPosition, FIELD_POSITION_VECTOR),
#ifdef ARGG
// adnan
DEFINE_FIELD(m_bIsCurrentlyRotating, FIELD_BOOLEAN),
// end adnan
#endif
DEFINE_SOUNDPATCH(m_sndMotor),
DEFINE_SOUNDPATCH(m_sndLockedOn),
DEFINE_SOUNDPATCH(m_sndLightObject),
DEFINE_SOUNDPATCH(m_sndHeavyObject),
DEFINE_EMBEDDED(m_gravCallback),
// Physptrs can't be saved in embedded classes..
DEFINE_PHYSPTR(m_gravCallback.m_controller),

END_DATADESC()


enum physgun_soundstate { SS_SCANNING, SS_LOCKEDON };
enum physgun_soundIndex { SI_LOCKEDON = 0, SI_SCANNING = 1, SI_LIGHTOBJECT = 2, SI_HEAVYOBJECT = 3, SI_ON, SI_OFF };


//=========================================================
//=========================================================

CWeaponGravityGun::CWeaponGravityGun()
{
	m_active = false;
	m_bFiresUnderwater = true;
	m_bInWeapon1 = false;
	m_bInWeapon2 = false;
	m_frozenObjects = 0;
	m_bManualHold = false;
	m_beamWorldPosition = vec3_origin;
}

#ifdef CLIENT_DLL

int CWeaponGravityGun::GetMuzzleAttachment(C_BaseViewModel* pVM)
{
	if (!pVM)
		return -1;

	int attachment = pVM->LookupAttachment("muzzle");

	// Fallback if model doesn't have "muzzle"
	if (attachment <= 0)
		attachment = 1;

	return attachment;
}

bool CWeaponGravityGun::GetMuzzlePosition(C_BaseViewModel* pVM, Vector& origin, QAngle& angles)
{
	int attachment = GetMuzzleAttachment(pVM);
	if (attachment <= 0)
		return false;

	return pVM->GetAttachment(attachment, origin, angles);
}

#endif


//-----------------------------------------------------------------------------
// On Remove
//-----------------------------------------------------------------------------
void CWeaponGravityGun::UpdateOnRemove(void)
{
	EffectDestroy();
	SoundDestroy();
	BaseClass::UpdateOnRemove();
}

bool CWeaponGravityGun::Deploy()
{
	return BaseClass::Deploy();
}

//-----------------------------------------------------------------------------
//-----------------------------------------------------------------------------
// adnan
// want to add an angles modifier key
bool CGravControllerPoint::UpdateObject(CBasePlayer* pPlayer, CBaseEntity* pEntity)
{
	IPhysicsObject* pPhysics = GetPhysObjFromPhysicsBone(pEntity, m_attachedPhysicsBone);
	if (!pEntity || (!pPhysics && !PhysgunIsManualEntity(pEntity)))
	{
		return false;
	}

#ifdef ARGG
	// adnan
	// if we've been rotating it, set it to its proper new angles (change m_attachedAnglesPlayerSpace while modifier)
	//Pickup_GetRotatedCarryAngles( pEntity, pPlayer, pPlayer->EntityToWorldTransform(), angles );
	// added the ... && (mousedx | mousedy) so we dont have to calculate if no mouse movement
	// UPDATE: m_vecRotatedCarryAngles has become a temp variable... can be cleaned up by using actual temp vars
#ifdef CLIENT_DLL
	if (m_bHasRotatedCarryAngles && (pPlayer->m_pCurrentCommand->mousedx || pPlayer->m_pCurrentCommand->mousedy))
#else
	if (m_bHasRotatedCarryAngles && pPlayer->GetCurrentCommand() && (pPlayer->GetCurrentCommand()->mousedx || pPlayer->GetCurrentCommand()->mousedy))
#endif
	{
		// method II: relative orientation
		VMatrix vDeltaRotation, vCurrentRotation, vNewRotation;

		MatrixFromAngles(m_targetRotation, vCurrentRotation);

#ifdef CLIENT_DLL
		m_vecRotatedCarryAngles[YAW] = pPlayer->m_pCurrentCommand->mousedx * 0.05;
		m_vecRotatedCarryAngles[PITCH] = pPlayer->m_pCurrentCommand->mousedy * -0.05;
#else
		m_vecRotatedCarryAngles[YAW] = pPlayer->GetCurrentCommand()->mousedx * 0.05;
		m_vecRotatedCarryAngles[PITCH] = pPlayer->GetCurrentCommand()->mousedy * -0.05;
#endif
		m_vecRotatedCarryAngles[ROLL] = 0;
		MatrixFromAngles(m_vecRotatedCarryAngles, vDeltaRotation);

		MatrixMultiply(vDeltaRotation, vCurrentRotation, vNewRotation);
		MatrixToAngles(vNewRotation, m_targetRotation);
	}
	// end adnan
#endif

	// EffectUpdate computes the actual world-space shadow target.
	return true;
}

#ifdef ARGG
// adnan
// this is where we say that we dont want ot apply the current calculated view angles
//-----------------------------------------------------------------------------
// Purpose: Allow weapons to override mouse input to viewangles (for orbiting)
//-----------------------------------------------------------------------------
bool CWeaponGravityGun::OverrideViewAngles(void)
{
	CBasePlayer* pPlayer = ToBasePlayer(GetOwner());

	if (!pPlayer)
		return false;

	if (m_bIsCurrentlyRotating) {
		return true;
	}

	return false;
}
// end adnan
#endif

//=========================================================
//=========================================================
void CWeaponGravityGun::Spawn()
{
	BaseClass::Spawn();
	//	SetModel( GetWorldModel() );

		// The physgun uses a different skin
	m_nSkin = PHYSGUN_SKIN;

	FallInit();
}

void CWeaponGravityGun::OnRestore(void)
{
	BaseClass::OnRestore();

	if (m_gravCallback.m_controller)
	{
		m_gravCallback.m_controller->SetEventHandler(&m_gravCallback);
	}
}


//=========================================================
//=========================================================
void CWeaponGravityGun::Precache(void)
{
	BaseClass::Precache();

	g_physgunBeam1 = PrecacheModel(PHYSGUN_BEAM_SPRITE1);
	g_physgunBeam = PrecacheModel(PHYSGUN_BEAM_SPRITE);
	g_physgunGlow = PrecacheModel(PHYSGUN_BEAM_GLOW);
	PrecacheModel("sprites/physgbeamb.vmt");

	PrecacheScriptSound("Weapon_Physgun.Scanning");
	PrecacheScriptSound("Weapon_Physgun.LockedOn");
	PrecacheScriptSound("Weapon_Physgun.Scanning");
	PrecacheScriptSound("Weapon_Physgun.LightObject");
	PrecacheScriptSound("Weapon_Physgun.HeavyObject");
	PrecacheSound("physics/metal/sawblade_stick1.wav");
	PrecacheSound("physics/metal/sawblade_stick2.wav");
	PrecacheSound("physics/metal/sawblade_stick3.wav");
}

static const char* g_SawbladeStickSounds[] =
{
	"physics/metal/sawblade_stick1.wav",
	"physics/metal/sawblade_stick2.wav",
	"physics/metal/sawblade_stick3.wav"
};

void CWeaponGravityGun::EffectCreate(void)
{
	EffectUpdate();
	m_active = true;
}


// Andrew; added so we can trace both in EffectUpdate and DrawModel with the same results
void CWeaponGravityGun::TraceLine(trace_t* ptr)
{
	CBasePlayer* pOwner = ToBasePlayer(GetOwner());
	if (!pOwner)
		return;

	Vector start, forward, right;
	pOwner->EyeVectors(&forward, &right, NULL);

	start = pOwner->Weapon_ShootPosition();
	Vector end = start + forward * 4096;

	// UTIL_TraceLine( start, end, MASK_SHOT, pOwner, COLLISION_GROUP_NONE, ptr );
	UTIL_TraceLine(start, end, MASK_SHOT | CONTENTS_GRATE, pOwner, COLLISION_GROUP_NONE, ptr);
}


// Brush movers use engine-driven push movement, not a dynamic rigid body.
static bool PhysgunIsManualEntity(CBaseEntity* pEnt)
{
	if (!pEnt || pEnt->IsPlayer() || pEnt->IsWorld()) return false;
	return pEnt->IsNPC() || pEnt->GetMoveType() == MOVETYPE_PUSH ||
		FClassnameIs(pEnt, "func_button") ||
		FClassnameIs(pEnt, "func_rot_button") ||
		FClassnameIs(pEnt, "func_door") ||
		FClassnameIs(pEnt, "func_door_rotating") ||
		FClassnameIs(pEnt, "prop_door_rotating") ||
		FClassnameIs(pEnt, "func_movelinear") ||
		FClassnameIs(pEnt, "func_rotating");
}

void CWeaponGravityGun::EffectUpdate(void)
{
	Vector start, forward, right;
	trace_t tr;

	CBasePlayer* pOwner = ToBasePlayer(GetOwner());
	if (!pOwner)
		return;

	pOwner->EyeVectors(&forward, &right, NULL);
	start = pOwner->Weapon_ShootPosition();

	UTIL_TraceLine(
		start,
		start + forward * 4096,
		MASK_SHOT,
		pOwner,
		COLLISION_GROUP_NONE,
		&tr
	);

	Vector end = tr.endpos;
	float distance = tr.fraction * 4096.0f;

	// ============================================================
	// ACQUIRE OBJECT (PROPS + NPCs + DOORS + BUTTONS)
	// ============================================================
	if (m_hObject == NULL && tr.DidHitNonWorldEntity())
	{
		CBaseEntity* pEntity = tr.m_pEnt;
		if (!pEntity)
			return;

#ifndef CLIENT_DLL
		IPhysicsObject* pPhys = GetPhysObjFromPhysicsBone(pEntity, tr.physicsbone);

		if (pPhys || PhysgunIsManualEntity(pEntity))
		{
			AttachObject(
				pEntity,
				pPhys,
				tr.physicsbone,
				start,
				tr.endpos,
				distance
			);
		}
#endif
	}

	// ============================================================
	// UPDATE HELD OBJECT
	// ============================================================
	QAngle angles =
		m_gravCallback.TransformAnglesFromPlayerSpace(
			m_gravCallback.m_targetRotation,
			pOwner
		);

	CBaseEntity* pObject = m_hObject;
	if (pObject)
	{
		// --------------------------------------------------------
		// USE KEY DISTANCE CONTROL
		// --------------------------------------------------------
		if (m_useDown)
		{
			if (pOwner->m_afButtonPressed & IN_USE)
				m_useDown = false;
		}
		else
		{
			if (pOwner->m_afButtonPressed & IN_USE)
				m_useDown = true;
		}

		// --------------------------------------------------------
		// MOUSE BUTTON DISTANCE
		// --------------------------------------------------------
		if (pOwner->m_nButtons & IN_WEAPON1)
			m_distance = Approach(1024, m_distance, m_distance * 0.1f);

		if (pOwner->m_nButtons & IN_WEAPON2)
			m_distance = Approach(40, m_distance, m_distance * 0.1f);

#ifndef CLIENT_DLL
		if (m_bManualHold)
		{
			// Rotate the original entity-local hit point by the desired angles.
			Vector offset;
			Vector localGrab = m_worldPosition;
			VectorRotate(localGrab, angles, offset);
			Vector desired = start + forward * m_distance - offset;
			// Teleport synchronizes the entity and its existing shadow object.
			// Never replace brush physics or change its move/solid type.
			Vector zero = vec3_origin;
			m_movementLength = (desired - pObject->GetAbsOrigin()).Length();
			pObject->Teleport(&desired, &angles, &zero);
			m_beamWorldPosition = desired + offset;
			return;
		}
#endif
		// --------------------------------------------------------
		// PHYSICS UPDATE
		// --------------------------------------------------------
		IPhysicsObject* pPhys =
			GetPhysObjFromPhysicsBone(pObject, m_physicsBone);

		if (pPhys)
		{
			if (pPhys->IsAsleep())
				pPhys->Wake();

			Vector newPosition = start + forward * m_distance;

			Vector offset;
			pPhys->LocalToWorld(&offset, m_worldPosition);
#ifndef CLIENT_DLL
			// Position of the originally clicked point on this moving bone.
			m_beamWorldPosition = offset;
#endif

			Vector vecOrigin;
			pPhys->GetPosition(&vecOrigin, NULL);

			m_gravCallback.SetTargetPosition(
				newPosition + (vecOrigin - offset),
				angles
			);

			Vector dir = newPosition - offset;
			m_movementLength = dir.Length();
		}
	}
	else
	{
		m_targetPosition = end;
#ifndef CLIENT_DLL
		m_beamWorldPosition = end;
#endif
	}
}

void CWeaponGravityGun::SoundCreate(void)
{
	if (phys_guntogglesound.GetBool())
	{
		m_soundState = SS_SCANNING;
		SoundStart();
	}
}


void CWeaponGravityGun::SoundDestroy(void)
{
	SoundStop();
}


void CWeaponGravityGun::SoundStop(void)
{
	if (phys_guntogglesound.GetBool())
	{
		CBasePlayer* pOwner = ToBasePlayer(GetOwner());
		if (!pOwner)
			return;

		switch (m_soundState)
		{
		case SS_SCANNING:
			(CSoundEnvelopeController::GetController()).SoundDestroy(m_sndMotor);
			m_sndMotor = NULL;
			break;
		case SS_LOCKEDON:
			(CSoundEnvelopeController::GetController()).SoundDestroy(m_sndMotor);
			m_sndMotor = NULL;
			(CSoundEnvelopeController::GetController()).SoundDestroy(m_sndLockedOn);
			m_sndLockedOn = NULL;
			(CSoundEnvelopeController::GetController()).SoundDestroy(m_sndLightObject);
			m_sndLightObject = NULL;
			(CSoundEnvelopeController::GetController()).SoundDestroy(m_sndHeavyObject);
			m_sndHeavyObject = NULL;
			break;
		}
	}
}



//-----------------------------------------------------------------------------
// Purpose: returns the linear fraction of value between low & high (0.0 - 1.0) * scale
//			e.g. UTIL_LineFraction( 1.5, 1, 2, 1 ); will return 0.5 since 1.5 is
//			halfway between 1 and 2
// Input  : value - a value between low & high (clamped)
//			low - the value that maps to zero
//			high - the value that maps to "scale"
//			scale - the output scale
// Output : parametric fraction between low & high
//-----------------------------------------------------------------------------
static float UTIL_LineFraction(float value, float low, float high, float scale)
{
	if (value < low)
		value = low;
	if (value > high)
		value = high;

	float delta = high - low;
	if (delta == 0)
		return 0;

	return scale * (value - low) / delta;
}

void CWeaponGravityGun::SoundStart(void)
{
	if (phys_guntogglesound.GetBool())
	{
		CPASAttenuationFilter filter(this);

		switch (m_soundState)
		{
		case SS_SCANNING:
		{
			m_sndMotor = (CSoundEnvelopeController::GetController()).SoundCreate(filter, entindex(), CHAN_STATIC, "Weapon_Physgun.Scanning", ATTN_NORM);
			(CSoundEnvelopeController::GetController()).Play(m_sndMotor, 1.0f, 100);
		}
		break;
		case SS_LOCKEDON:
		{
			m_sndLockedOn = (CSoundEnvelopeController::GetController()).SoundCreate(filter, entindex(), CHAN_STATIC, "Weapon_Physgun.LockedOn", ATTN_NORM);
			(CSoundEnvelopeController::GetController()).Play(m_sndLockedOn, 1.0f, 100);
			m_sndMotor = (CSoundEnvelopeController::GetController()).SoundCreate(filter, entindex(), CHAN_STATIC, "Weapon_Physgun.Scanning", ATTN_NORM);
			(CSoundEnvelopeController::GetController()).Play(m_sndMotor, 1.0f, 100);
			m_sndLightObject = (CSoundEnvelopeController::GetController()).SoundCreate(filter, entindex(), CHAN_STATIC, "Weapon_Physgun.LightObject", ATTN_NORM);
			(CSoundEnvelopeController::GetController()).Play(m_sndLightObject, 1.0f, 100);
			m_sndHeavyObject = (CSoundEnvelopeController::GetController()).SoundCreate(filter, entindex(), CHAN_STATIC, "Weapon_Physgun.HeavyObject", ATTN_NORM);
			(CSoundEnvelopeController::GetController()).Play(m_sndHeavyObject, 1.0f, 100);
		}
		break;
		}
		//   volume, att, flags, pitch
	}
}

void CWeaponGravityGun::SoundUpdate(void)
{
	if (phys_guntogglesound.GetBool())
	{
		int newState;

		if (m_hObject)
			newState = SS_LOCKEDON;
		else
			newState = SS_SCANNING;

		if (newState != m_soundState)
		{
			SoundStop();
			m_soundState = newState;
			SoundStart();
		}

		switch (m_soundState)
		{
		case SS_SCANNING:
			break;
		case SS_LOCKEDON:
		{
			CPASAttenuationFilter filter(this);

			float height = m_hObject->GetAbsOrigin().z - m_originalObjectPosition.z;

			// go from pitch 90 to 150 over a height of 500
			int pitch = 90 + (int)UTIL_LineFraction(height, 0, 500, 60);

			assert(m_sndLockedOn != NULL);
			if (m_sndLockedOn != NULL)
			{
				(CSoundEnvelopeController::GetController()).SoundChangePitch(m_sndLockedOn, pitch, 0.0f);
			}

			// attenutate the movement sounds over 200 units of movement
			float distance = UTIL_LineFraction(m_movementLength, 0, 200, 1.0);

			// blend the "mass" sounds between 50 and 500 kg
			IPhysicsObject* pPhys = GetPhysObjFromPhysicsBone(m_hObject, m_physicsBone);
			if (pPhys == NULL)
			{
				// we no longer exist!
				break;
			}

			float fade = UTIL_LineFraction(pPhys->GetMass(), 50, 500, 1.0);

			(CSoundEnvelopeController::GetController()).SoundChangeVolume(m_sndLightObject, fade * distance, 0.0f);

			(CSoundEnvelopeController::GetController()).SoundChangeVolume(m_sndHeavyObject, (1.0 - fade) * distance, 0.0f);
		}
		break;
		}
	}
}


CBaseEntity* CWeaponGravityGun::GetBeamEntity()
{
	CBasePlayer* pOwner = ToBasePlayer(GetOwner());
	if (!pOwner)
		return NULL;

	// Make sure I've got a view model
	CBaseViewModel* vm = pOwner->GetViewModel();
	if (vm)
		return vm;

	return pOwner;
}

void CWeaponGravityGun::EffectDestroy(void)
{
#ifdef CLIENT_DLL
	gHUD.m_bSkipClear = false;
#endif
	m_active = false;
	SoundStop();

	DetachObject();
}

void CWeaponGravityGun::UpdateObject(void)
{
	CBasePlayer* pPlayer = ToBasePlayer(GetOwner());
	CBaseEntity* pObject = m_hObject;
	if (!pPlayer || !pObject) return;
	if (!m_gravCallback.UpdateObject(pPlayer, pObject)) DetachObject();
}


void CWeaponGravityGun::DetachObject(void)
{
	CBaseEntity* pObject = m_hObject.Get();
	// Destroy controller even when the held entity has been deleted.
	m_gravCallback.DetachEntity();
#ifndef CLIENT_DLL
	if (pObject)
	{
		CBaseAnimating* pAnim = pObject->GetBaseAnimating();
		if (pAnim) pAnim->RemoveGlowEffect();
		if (!m_bManualHold)
		{
			IPhysicsObject* list[VPHYSICS_MAX_OBJECT_LIST_COUNT];
			int count = pObject->VPhysicsGetObjectList(list, ARRAYSIZE(list));
			for (int i = 0; i < count; ++i)
				if (list[i]) PhysClearGameFlags(list[i], FVPHYSICS_PLAYER_HELD);
			CBasePlayer* pOwner = ToBasePlayer(GetOwner());
			if (pOwner) Pickup_OnPhysGunDrop(pObject, pOwner, DROPPED_BY_CANNON);
		}
	}
#endif
	m_bManualHold = false;
	m_hObject = NULL;
	m_physicsBone = 0;
	m_beamWorldPosition = vec3_origin;
}


struct WeightRange_t
{
	float minKg;
	float maxKg;
	const char* desc;
};

static const WeightRange_t weightRanges[] =
{
	{ 0.0f,    0.005f,   "about as heavy as a feather" },
	{ 0.005f,  0.02f,    "about as heavy as a sheet of paper" },
	{ 0.02f,   0.05f,    "about as heavy as a paperclip" },
	{ 0.05f,   0.15f,    "about as heavy as a AA battery" },
	{ 0.15f,   0.3f,     "about as heavy as a smartphone" },
	{ 0.3f,    0.6f,     "about as heavy as a loaf of bread" },
	{ 0.6f,    1.0f,     "about as heavy as a football" },
	{ 1.0f,    1.5f,     "about as heavy as a pair of boots" },
	{ 1.5f,    2.5f,     "about as heavy as a laptop" },
	{ 2.5f,    4.0f,     "about as heavy as a newborn baby" },
	{ 4.0f,    6.0f,     "about as heavy as a small cat" },
	{ 6.0f,    8.0f,     "about as heavy as a bowling ball" },
	{ 8.0f,    10.0f,    "about as heavy as a large watermelon" },
	{ 10.0f,   15.0f,    "about as heavy as a car tire" },
	{ 15.0f,   20.0f,    "about as heavy as a mountain bike" },
	{ 20.0f,   30.0f,    "about as heavy as a small dog" },
	{ 30.0f,   50.0f,    "about as heavy as a large dog" },
	{ 50.0f,   80.0f,    "about as heavy as a washing machine" },
	{ 80.0f,   120.0f,   "about as heavy as a refrigerator" },
	{ 120.0f,  200.0f,   "about as heavy as a vending machine" },
	{ 200.0f,  350.0f,   "about as heavy as a motorcycle" },
	{ 350.0f,  600.0f,   "about as heavy as a small piano" },
	{ 600.0f,  1000.0f,  "about as heavy as a small car" },
	{ 1000.0f, 2000.0f,  "about as heavy as a full-size car" },
	{ 2000.0f, 5000.0f,  "about as heavy as a delivery van" },
	{ 5000.0f, 10000.0f, "about as heavy as a bus" },
	{ 10000.0f, 25000.0f, "about as heavy as a small truck" },
	{ 25000.0f, 50000.0f, "about as heavy as a loaded semi-truck" },
	{ 50000.0f, 100000.0f, "about as heavy as a tank" },
	{ 100000.0f, FLT_MAX, "about as heavy as a building" }
};

const char* GetWeightComparison(float massKg)
{
	for (int i = 0; i < ARRAYSIZE(weightRanges); i++)
	{
		if (massKg >= weightRanges[i].minKg && massKg < weightRanges[i].maxKg)
			return weightRanges[i].desc;
	}
	return "something of unknown weight";
}



void CWeaponGravityGun::AttachObject(
	CBaseEntity* pObject,
	IPhysicsObject* pPhysics,
	short physicsbone,
	const Vector& start,
	const Vector& end,
	float distance
)
{
	CBasePlayer* pOwner = ToBasePlayer(GetOwner());
	if (!pOwner || !pObject)
		return;

	m_hObject = pObject;
	m_physicsBone = physicsbone;
	m_useDown = false;

	// Ragdoll traces return the struck physics-bone index. Select that
	// physics solid BEFORE calculating the grab point in local coordinates.
	IPhysicsObject* pBonePhysics = GetPhysObjFromPhysicsBone(pObject, physicsbone);
	if (pBonePhysics)
		pPhysics = pBonePhysics;

	m_bManualHold = false;
#ifndef CLIENT_DLL
	if (PhysgunIsManualEntity(pObject))
	{
		// Store the actual hit point relative to the entity, not its center.
		Vector localGrab;
		VectorITransform(end, pObject->EntityToWorldTransform(), localGrab);
		m_worldPosition = localGrab;
		m_beamWorldPosition = end;
		m_distance = distance;
		m_originalObjectPosition = pObject->GetAbsOrigin();
		m_gravCallback.m_targetRotation = m_gravCallback.TransformAnglesToPlayerSpace(pObject->GetAbsAngles(), pOwner);
		m_bManualHold = true;
		return;
	}
#endif
	if (!pPhysics)
	{
		m_hObject = NULL;
		m_physicsBone = 0;
		return;
	}

	// --------------------------------------------------
	// CRITICAL: ensure motion is enabled
	// --------------------------------------------------
	// NO

	// --------------------------------------------------
	// Attach (Valve-style)
	// --------------------------------------------------
	m_distance = distance;

	Vector worldPosition;
	pPhysics->WorldToLocal(&worldPosition, end);
	m_worldPosition = worldPosition;
	m_beamWorldPosition = end;

	Vector vecOrigin;
	pPhysics->GetPosition(&vecOrigin, NULL);

	m_gravCallback.AttachEntity(
		pOwner,
		pObject,
		pPhysics,
		physicsbone,
		end // Real surface hit, not the bone center.
	);

	m_originalObjectPosition = vecOrigin;

	// --------------------------------------------------
	// Mark as player-held
	// --------------------------------------------------
	IPhysicsObject* pList[VPHYSICS_MAX_OBJECT_LIST_COUNT];
	int count = pObject->VPhysicsGetObjectList(pList, ARRAYSIZE(pList));

	float totalMass = 0.0f;

	for (int i = 0; i < count; i++)
	{
		if (pList[i])
			totalMass += pList[i]->GetMass();
	}

	float mass = totalMass;

	for (int i = 0; i < count; i++)
	{
		PhysSetGameFlags(pList[i], FVPHYSICS_PLAYER_HELD);
	}

	Msg("Object mass: %.2f lbs (%.2f kg) '%s'\n", kg2lbs(mass), mass, GetWeightComparison(mass));


#ifndef CLIENT_DLL
	Pickup_OnPhysGunPickup(pObject, pOwner);
	if (!Q_strnicmp(pObject->GetClassname(), "prop_physics", 12))
		GabeAchievementProgress(pOwner, GABE_USE_PHYSGUN);
#endif

#ifndef CLIENT_DLL
	CBaseAnimating* pAnim = pObject->GetBaseAnimating();
	if (pAnim)
	{
		pAnim->AddGlowEffect();
	}
#endif
}

//=========================================================
//=========================================================
void CWeaponGravityGun::PrimaryAttack(void)
{
	if (!m_active)
	{
		SendWeaponAnim(ACT_VM_PRIMARYATTACK);
		EffectCreate();
		SoundCreate();
	}
	else
	{
		EffectUpdate();
		SoundUpdate();
	}
}





void CWeaponGravityGun::SecondaryAttack(void)
{
#ifndef CLIENT_DLL
	m_flNextSecondaryAttack = gpGlobals->curtime + 0.15f;

	CBasePlayer* pOwner = ToBasePlayer(GetOwner());
	if (!pOwner)
		return;

	// Aim ray
	Vector vFwd; pOwner->EyeVectors(&vFwd);
	const Vector vStart = pOwner->Weapon_ShootPosition();
	const Vector vEnd = vStart + vFwd * 2048.0f;

	trace_t tr;
	UTIL_TraceLine(vStart, vEnd, MASK_SHOT, pOwner, COLLISION_GROUP_NONE, &tr);
	if (tr.fraction == 1.0f || (tr.surface.flags & SURF_SKY))
		return;

	CBaseEntity* pHit = m_hObject;
	if (!pHit) { return; }
	if (m_bManualHold) { DetachObject(); return; }

	IPhysicsObject* pPhys = GetPhysObjFromPhysicsBone(
		pHit,
		m_physicsBone
	);
	if (!pPhys) { return; }

	const char* pszClass = pHit->GetClassname();

	static float s_flNextVehicleWarn = 0.0f;

	if (FStrEq(pszClass, "prop_vehicle_jeep"))
	{
		if (gpGlobals->curtime > s_flNextVehicleWarn)
		{
			pHit->AddTimedOverlay("Sorry, but if you freeze me, I will crash!", 2);
			s_flNextVehicleWarn = gpGlobals->curtime + 2.0f;
		}

		return; // Skip freezing
	}

	// Toggle motion
	const bool bWasMotionEnabled = pPhys->IsMotionEnabled();

	// Toggle motion
	bool bFrozen = (m_vecFrozenPhys.Find(pPhys) != m_vecFrozenPhys.InvalidIndex());

	if (!bFrozen)
	{
		// 🔒 Freeze ONLY this bone
		pPhys->EnableMotion(false);
		pPhys->Sleep();

		m_vecFrozenPhys.AddToTail(pPhys);
		m_frozenObjects++;

		Msg("Frozen bone (%d total)\n", m_frozenObjects);
	}
	else
	{
		// 🔓 Unfreeze ONLY this bone
		pPhys->EnableMotion(true);
		pPhys->Wake();

		int idx = m_vecFrozenPhys.Find(pPhys);
		if (idx != m_vecFrozenPhys.InvalidIndex())
			m_vecFrozenPhys.FastRemove(idx);

		m_frozenObjects--;

		Msg("Unfrozen bone (%d left)\n", m_frozenObjects);
	}
#endif // !1
}


#ifdef CLIENT_DLL
// =====================================================
// Gabe+ Physgun visual ConVars
// =====================================================

// =====================================================
// Gabe+ Physgun visual ConVars (shared RGB, 0–1)
// =====================================================

ConVar gabe_physgun_r(
	"gabe_physgun_r",
	"1.0",
	FCVAR_REPLICATED,
	"Physgun color red (0-1)"
);

ConVar gabe_physgun_g(
	"gabe_physgun_g",
	"1.0",
	FCVAR_REPLICATED,
	"Physgun color green (0-1)"
);

ConVar gabe_physgun_b(
	"gabe_physgun_b",
	"1.0",
	FCVAR_REPLICATED,
	"Physgun color blue (0-1)"
);

// =====================================================
// Helpers
// =====================================================

static void GetPhysgunColorVector(Vector& out)
{
	out.x = clamp(gabe_physgun_r.GetFloat(), 0.0f, 1.0f);
	out.y = clamp(gabe_physgun_g.GetFloat(), 0.0f, 1.0f);
	out.z = clamp(gabe_physgun_b.GetFloat(), 0.0f, 1.0f);
}

static void VectorToColor32(const Vector& in, color32& out)
{
	out.r = (unsigned char)clamp(in.x * 255.0f, 0.0f, 255.0f);
	out.g = (unsigned char)clamp(in.y * 255.0f, 0.0f, 255.0f);
	out.b = (unsigned char)clamp(in.z * 255.0f, 0.0f, 255.0f);
	out.a = 255;
}

ConVar gabeplus_physgun_beamwidth("gabe_physgun_beamwidth", "0.5", FCVAR_ARCHIVE);
ConVar gabeplus_physgun_spritesize("gabe_physgun_spritesize", "1", FCVAR_ARCHIVE);
ConVar gabe_physgun_muzzleglow("gabe_physgun_muzzleglow", "1", FCVAR_ARCHIVE);
ConVar gabe_physgun_glowsize("gabe_physgun_glowsize", "12", FCVAR_ARCHIVE, "Muzzle glow size.", true, 1.0f, true, 64.0f);
ConVar gabe_physgun_glowidle("gabe_physgun_glowidle", "1", FCVAR_ARCHIVE);

static void DrawPhysgunMuzzleGlow(const Vector& origin, bool active)
{
	if (!gabe_physgun_muzzleglow.GetBool())
		return;

	if (!active && !gabe_physgun_glowidle.GetBool())
		return;

	IMaterial* outerGlow = materials->FindMaterial(
		"sprites/physg_glow1",
		TEXTURE_GROUP_CLIENT_EFFECTS
	);

	IMaterial* innerGlow = materials->FindMaterial(
		"sprites/physg_glow2",
		TEXTURE_GROUP_CLIENT_EFFECTS
	);

	if (!outerGlow || outerGlow->IsErrorMaterial() ||
		!innerGlow || innerGlow->IsErrorMaterial())
		return;

	Vector color;
	GetPhysgunColorVector(color);

	color32 tint;
	VectorToColor32(color, tint);

	float scale = gabe_physgun_glowsize.GetFloat();
	scale *= active ? 2.0f : 0.75f;

	// Gentle pulsation.
	scale *= 1.0f + 0.06f *
		sinf(gpGlobals->curtime * 12.0f);

	CMatRenderContextPtr ctx(materials);

	// Large, soft outer halo.
	ctx->Bind(outerGlow);

	tint.a = active ? 100 : 35;
	DrawSprite(origin, scale * 1.8f, scale * 1.8f, tint);

	// Concentrated colored bloom.
	tint.a = active ? 200 : 65;
	DrawSprite(origin, scale, scale, tint);

	// Bright inner glow.
	ctx->Bind(innerGlow);

	tint.a = active ? 255 : 100;
	DrawSprite(origin, scale * 0.65f, scale * 0.65f, tint);

	// White-hot center.
	color32 core;
	core.r = 255;
	core.g = 255;
	core.b = 255;
	core.a = active ? 255 : 80;

	DrawSprite(origin, scale * 0.35f, scale * 0.35f, core);
}


// First-person bloom: use the same world-projected attachment as the beam.
ConVar gabe_physgun_vmglowsize("gabe_physgun_vmglowsize", "36", FCVAR_ARCHIVE,
	"First-person muzzle bloom diameter.", true, 1.0f, true, 192.0f);
ConVar gabe_physgun_vmglowbrightness("gabe_physgun_vmglowbrightness", "1", FCVAR_ARCHIVE,
	"First-person muzzle bloom brightness.", true, 0.0f, true, 2.0f);

extern void FormatViewModelAttachment(Vector& vOrigin, bool bInverse);
static void DrawPhysgunViewMuzzleBloom(const Vector& origin, bool active)
{
	if (!gabe_physgun_muzzleglow.GetBool())
		return;

	IMaterial* outer = materials->FindMaterial(
		"sprites/physg_glow1",
		TEXTURE_GROUP_CLIENT_EFFECTS
	);

	if (!outer || outer->IsErrorMaterial())
		outer = materials->FindMaterial(
			"sprites/physglow",
			TEXTURE_GROUP_CLIENT_EFFECTS
		);

	if (!outer || outer->IsErrorMaterial())
		return;

	Vector tint;
	GetPhysgunColorVector(tint);

	if (tint.x > 0.95f && tint.y > 0.95f && tint.z > 0.95f)
		tint.Init(0.35f, 0.65f, 1.0f);

	// Constant base size and brightness.
	float scale = gabe_physgun_vmglowsize.GetFloat() * 1.35f;
	float brightness = gabe_physgun_vmglowbrightness.GetFloat();

	if (active)
	{
		scale *= RandomFloat(0.75f, 1.25f);
	}

	if (brightness <= 0.0f)
		return;

	CMatRenderContextPtr ctx(materials);
	ctx->Bind(outer);

	color32 c;
	VectorToColor32(tint, c);

	c.a = (unsigned char)clamp(
		110.0f * brightness, 0.0f, 255.0f
	);

	DrawSprite(origin, scale, scale, c);
}

//-----------------------------------------------------------------------------
// Purpose: Third-person function call to render world model
//-----------------------------------------------------------------------------
int CWeaponGravityGun::DrawModel(int flags)
{
	if (flags & STUDIO_TRANSPARENCY)
	{
		C_BasePlayer* pOwner = ToBasePlayer(GetOwner());
		if (!pOwner)
			return 0;

		Vector muzzlePos;
		QAngle muzzleAng;
		int attachment = LookupAttachment("muzzle");
		if (attachment <= 0) attachment = 1;
		if (GetAttachment(attachment, muzzlePos, muzzleAng))
			DrawPhysgunMuzzleGlow(muzzlePos, m_active != 0);

		if (!m_active)
			return 0;

		Vector points[3];
		QAngle tmpAngle;

		C_BaseEntity* pObject = m_hObject;

		// Beam start
		GetAttachment(1, points[0], tmpAngle);

		// Beam end
		if (!pObject)
		{
			trace_t tr;
			TraceLine(&tr);
			points[2] = tr.endpos;
		}
		else
		{
			// Server-tracked exact impact point, even for multi-bone ragdolls.
			points[2] = m_beamWorldPosition;
		}

		Vector forward;
		AngleVectors(pOwner->EyeAngles(), &forward);

		// Beam control
		Vector vecSrc = pOwner->Weapon_ShootPosition();
		points[1] = vecSrc + 0.5f * (forward * points[2].DistTo(points[0]));

		// Shared color
		Vector colorVec;
		GetPhysgunColorVector(colorVec);

		// Beam material
		IMaterial* pMat = materials->FindMaterial(
			pObject ? "sprites/physgbeamb" : "sprites/physbeama",
			TEXTURE_GROUP_CLIENT_EFFECTS
		);

		float beamMul = clamp(gabeplus_physgun_beamwidth.GetFloat(), 0.1f, 10.0f);
		float baseWidth = 13.0f * beamMul;

		float scroll = gpGlobals->curtime - (int)gpGlobals->curtime;

		CMatRenderContextPtr ctx(materials);
		ctx->Bind(pMat);

		DrawBeamQuadratic(points[0], points[1], points[2],
			baseWidth, colorVec, scroll);

		DrawBeamQuadratic(points[0], points[1], points[2],
			baseWidth, colorVec, -scroll);

		// Glow sprite
		IMaterial* pGlow = materials->FindMaterial(
			"sprites/physglow",
			TEXTURE_GROUP_CLIENT_EFFECTS
		);

		color32 spriteClr;
		VectorToColor32(colorVec, spriteClr);

		float spriteMul = clamp(gabeplus_physgun_spritesize.GetFloat(), 0.1f, 10.0f);
		float scale = random->RandomFloat(6.0f, 9.0f) * spriteMul;

		ctx->Bind(pGlow);

		for (int i = 0; i < 3; i++)
		{
			DrawSprite(points[2], scale, scale, spriteClr);
		}

		return 1;
	}

	return BaseClass::DrawModel(flags);
}

#ifdef CLIENT_DLL
extern void FormatViewModelAttachment(Vector& vOrigin, bool bInverse);
#endif
//-----------------------------------------------------------------------------
// Purpose: First-person function call after viewmodel has been drawn
//-----------------------------------------------------------------------------
void CWeaponGravityGun::ViewModelDrawn(C_BaseViewModel* pBaseViewModel)
{
	if (!pBaseViewModel)
		return;

	// Draw in the current viewmodel projection and depth range. The attachment
	// returned by GetAttachment is formatted for world FOV, so undo that.
	Vector glowOrigin;
	QAngle glowAngles;
	if (GetMuzzlePosition(pBaseViewModel, glowOrigin, glowAngles))
	{
		::FormatViewModelAttachment(glowOrigin, true);
		DrawPhysgunViewMuzzleBloom(glowOrigin, m_active != 0);
	}
	if (!m_active)
	{
		BaseClass::ViewModelDrawn(pBaseViewModel);
		return;
	}

	C_BasePlayer* pOwner = ToBasePlayer(GetOwner());
	if (!pOwner)
		return;

	Vector points[3];
	QAngle tmpAngle;

	C_BaseEntity* pObject = m_hObject;

	if (!GetMuzzlePosition(pBaseViewModel, points[0], tmpAngle))
	{
		BaseClass::ViewModelDrawn(pBaseViewModel);
		return;
	}

	if (!pObject)
	{
		trace_t tr;
		TraceLine(&tr);
		points[2] = tr.endpos;
	}
	else
	{
		// Bone-local point is not entity-local on ragdolls.
		points[2] = m_beamWorldPosition;
	}

	Vector forward;
	AngleVectors(pOwner->EyeAngles(), &forward);

	Vector vecSrc = pOwner->Weapon_ShootPosition();
	points[1] = vecSrc + 0.5f * (forward * points[2].DistTo(points[0]));

	// Shared color
	Vector colorVec;
	GetPhysgunColorVector(colorVec);

	IMaterial* pMat = materials->FindMaterial(
		pObject ? "sprites/physgbeamb" : "sprites/physbeama",
		TEXTURE_GROUP_CLIENT_EFFECTS
	);

	float beamMul = clamp(gabeplus_physgun_beamwidth.GetFloat(), 0.1f, 10.0f);
	float baseWidth = 13.0f * beamMul;

	float scroll = gpGlobals->curtime - (int)gpGlobals->curtime;

	CViewSetup beamView = *view->GetPlayerViewSetup();
	Frustum dummyFrustum;
	render->Push3DView(beamView, 0, NULL, dummyFrustum);

	CMatRenderContextPtr ctx(materials);
	ctx->Bind(pMat);

	ctx->DepthRange(0.1f, 0.2f);

	DrawBeamQuadratic(points[0], points[1], points[2],
		baseWidth, colorVec, scroll);

	DrawBeamQuadratic(points[0], points[1], points[2],
		baseWidth, colorVec, -scroll);

	// Glow sprite
	IMaterial* pGlow = materials->FindMaterial(
		"sprites/physglow",
		TEXTURE_GROUP_CLIENT_EFFECTS
	);

	color32 spriteClr;
	VectorToColor32(colorVec, spriteClr);

	float spriteMul = clamp(gabeplus_physgun_spritesize.GetFloat(), 0.1f, 10.0f);
	float scale = random->RandomFloat(3.0f, 5.0f) * 5.0f * spriteMul;

	ctx->Bind(pGlow);

	// Impact glow at target
	for (int i = 0; i < 3; i++)
	{
		DrawSprite(points[2], scale, scale, spriteClr);
	}

	// Restore depth range for the remainder of the world-view beam pass.
	ctx->DepthRange(0.0f, 1.0f);

	render->PopView(dummyFrustum);

	BaseClass::ViewModelDrawn(pBaseViewModel);
}

//-----------------------------------------------------------------------------
// Purpose: We are always considered transparent
//-----------------------------------------------------------------------------
bool CWeaponGravityGun::IsTransparent(void)
{
	return true;
}

#endif

//-----------------------------------------------------------------------------
//-----------------------------------------------------------------------------
void CWeaponGravityGun::ItemPreFrame()
{
	BaseClass::ItemPreFrame();

#ifndef CLIENT_DLL
	// Drop immediately if permission was revoked.
	if (!GabePermissionAllowed(ToBasePlayer(GetOwner()), sbox_physgun, "Physics gun", false))
	{
		if (m_active || m_hObject.Get()) EffectDestroy();
		return;
	}
	// Update the object if the weapon is switched on.
	if (m_active)
	{
		UpdateObject();
	}
#endif
}


void CWeaponGravityGun::ItemPostFrame(void)
{
	CBasePlayer* pOwner = ToBasePlayer(GetOwner());
	if (!pOwner) return;
#ifndef CLIENT_DLL
	if (!GabePermissionAllowed(pOwner, sbox_physgun, "Physics gun", (pOwner->m_nButtons & (IN_ATTACK | IN_ATTACK2 | IN_RELOAD)) != 0))
	{
		if (m_active || m_hObject.Get()) EffectDestroy();
#ifdef ARGG
		m_bIsCurrentlyRotating = false;
		m_gravCallback.m_bHasRotatedCarryAngles = false;
#endif
		return;
	}
#endif

	if (pOwner->m_afButtonPressed & IN_RELOAD)
	{
		Reload();
		return;
	}

#ifdef CLIENT_DLL

	if (pOwner)
	{
		CBaseViewModel* pVM = pOwner->GetViewModel();

		if (pVM)
		{
			pVM->SetCycle(0.0f);
			pVM->SetPlaybackRate(0.0f);
		}
	}
#endif

#ifdef ARGG
	// adnan
	// this is where we check if we're orbiting the object

	// if we're holding something and pressing use,
	//  then set us in the orbiting state
	//  - this will indicate to OverrideMouseInput that we should zero the input and update our delta angles
	//  UPDATE: not anymore.  now this just sets our state variables.
	CBaseEntity* pObject = m_hObject;
	if (pObject) {

		if ((pOwner->m_nButtons & IN_ATTACK) && (pOwner->m_nButtons & IN_USE)) {
			m_gravCallback.m_bHasRotatedCarryAngles = true;

			// did we JUST hit use?
			//  if so, grab the current angles to begin with as the rotated angles
			if (!(pOwner->m_afButtonLast & IN_USE)) {
				m_gravCallback.m_vecRotatedCarryAngles = pObject->GetAbsAngles();
			}

			m_bIsCurrentlyRotating = true;
		}
		else {
			m_gravCallback.m_bHasRotatedCarryAngles = false;

			m_bIsCurrentlyRotating = false;
		}
	}
	else {
		m_bIsCurrentlyRotating = false;

		m_gravCallback.m_bHasRotatedCarryAngles = false;
	}
	// end adnan
#endif

	if (pOwner->m_nButtons & IN_ATTACK)
	{
#if defined( ARGG )
		if ((pOwner->m_nButtons & IN_USE)) {
			pOwner->m_vecUseAngles = pOwner->pl.v_angle;
#ifndef CLIENT_DLL
			NDebugOverlay::ScreenText(
				0.02f,
				0.5f,
				"Rotating...",
				0, 255, 0,
				255,
				0.1f
			);
#endif
		}
#endif
		if (pOwner->m_afButtonPressed & IN_ATTACK2)
		{
			SecondaryAttack();
		}
		else if (pOwner->m_nButtons & IN_ATTACK2)
		{
			if (m_active)
			{
				EffectDestroy();
				SoundDestroy();
			}
			WeaponIdle();
			return;
		}
		PrimaryAttack();
	}
	else
	{
		if (m_active)
		{
			EffectDestroy();
			SoundDestroy();
		}
		WeaponIdle();
		return;
	}
}

//-----------------------------------------------------------------------------
// Purpose: 
// Output : Returns true on success, false on failure.
//-----------------------------------------------------------------------------
bool CWeaponGravityGun::HasAnyAmmo(void)
{
	//Always report that we have ammo
	return true;
}

//=========================================================
//=========================================================
bool CWeaponGravityGun::Reload(void)
{
#ifndef CLIENT_DLL
	if (!GabePermissionAllowed(ToBasePlayer(GetOwner()), sbox_physgun, "Physics gun")) return false;

	for (int i = m_vecFrozenPhys.Count() - 1; i >= 0; --i)
	{
		IPhysicsObject* pPhys = m_vecFrozenPhys[i];
		if (!pPhys)
			return false;

		// 🔥 Get entity from physics object
		CBaseEntity* pEnt = (CBaseEntity*)pPhys->GetGameData();
		if (!pEnt)
			return false;

		// --------------------------------------------------
		// Visual effect at THIS BONE (not whole entity)
		// --------------------------------------------------
		Vector pos;
		QAngle ang;
		pPhys->GetPosition(&pos, &ang);

		CBeam* pBeam = CBeam::BeamCreate("sprites/physbeam.vmt", 1.5f);
		if (pBeam)
		{
			pBeam->PointsInit(pos, pos + Vector(0, 0, 1)); // tiny beam at bone
			pBeam->SetBrightness(255);
			pBeam->SetColor(255, 255, 255);
			pBeam->RelinkBeam();
			pBeam->LiveForTime(0.1f);
		}

		CEffectData data;
		data.m_vOrigin = pos;
		data.m_vNormal = Vector(0, 0, 1);
		DispatchEffect("cball_explode", data);

		// --------------------------------------------------
		// Unfreeze ONLY this bone
		// --------------------------------------------------
		pPhys->EnableMotion(true);
		pPhys->Wake();
	}

	this->PrecacheSound("npc/roller/mine/rmine_chirp_answer1.wav");
	this->EmitSound("npc/roller/mine/rmine_chirp_answer1.wav");

	m_vecFrozenPhys.RemoveAll();
	m_frozenObjects = 0;

	Msg("All bones released.\n");

#endif

	return true;
}

#ifndef CLIENT_DLL

static bool IsAnyPhysGun(CBaseCombatWeapon* pWeapon)
{
	return pWeapon && (FClassnameIs(pWeapon, "weapon_physgun"));
}

CBaseEntity* PhysGun_GetHeldEntity(CBaseCombatWeapon* pWeapon)
{
	if (!IsAnyPhysGun(pWeapon))
		return NULL;

	CWeaponGravityGun* pPhysGun = static_cast<CWeaponGravityGun*>(pWeapon);
	return pPhysGun->GetHeldObject();
}

bool PhysGun_IsHoldingObject(CBaseCombatWeapon* pWeapon)
{
	if (!IsAnyPhysGun(pWeapon))
		return false;

	return static_cast<CWeaponGravityGun*>(pWeapon)->IsHoldingObject();
}

float PhysGun_GetHoldDistance(CBaseCombatWeapon* pWeapon)
{
	if (!IsAnyPhysGun(pWeapon))
		return 0.0f;

	return static_cast<CWeaponGravityGun*>(pWeapon)->GetHoldDistance();
}

bool PhysGun_IsRotatingObject(CBaseCombatWeapon* pWeapon)
{
	if (!IsAnyPhysGun(pWeapon))
		return false;

	return static_cast<CWeaponGravityGun*>(pWeapon)->IsRotatingObject();
}

void PhysGun_DropHeldObject(CBaseCombatWeapon* pWeapon)
{
	if (!IsAnyPhysGun(pWeapon))
		return;

	static_cast<CWeaponGravityGun*>(pWeapon)->DropHeldObject();
}

void PhysGun_ReleaseHeldObject(CBaseCombatWeapon* pWeapon)
{
	if (!IsAnyPhysGun(pWeapon))
		return;

	static_cast<CWeaponGravityGun*>(pWeapon)->ReleaseHeldObject();
}

int PhysGun_GetFrozenObjectCount(CBaseCombatWeapon* pWeapon)
{
	if (!IsAnyPhysGun(pWeapon))
		return 0;

	return static_cast<CWeaponGravityGun*>(pWeapon)->GetFrozenObjectCount();
}

void PhysGun_ReleaseFrozenObjects(CBaseCombatWeapon* pWeapon)
{
	if (!IsAnyPhysGun(pWeapon))
		return;

	static_cast<CWeaponGravityGun*>(pWeapon)->ReleaseFrozenObjects();
}

CON_COMMAND(gabe_release, "Release all frozen physgun objects.")
{
	CBasePlayer* pPlayer = UTIL_GetCommandClient();

	if (!pPlayer)
		return;

	if (!pPlayer->IsHoldingPhysGun())
	{
		Msg("Not holding a physgun.\n");
		return;
	}

	pPlayer->PhysGun_ReleaseFrozenObjects();

	Msg("Released all frozen objects.\n");
}
#endif