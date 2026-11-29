local mode={Name="Instagib"}
function mode:player_spawn(ev)
    if ev.player>0 then
        gabe.give(ev.player,"weapon_357")
        gabe.ammo(ev.player,36,"357")
        gabe.sethealth(ev.player,1)
        gabe.setarmor(ev.player,0)
    end
end
function mode:InitPostEntity() gabe.chat("Instagib: one health!") end
gamemode.Register(mode)
