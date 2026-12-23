print("[GabeMod] Lua example loaded on " .. gabe.map())
hook.Add("InitPostEntity", "GabeLuaExample", function()
    print("[GabeMod] Lua map initialized")
end)
