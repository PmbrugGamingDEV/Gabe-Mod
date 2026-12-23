-- Object facade with serial-checked engine handles.
local E,P={},{}
E.__index=E
P.__index=P
function Entity(index)
    local h=gabe.handle(index)
    if h then return setmetatable({_handle=h},E) end
end
function E:EntIndex() return gabe.resolve(self._handle) end
function E:IsValid() return self:EntIndex()~=nil end
function E.__eq(a,b) return a._handle==b._handle end
function E.__tostring(a) return "Entity("..tostring(a:EntIndex())..")" end
local function call(self,fn,...) local i=self:EntIndex(); if i then return fn(i,...) end end
function E:GetClass() return call(self,gabe.classname) end
function E:IsPlayer() return call(self,gabe.isplayer) or false end
function E:IsNPC() return call(self,gabe.isnpc) or false end
function E:Alive() return call(self,gabe.alive) or false end
function E:Health() return call(self,gabe.health) end
E.GetHealth=E.Health
function E:SetHealth(n) return call(self,gabe.sethealth,n) end
function E:GetPos() local x,y,z=call(self,gabe.position); if x then return Vector(x,y,z) end end
function E:SetPos(v) return call(self,gabe.teleport,v.x,v.y,v.z) end
function E:GetAngles() local x,y,z=call(self,gabe.angles); if x then return QAngle(x,y,z) end end
function E:GetVelocity() local x,y,z=call(self,gabe.velocity); if x then return Vector(x,y,z) end end
function E:Remove() return call(self,gabe.remove) end
function E:Nick() return call(self,gabe.name) end
function E:Team() return call(self,gabe.team) end
function E:Armor() return call(self,gabe.armor) end
function E:SetArmor(n) return call(self,gabe.setarmor,n) end
function E:Give(w) return call(self,gabe.give,w) end
function E:GiveAmmo(n,t) return call(self,gabe.ammo,n,t) end
function E:GetPhysicsObject() if call(self,gabe.physicsmass) then return setmetatable({_entity=self},P) end end
function P:IsValid() return call(self._entity,gabe.physicsmass)~=nil end
function P:GetMass() return call(self._entity,gabe.physicsmass) end
function P:ApplyForceCenter(v) return call(self._entity,gabe.force,v.x,v.y,v.z) end
function P:EnableMotion(b) return call(self._entity,gabe.motion,b) end
function IsValid(e) return type(e)=="table" and type(e.IsValid)=="function" and e:IsValid() end
entity={}
function entity.FindByClass(name) return gabe.find(name) end
function entity.IsValid(i) return gabe.valid(i) end
function entity.Spawn(c,x,y,z,m) return gabe.spawn(c,x,y,z,m) end
function entity.Remove(i) return gabe.remove(i) end
player={}
function player.GetAll() return gabe.players() end
function player.GetName(i) return gabe.name(i) end
local function objects(indices) local out={}; for _,i in ipairs(indices) do local e=Entity(i); if e then out[#out+1]=e end end; return out end
function player.GetObjects() return objects(gabe.players()) end
ents={}
function ents.FindByClass(c) return objects(gabe.find(c)) end
function ents.Spawn(c,v,m) local i=gabe.spawn(c,v.x,v.y,v.z,m); if i then return Entity(i) end end
