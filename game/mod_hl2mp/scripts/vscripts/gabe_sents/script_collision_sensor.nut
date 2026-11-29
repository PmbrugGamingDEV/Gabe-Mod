last <- 0.0;
function PhysicsCollide() {
    if (self.GetCollisionSpeed() < 80 || Time() < last + 1.0) return;
    last = Time();
    local p = self.FindNearestPlayer(512.0);
    if (p != null) self.MessagePlayer(p, "Collision detected!");
}
