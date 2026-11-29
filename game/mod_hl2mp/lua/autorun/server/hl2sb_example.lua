concommand.Create("hello",function(ply,cmd,args) gabe.chat("Lua: "..args) end,"Print a message")
cvar.AddChangeCallback("sv_gravity","demo",function(var,old) print("Gravity:",old,var:GetString()) end)
