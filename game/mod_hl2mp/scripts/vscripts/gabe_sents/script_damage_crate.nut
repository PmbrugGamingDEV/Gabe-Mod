hp <- 100.0;
function OnTakeDamage() {
    hp -= self.GetEventDamage();
    if (hp <= 0) self.RemoveSelf();
    else self.SetColor(255, (hp * 2.55).tointeger(), (hp * 2.55).tointeger(), 255);
}
