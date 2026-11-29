local SWEP = {
    Base = "weapon_crowbar",
    PrintName = "Lua Demo"
}

function SWEP:Initialize()
    print("[SWEP] Initialized")
end

function SWEP:Deploy()
    print("[SWEP] Deployed")
end

function SWEP:Holster()
    print("[SWEP] Holstered")
end

function SWEP:PrimaryAttack()
    print("[SWEP] PrimaryAttack")

    local owner = self:GetOwner()

    if IsValid(owner) then
        owner:SetArmor(math.min(100, owner:Armor() + 10))
    else
        print("[SWEP] Invalid owner")
    end

    self:SetNextPrimaryFire(gabe.time() + 0.5)
end

function SWEP:SecondaryAttack()
    print("[SWEP] SecondaryAttack")
    gabe.center("Lua secondary attack")
end

weapons.Register(SWEP, "weapon_lua_demo")