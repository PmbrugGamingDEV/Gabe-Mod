function Initialize() { self.SetUseCooldown(1.5); }
function Use() {
    local p = self.GetActivator();
    if (p != null && self.HealPlayer(p, 25, false)) self.MessagePlayer(p, "Health restored.");
}
