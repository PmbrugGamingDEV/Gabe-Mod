gamemode={}
GM={}
function gamemode.Register(def)
    assert(type(def)=="table")
    GM=def
    for _,event in ipairs({"InitPostEntity","Think","ShutDown","player_spawn","player_death","player_hurt","player_team"}) do
        hook.Remove(event,"GabeGamemode")
        if type(def[event])=="function" then
            local callback=def[event]
            hook.Add(event,"GabeGamemode",function(...) return callback(def,...) end)
        end
    end
end
