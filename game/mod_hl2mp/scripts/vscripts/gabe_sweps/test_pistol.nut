// Everything that fires is here, not in the C++ weapon class.
function Shot(cost, damage, delay) {
    self.SetNextPrimaryAttack(delay);
    self.SetNextSecondaryAttack(delay);
    if (!self.TakeAmmo(1, cost)) { self.PlayWeaponSound("empty"); return; }
    self.FireBullets(1, damage, 0.02, 8192.0, 1);
    self.PlayWeaponSound("single"); self.Animate("primary");
    self.MuzzleFlash(); self.ViewPunch(-2.0, 0.0, 0.0);
}
function PrimaryAttack() { if (self.KeyPressed(1)) Shot(1, 12.0, 0.25); }
function SecondaryAttack() { if (self.KeyPressed(2048)) Shot(2, 30.0, 0.65); }
function Reload() { if (self.NativeReload()) self.PlayWeaponSound("reload"); }
