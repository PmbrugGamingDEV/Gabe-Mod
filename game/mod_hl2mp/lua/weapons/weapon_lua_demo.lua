local SWEP={Base="weapon_crowbar",PrintName="Lua Demo"}
function SWEP:PrimaryAttack()
    local owner=self:GetOwner()
    if IsValid(owner) then owner:SetArmor(math.min(100,owner:Armor()+10)) end
    self:SetNextPrimaryFire(gabe.time()+0.5)
end
function SWEP:SecondaryAttack() gabe.center("Lua secondary attack") end
weapons.Register(SWEP,"weapon_lua_demo")
