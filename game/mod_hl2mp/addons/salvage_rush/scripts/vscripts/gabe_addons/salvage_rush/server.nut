// SALVAGE RUSH | Original sandbox physics challenge for Gabe-Mod.
// Runs in the V1/V1.1 loader's per-addon server scope.
// Move supply crates to the blue depot with the physics/gravity gun.
// Native VScript APIs only. No new DLL registration or remote downloads.

local cfg = {
    roundSeconds = 120.0,
    intermissionSeconds = 12.0,
    maxCrates = 8,
    spawnInterval = 1.0,
    depotRadius = 112.0,
    playerRadius = 240.0,
    crateModel = "models/props_junk/wood_crate001a.mdl",
    depotModel = "models/props_c17/oildrum001.mdl"
};

local st = {
    enabled = false,
    phase = "waiting",
    roundNo = 0,
    serial = 0,
    depot = null,
    crates = [],
    scores = {},
    deadline = 0.0,
    spawnAt = 0.0,
    statusAt = 0.0,
    waitAt = 0.0
};

// MASK_SOLID (Source SDK): solid, moveable, window, monster, grate.
// Keep numerical mask scoped to this addon, independent of script constants.
local SOLID_MASK = 0x0200400B;
local HUD_TALK = 3;
local HUD_CENTER = 4;

local function Tell(p, message)
{
    ClientPrint(p, HUD_TALK, "[Salvage Rush] " + message);
}
local function Broadcast(message)
{
    ClientPrint(null, HUD_TALK, "[Salvage Rush] " + message);
    printl("[Salvage Rush] " + message);
}
local function DistSq(a, b)
{
    local d = a-b;
    return d.x*d.x + d.y*d.y + d.z*d.z;
}
local function PlayerList()
{
    local result = [];
    local ent = null;
    // There is a bounded array of real player entities; no fake entity spawn.
    while ((ent = Entities.FindByClassname(ent, "player")) != null)
    {
        if (ent.IsAlive())
            result.append(ent);
    }
    return result;
}
local function NewName(kind)
{
    st.serial++;
    return "gabe_salvage_" + kind + "_" + st.roundNo.tostring() + "_" + st.serial.tostring();
}
local function FindOwned(name)
{
    if (name == null)
        return null;
    local ent = Entities.FindByName(null, name);
    return ent;
}
local function RemoveOwned(name)
{
    local ent = FindOwned(name);
    if (ent != null)
        ent.Kill();
}
local function ClearRound()
{
    foreach (item in st.crates)
        RemoveOwned(item.name);
    st.crates = [];
    if (st.depot != null)
        RemoveOwned(st.depot);
    st.depot = null;
}

// Support only reasonably level, visible, open surfaces. The hull test
// avoids spawning crates inside players, props, walls or low ceilings.
local function GroundNear(player, minRadius, maxRadius, halfWidth, height)
{
    local eye = player.EyePosition();
    local origin = player.GetOrigin();
    for (local attempt=0; attempt<12; attempt++)
    {
        local dx=RandomFloat(-maxRadius,maxRadius);
        local dy=RandomFloat(-maxRadius,maxRadius);
        local d2=dx*dx+dy*dy;
        if(d2<minRadius*minRadius || d2>maxRadius*maxRadius)continue;
        local xy=Vector(origin.x+dx,origin.y+dy,origin.z);
        local ground = {
            start = xy + Vector(0,0,112),
            end = xy - Vector(0,0,180),
            mask = SOLID_MASK,
            ignore = player
        };
        if (!TraceLineEx(ground) || !ground.hit || ("startsolid" in ground) ||
            ("allsolid" in ground) || ground.plane_normal.z < 0.83)
            continue;
        // Reject steep vertical differences: prefer reachable rooms and yards.
        if (ground.pos.z < origin.z-90 || ground.pos.z > origin.z+80)
            continue;
        local pos = ground.pos + Vector(0,0,3);
        local room = {
            start = pos,
            end = pos,
            hullmin = Vector(-halfWidth,-halfWidth,0),
            hullmax = Vector(halfWidth,halfWidth,height),
            mask = SOLID_MASK
        };
        if (!TraceHull(room) || room.hit || ("startsolid" in room) || ("allsolid" in room))
            continue;
        local sight = {
            start = eye,
            end = pos + Vector(0,0,height*0.5),
            mask = SOLID_MASK,
            ignore = player
        };
        if (!TraceLineEx(sight) || sight.fraction < 0.98)
            continue;
        return pos;
    }
    return null;
}
local function SpawnDepot(player)
{
    local pos = GroundNear(player, 120.0, 270.0, 20.0, 58.0);
    if (pos == null) return null;
    local name = NewName("depot");
    SpawnEntityFromTable("prop_dynamic_override", {
        targetname = name,
        model = cfg.depotModel,
        origin = pos,
        solid = 0,
        rendercolor = "36 188 255",
        renderamt = 255
    });
    if (FindOwned(name) == null) return null;
    return name;
}
local function SpawnCrate(players)
{
    local depot = FindOwned(st.depot);
    if (depot == null || players.len() == 0) return false;
    local p = players[RandomInt(0, players.len()-1)];
    local pos = GroundNear(p, 180.0, 680.0, 24.0, 52.0);
    if (pos == null || DistSq(pos, depot.GetOrigin()) < 260.0*260.0)
        return false;
    local rare = RandomInt(1,5)==1;
    local name = NewName("crate");
    SpawnEntityFromTable("prop_physics_override", {
        targetname = name,
        model = cfg.crateModel,
        origin = pos + Vector(0,0,24),
        angles = "0 0 0",
        rendercolor = rare ? "255 213 45" : "102 235 155",
        renderamt = 255
    });
    if (FindOwned(name) == null) return false;
    st.crates.append({name=name, value=rare?3:1});
    return true;
}
local function NearestPlayer(players, location)
{
    local winner=null;
    local distance=cfg.playerRadius*cfg.playerRadius;
    foreach (p in players)
    {
        local d=DistSq(p.GetOrigin(),location);
        if (d<distance)
        {
            winner=p;
            distance=d;
        }
    }
    return winner;
}
local function ScoreFor(player)
{
    // Script IDs are preferred; entity slot + name is a fallback for older
    // implementations. Score records survive a player's death in a round.
    local id=player.GetScriptId();
    if (id==null || id=="")
        id=player.GetEntityIndex().tostring()+":"+player.GetPlayerName();
    if (!(id in st.scores))
        st.scores[id] <- {name=player.GetPlayerName(), points=0};
    return st.scores[id];
}
local function TopScore()
{
    local winner="";
    local best=0;
    local tie=false;
    foreach (id,score in st.scores)
    {
        if (score.points>best)
        {
            best=score.points;
            winner=score.name;
            tie=false;
        }
        else if (score.points==best && best>0)
            tie=true;
    }
    return {name=winner,points=best,tie=tie};
}
local function EndRound(reason)
{
    local winner=TopScore();
    if (winner.points==0)
        Broadcast(reason + " No supplies delivered.");
    else if (winner.tie)
        Broadcast(reason + " Draw at " + winner.points.tostring() + " points!");
    else
        Broadcast(reason + " Winner: " + winner.name + " (" + winner.points.tostring() + " points).");
    ClearRound();
    st.phase="intermission";
    st.waitAt=Time()+cfg.intermissionSeconds;
}
local function StartRound(players)
{
    if(players.len()==0) return;
    ClearRound();
    st.roundNo++;
    st.scores={};
    st.depot=SpawnDepot(players[0]);
    if(st.depot==null)
    {
        st.waitAt=Time()+3.0;
        // Keep retries silent in cramped rooms; walking outside helps.
        return;
    }
    st.phase="active";
    st.deadline=Time()+cfg.roundSeconds;
    st.spawnAt=Time();
    st.statusAt=Time()+10.0;
    Broadcast("Round "+st.roundNo.tostring()+" started! Deliver green crates to the BLUE barrel. Gold crates = 3 points.");
    local d=FindOwned(st.depot).GetOrigin();
    Broadcast("Depot near ("+d.x.tointeger().tostring()+", "+d.y.tointeger().tostring()+", "+d.z.tointeger().tostring()+").");
}
local function ProcessRound(players)
{
    local depot=FindOwned(st.depot);
    if(depot==null)
    {
        EndRound("Depot was removed.");
        return;
    }
    if(Time()>=st.deadline)
    {
        EndRound("Time is up!");
        return;
    }
    local center=depot.GetOrigin();
    // Remove a crate from the registry before awarding its point, so it
    // can't be scored twice even if entity deletion is deferred to frame end.
    for(local i=st.crates.len()-1;i>=0;i--)
    {
        local record=st.crates[i];
        local e=FindOwned(record.name);
        if(e==null)
        {
            st.crates.remove(i);
            continue;
        }
        if(DistSq(e.GetOrigin(),center)>cfg.depotRadius*cfg.depotRadius)
            continue;
        local owner=NearestPlayer(players,center);
        if(owner==null)continue;
        st.crates.remove(i);
        RemoveOwned(record.name);
        local score=ScoreFor(owner);
        score.points+=record.value;
        ClientPrint(owner, HUD_CENTER, "+"+record.value.tostring()+" salvage  |  Total "+score.points.tostring());
        Tell(owner,"Delivered crate for "+record.value.tostring()+" points.");
    }
    if(st.crates.len()<cfg.maxCrates && Time()>=st.spawnAt)
    {
        st.spawnAt=Time()+cfg.spawnInterval;
        SpawnCrate(players);
    }
    if(Time()>=st.statusAt)
    {
        st.statusAt=Time()+15.0;
        local seconds=(st.deadline-Time()).tointeger();
        local top=TopScore();
        Broadcast(seconds.tostring()+"s left | "+st.crates.len().tostring()+" crates | leader: "+
            (top.points>0?top.name+" ("+top.points.tostring()+")":"none"));
    }
}
function OnAddonStart()
{
    // Native model precaching is specifically exposed by Gabe-Mod's VM.
    if(PrecacheModel(cfg.crateModel)<=0 || PrecacheModel(cfg.depotModel)<=0)
    {
        Broadcast("Required mounted HL2 prop models are missing; mode disabled.");
        return;
    }
    st.enabled=true;
    st.phase="waiting";
    st.waitAt=Time()+3.0;
    Broadcast("Loaded. The first round starts when players are alive.");
}
function OnAddonThink()
{
    if(!st.enabled)return;
    local players=PlayerList();
    if(players.len()==0)
    {
        if(st.phase=="active")
        {
            ClearRound();
            st.phase="waiting";
            st.waitAt=Time()+3.0;
        }
        return;
    }
    if(st.phase!="active")
    {
        if(Time()>=st.waitAt)StartRound(players);
        return;
    }
    ProcessRound(players);
}
function OnAddonEnd()
{
    ClearRound();
    st.enabled=false;
}
