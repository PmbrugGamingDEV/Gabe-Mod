include("weapons/weapon_lua_demo.lua")
include("entities/sent_lua_demo.lua")
concommand.Create("give_lua_demo",function(ply) if ply>0 then weapons.Give(Entity(ply),"weapon_lua_demo") end end)
concommand.Create("spawn_lua_demo",function(ply) if ply>0 then local p=Entity(ply); if IsValid(p) then scripted_ents.Spawn("sent_lua_demo",p:GetPos()+Vector(100,0,64)) end end end)
