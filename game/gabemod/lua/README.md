# GabeMod Lua
Server x64 Lua 5.1. Installed local scripts only. No client Lua or networked scripted weapons yet.
Use gabe_lua_gamemode sandbox, instagib or regeneration, then lua_reload.
Modes are overlays on existing HL2MP rules, not replacements. Instagib sets health to 1 and grants a revolver on spawn; it does not strip other weapons or override damage.
Hooks: InitPostEntity, Think, ShutDown, player_spawn, player_death, player_hurt, player_team. Player events receive a table with player (entity index), userid, attacker (user ID), weapon, health, armor, dmg_health, team, oldteam; absent fields default to zero/empty.
Timers: timer.Create(id, seconds, repetitions, fn), timer.Simple(seconds, fn), timer.Remove(id), timer.Exists(id). Zero repetitions means infinite.
Entity indices are transient and can be reused; do not retain them as persistent identities.
New bindings: gabe.valid, alive, name, team, armor, setarmor, teleport(index,x,y,z), velocity(index), force(index,x,y,z), find(classname), center(text), ammo(index,count,type).
Lua code is trusted installed server code; instruction hooks are best effort, not a security sandbox.
