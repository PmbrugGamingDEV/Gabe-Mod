local mode={Name="Regeneration"}
function mode:InitPostEntity()
    gabe.chat("Regeneration mode enabled")
    timer.Create("regen",1,0,function()
        for _,p in ipairs(player.GetAll()) do
            local hp=gabe.health(p)
            if gabe.alive(p) and hp and hp<100 then gabe.sethealth(p,math.min(100,hp+5)) end
        end
    end)
end
gamemode.Register(mode)
