// All laser behavior lives here, not in C++.
active <- true;
range <- 2048.0;
damagePerSecond <- 20.0;
interval <- 0.05;
width <- 2.0;
beamColor <- Vector(255, 30, 20);
function Initialize()
{
    self.SetThinkInterval(interval);
    self.SetUseCooldown(0.3);
}
function Use()
{
    active = !active;
    self.SetColor(255, active ? 100 : 255, active ? 100 : 255, 255);
}
function Think()
{
    if (!active) return;
    local forward = self.GetForwardVector();
    local start = self.GetOrigin() + forward * 12.0;
    local target = self.TraceEntity(start, start + forward * range);
    self.DrawBeam(start, self.GetTraceEnd(), width, beamColor, interval + 0.02);
    if (target != null)
        self.DamageTarget(target, damagePerSecond * interval, 8); // DMG_BURN
}
