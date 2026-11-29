// ======================================================
// GabeMod SWEP Template
// ======================================================

// Weapon configuration.
// These variables belong to this weapon's script scope.

PrimaryDamage <- 15.0;
PrimarySpread <- 0.025;
PrimaryShots  <- 1;
PrimaryRange  <- 4096.0;

SecondaryDamage <- 8.0;
SecondarySpread <- 0.065;
SecondaryShots  <- 1;
SecondaryRange  <- 4096.0;

// Per-weapon state.

ShotsFired <- 0;
DebugMode  <- false;


// ======================================================
// INITIALIZATION
// ======================================================

function Initialize()
{
    ShotsFired = 0;

    if (DebugMode)
        printl("[Template SWEP] Initialized");
}


// ======================================================
// PRIMARY ATTACK
// ======================================================

function PrimaryAttack()
{
    if (!self.TakeAmmo(1, 1))
    {
        self.PlayWeaponSound("empty");
        self.Animate("dryfire");
        self.SetNextPrimaryAttack(0.3);
        return;
    }

    self.FireBullets(
        PrimaryShots,
        PrimaryDamage,
        PrimarySpread,
        PrimaryRange,
        1
    );

    self.Animate("primary");
    self.PlayWeaponSound("single");
    self.MuzzleFlash();

    self.ViewPunch(
        -1.5,
        RandomFloat(-0.5, 0.5),
        0.0
    );

    self.SetNextPrimaryAttack(
        self.GetPrimaryDelay()
    );

    self.SetNextSecondaryAttack(
        self.GetPrimaryDelay()
    );

    ShotsFired++;
}


// ======================================================
// SECONDARY ATTACK
// ======================================================

function SecondaryAttack()
{
    // Automatic fire using the primary ammunition pool.

    if (!self.TakeAmmo(1, 1))
    {
        self.PlayWeaponSound("empty");
        self.SetNextSecondaryAttack(0.3);
        return;
    }

    self.FireBullets(
        SecondaryShots,
        SecondaryDamage,
        SecondarySpread,
        SecondaryRange,
        1
    );

    self.Animate("primary");
    self.PlayWeaponSound("single");
    self.MuzzleFlash();

    self.ViewPunch(
        -0.8,
        RandomFloat(-0.8, 0.8),
        0.0
    );

    self.SetNextSecondaryAttack(
        self.GetSecondaryDelay()
    );

    self.SetNextPrimaryAttack(
        self.GetSecondaryDelay()
    );

    ShotsFired++;
}


// ======================================================
// RELOAD
// ======================================================

function Reload()
{
    if (self.GetClip1() >= self.GetMaxClip1())
        return;

    if (self.GetAmmo(1) <= 0)
        return;

    if (self.NativeReload())
    {
        self.PlayWeaponSound("reload");

        if (DebugMode)
            printl("[Template SWEP] Reloading");
    }
}

function OnReloadFinished()
{
    if (DebugMode)
    {
        self.MessageOwner(
            "Reload complete. Ammo: " +
            self.GetClip1()
        );
    }
}


// ======================================================
// THINK
// ======================================================

function Think()
{
    // Called while the weapon is active.
    //
    // Implement custom logic here:
    // - Charging
    // - Heat accumulation
    // - Regenerating ammunition
    // - Target tracking
    // - Continuous physics effects
}


// ======================================================
// WEAPON LIFECYCLE
// ======================================================

function Deploy()
{
    if (DebugMode)
        self.MessageOwner("Template pistol equipped.");
}

function Holster()
{
    if (DebugMode)
        printl("[Template SWEP] Holstered");
}

function OnPickup()
{
    if (DebugMode)
        self.MessageOwner("Picked up template pistol.");
}

function OnDrop()
{
    if (DebugMode)
        printl("[Template SWEP] Dropped");
}

function OnRemove()
{
    if (DebugMode)
        printl("[Template SWEP] Removed");

    // Clean up temporary entities and effects here.
}


// ======================================================
// INPUT RELEASE CALLBACKS
// ======================================================

function OnPrimaryReleased()
{
    if (DebugMode)
        printl("[Template SWEP] Primary released");
}

function OnSecondaryReleased()
{
    if (DebugMode)
        printl("[Template SWEP] Secondary released");
}