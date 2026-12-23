grabbed <- null;
function PrimaryAttack() {
    if (!self.KeyPressed(1)) return;
    local e=self.TraceEntity(2048.0);
    if (e!=null && self.PhysicsMass(e)>0.0 && self.PhysicsMass(e)<5000.0) {
        if (self.FreezePhysics(e,false)) grabbed=e;
    }
}
function SecondaryAttack() {
    if (!self.KeyPressed(2048)) return;
    if (grabbed!=null) { self.FreezePhysics(grabbed,true); grabbed=null; }
}
function Think() {
    if (!self.KeyDown(1)) { grabbed=null; return; }
    if (grabbed!=null && !self.PullPhysics(grabbed,self.AimPosition(160.0),8.0,700.0)) grabbed=null;
}
function Reload() { local e=self.TraceEntity(2048.0); if(e!=null) self.FreezePhysics(e,false); }
function Holster() { grabbed=null; }
function OnRemove() { grabbed=null; }
