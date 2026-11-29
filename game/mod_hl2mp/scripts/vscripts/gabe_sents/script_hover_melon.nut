hover <- true;
function Initialize() { self.EnableGravity(false); self.SetThinkInterval(0.05); }
function Use() { hover = !hover; self.EnableGravity(!hover); }
function Think() {
    if (hover) { self.SetPhysicsVelocity(Vector(0,0,0)); self.SetPhysicsAngularVelocity(Vector(0,0,45)); }
}
