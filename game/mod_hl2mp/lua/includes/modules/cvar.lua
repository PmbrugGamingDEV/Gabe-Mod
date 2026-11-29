-- Adapted from Team Sandbox's cvar.lua (2010); see LICENSE.hl2sb.
-- Polling bridge for GabeMod; no native ConVar userdata required.
cvar={}
local callbacks,values={},{}
function cvar.AddChangeCallback(name,id,fn)
    assert(type(name)=="string" and type(id)=="string" and type(fn)=="function")
    if not callbacks[name] then callbacks[name]={}; values[name]=gabe.getcvar(name) end
    callbacks[name][id]=fn
end
function cvar.RemoveChangeCallback(name,id)
    if callbacks[name] then callbacks[name][id]=nil end
end
function cvar.GetChangeCallbacks(name) return name and callbacks[name] or callbacks end
function cvar.GetString(name) return gabe.getcvar(name) end
hook.Add("Think","GabeConVarCallbacks",function()
    for name,list in pairs(callbacks) do
        local value=gabe.getcvar(name)
        local old=values[name]
        if value~=old then
            values[name]=value
            local copy={}
            for id,fn in pairs(list) do copy[id]=fn end
            for id,fn in pairs(copy) do
                if list[id]==fn then
                    local var={GetName=function() return name end,GetString=function() return value end}
                    local ok,err=pcall(fn,var,old,tonumber(old) or 0)
                    if not ok then list[id]=nil; print(err) end
                end
            end
        end
    end
end)
