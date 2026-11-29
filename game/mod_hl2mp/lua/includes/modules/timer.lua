timer = {}
local timers = {}
function timer.Create(id, delay, repetitions, fn)
    assert(type(id)=="string" and type(fn)=="function")
    assert(type(delay)=="number" and delay>0 and delay<math.huge)
    assert(type(repetitions)=="number" and repetitions>=0 and repetitions%1==0)
    timers[id]={delay=delay,left=repetitions,forever=repetitions==0,fn=fn,next=gabe.time()+delay}
end
function timer.Remove(id) timers[id]=nil end
function timer.Exists(id) return timers[id]~=nil end
local serial=0
function timer.Simple(delay,fn)
    serial=serial+1
    timer.Create("__simple_"..serial,delay,1,fn)
end
hook.Add("Think","GabeTimers",function()
    local now=gabe.time()
    local due={}
    for id,t in pairs(timers) do if now>=t.next then due[id]=t end end
    for id,t in pairs(due) do
        if timers[id]==t then
            t.next=now+t.delay
            if not t.forever then t.left=t.left-1; if t.left==0 then timers[id]=nil end end
            local ok,err=pcall(t.fn)
            if not ok then if timers[id]==t then timers[id]=nil end; print(err) end
        end
    end
end)
