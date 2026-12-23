-- Small HL2SB-inspired hook dispatcher; separate from Squirrel VScript.
hook = {}
local events = {}
function hook.add(event, id, fn)
    assert(type(event) == "string" and type(id) == "string" and type(fn) == "function")
    events[event] = events[event] or {}
    events[event][id] = fn
end
function hook.remove(event, id)
    if events[event] then events[event][id] = nil end
end
function hook.call(event, ...)
    local handlers = events[event]
    if not handlers then return end
    local snapshot = {}
    for id, fn in pairs(handlers) do snapshot[id] = fn end
    for id, fn in pairs(snapshot) do
        local ok, err = pcall(fn, ...)
        if not ok then
            handlers[id] = nil
            print("[Lua hook disabled] " .. id .. ": " .. tostring(err))
        end
    end
end
hook.Add = hook.add
hook.Remove = hook.remove
hook.Run = hook.call
