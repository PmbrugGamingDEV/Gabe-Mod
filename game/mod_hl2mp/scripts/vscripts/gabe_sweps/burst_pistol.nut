remaining <- 0;
nextShot <- 0.0;
function PrimaryAttack() {
    if (!self.KeyPressed(1) || remaining > 0) return;
    remaining = 3; nextShot = Time();
    self.SetNextPrimaryAttack(0.6);
}
function Think() {
    if (remaining <= 0 || Time() < nextShot) return;
    if (!self.TakeAmmo(1,1)) { remaining=0; self.PlayWeaponSound("empty"); return; }
    self.FireBullets(1, 10.0, 0.035, 8192.0, 1);
    self.PlayWeaponSound("single"); self.Animate("primary"); self.MuzzleFlash();
    remaining--; nextShot = Time()+0.09;
}
function Reload() { remaining=0; if (self.NativeReload()) self.PlayWeaponSound("reload"); }
function Holster() { remaining=0; }
