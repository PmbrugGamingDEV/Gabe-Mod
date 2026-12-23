-- Server-side scripted weapon/entity proxies. Native classnames remain unchanged.
weapons,scripted_ents={},{}
local defs={weapon={},entity={}}
local live={}
local function register(kind,def,name)
    assert(type(def)=="table" and type(name)=="string" and name:match("^[%w_]+$"))
    defs[kind][name]=def
end
function weapons.Register(def,name) register("weapon",def,name) end
function scripted_ents.Register(def,name) register("entity",def,name) end
function weapons.GetStored(name) return defs.weapon[name] end
function scripted_ents.GetStored(name) return defs.entity[name] end
local function invoke(obj,event,...)
    local fn=obj[event]
    if type(fn)=="function" then
        local ok,err=pcall(fn,obj,...)
        if not ok then print("[Scripted] "..event..": "..tostring(err)); obj[event]=false end
    end
end
local function attach(ent,def,kind,name)
    if not IsValid(ent) then return end
    local key=ent._handle
    if live[key] then return live[key] end
    local obj=setmetatable({Entity=ent,ClassName=name,Kind=kind,NextPrimary=0,NextSecondary=0,NextThink=0},{__index=def})
    function obj:GetOwner() local i=self.Entity:EntIndex(); local o=i and gabe.owner(i); return o and Entity(o) end
    function obj:GetPos() return self.Entity:GetPos() end
    function obj:SetPos(v) return self.Entity:SetPos(v) end
    function obj:GetPhysicsObject() return self.Entity:GetPhysicsObject() end
    function obj:Remove() return self.Entity:Remove() end
    function obj:SetNextPrimaryFire(t) self.NextPrimary=t end
    function obj:SetNextSecondaryFire(t) self.NextSecondary=t end
    live[key]=obj
    invoke(obj,"Initialize")
    return obj
end
function weapons.Give(ply,name)
    local def=defs.weapon[name]
    if not def or not IsValid(ply) then return end
    local i=gabe.giveweapon(ply:EntIndex(),def.Base or "weapon_crowbar")
    if i then return attach(Entity(i),def,"weapon",name) end
end
function scripted_ents.Spawn(name,pos)
    local def=defs.entity[name]
    if not def then return end
    local ent=ents.Spawn("prop_physics",pos,def.Model or "models/props_junk/wood_crate001a.mdl")
    return attach(ent,def,"entity",name)
end
local function down(n,bit) return math.floor(n/bit)%2==1 end
hook.Add("Think","GabeScriptedObjects",function()
    local now=gabe.time()
    local snapshot={}
    for k,obj in pairs(live) do snapshot[k]=obj end
    for k,obj in pairs(snapshot) do
        if not IsValid(obj.Entity) then invoke(obj,"OnRemove"); live[k]=nil
        else
            if now>=obj.NextThink then obj.NextThink=now+0.05; invoke(obj,"Think") end
            if obj.Kind=="weapon" then
                local owner=obj:GetOwner()
                local active=IsValid(owner) and gabe.activeweapon(owner:EntIndex())==obj.Entity:EntIndex()
                if active then
                    if not obj.Active then obj.Active=true; invoke(obj,"Deploy") end
                    local buttons=gabe.buttons(owner:EntIndex())
                    if down(buttons,1) and now>=obj.NextPrimary then obj.NextPrimary=now+0.25; invoke(obj,"PrimaryAttack") end
                    if down(buttons,2048) and now>=obj.NextSecondary then obj.NextSecondary=now+0.25; invoke(obj,"SecondaryAttack") end
                    if down(buttons,8192) and not obj.ReloadHeld then invoke(obj,"Reload") end
                    obj.ReloadHeld=down(buttons,8192)
                elseif obj.Active then obj.Active=false; obj.ReloadHeld=false; invoke(obj,"Holster") end
            end
        end
    end
end)
hook.Add("ShutDown","GabeScriptedShutdown",function() for _,obj in pairs(live) do invoke(obj,"OnRemove") end; live={} end)
