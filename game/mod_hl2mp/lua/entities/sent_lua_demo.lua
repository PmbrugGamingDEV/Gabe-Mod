local ENT={Model="models/props_junk/wood_crate001a.mdl"}
function ENT:Initialize() print("Lua entity spawned") end
function ENT:Think()
    local phys=self:GetPhysicsObject()
    if IsValid(phys) then phys:ApplyForceCenter(Vector(0,0,phys:GetMass()*700)) end
    self.NextThink=gabe.time()+0.05
end
scripted_ents.Register(ENT,"sent_lua_demo")
