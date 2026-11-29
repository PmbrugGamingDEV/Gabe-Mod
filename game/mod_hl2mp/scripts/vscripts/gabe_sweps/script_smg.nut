function PrimaryAttack() {
    self.SetNextPrimaryAttack(0.075);
    if (!self.TakeAmmo(1,1)) { self.PlayWeaponSound("empty"); self.SetNextPrimaryAttack(0.25); return; }
    self.FireBullets(1, 8.0, 0.055, 8192.0, 1);
    self.PlayWeaponSound("single"); self.Animate("primary"); self.MuzzleFlash(); self.ViewPunch(-0.5,0.0,0.0);
}
function Reload() { if (self.NativeReload()) self.PlayWeaponSound("reload"); }
