function PrimaryAttack() {
    if (!self.KeyPressed(1)) return;
    local e=self.TraceEntity(2048.0);
    if (e!=null) self.ColorTarget(e, 60,180,255,255);
}
function SecondaryAttack() {
    if (!self.KeyPressed(2048)) return;
    local e=self.TraceEntity(2048.0);
    if (e!=null && self.RemoveTarget(e)) self.MessageOwner("Prop removed.");
}
function Reload() {
    local e=self.TraceEntity(2048.0);
    if (e!=null) self.ColorTarget(e,255,255,255,255);
}
