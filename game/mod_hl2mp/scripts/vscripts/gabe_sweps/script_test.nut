function Initialize() { printl("GabeMod SWEP initialized"); }
function PrimaryAttack() {
    if (!self.KeyPressed(1)) return;
    local target=self.TraceEntity(4096.0);
    if (target != null) self.MessageOwner(target.GetClassname());
    else self.MessageOwner("No entity targeted.");
}
function SecondaryAttack() { if (self.KeyPressed(2048)) self.MessageOwner("Secondary callback works."); }
